#include "muse_wake_auth.h"
#include "muse_diagnostics.h"
#include "config_store.h"
#include "wifi_mgr.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <time.h>
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define ORIGIN "https://muse.ai"
#define STORE_KEY "wake_access"
#define TRACE_KEY "wake_trace"
#define COOKIE_N 12
#define COOKIE_VALUE 4096
#define BODY_LIMIT 32768
#define STORE_LIMIT 20000
#define CAPS (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)

typedef struct { char name[64], value[COOKIE_VALUE]; } cookie_t;
typedef struct { cookie_t cookies[COOKIE_N]; } jar_t;
typedef struct { char op[16], value[256]; } action_t;
typedef struct {
    jar_t *jar;
    char *body;
    size_t size, capacity;
    bool bad, changed;
    bool meta,discard_body,capture_location;
    char *location;
} response_t;
static jar_t *s_saved, *s_login;
static char s_vm[128], s_expected[128], s_csrf[2048], s_waterfall[37];
static bool s_enabled = true, s_reauth, s_dirty;
static int64_t s_renew_at, s_last_wake;
static _Atomic(action_t *) s_action;
static atomic_bool s_busy, s_cancel;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static muse_wake_access_status_t s_status;
static char s_session_state[16];
static bool s_trace_active;
static char s_accounts[5][128];
typedef struct {char id[128];bool sms;unsigned length;} factor_t;
static factor_t s_factors[5];
static const char *field(const cJSON *,const char *);

static void wipe(void *p, size_t n) { volatile unsigned char *v=p; while (n--) *v++=0; }
static void clear_accounts(void){
    wipe(s_accounts,sizeof(s_accounts));
    portENTER_CRITICAL(&s_lock);s_status.needs_account=false;s_status.account_count=0;wipe(s_status.account_labels,sizeof(s_status.account_labels));portEXIT_CRITICAL(&s_lock);
}
static void clear_factors(void){
    wipe(s_factors,sizeof(s_factors));
    portENTER_CRITICAL(&s_lock);
    s_status.needs_factor=false;s_status.factor_ready=false;s_status.factor_count=0;s_status.factor_selected=0;
    wipe(s_status.factor_labels,sizeof(s_status.factor_labels));
    wipe(s_status.factor_lengths,sizeof(s_status.factor_lengths));wipe(s_status.factor_sms,sizeof(s_status.factor_sms));
    portEXIT_CRITICAL(&s_lock);
}
static const char *safe_flow(const char *value){
    static const char *const names[]={"started","otp_sent","completed","authenticated","completion_required","two_factor_required","linking_disclosure_required","registration_blocked","pending_confirmation","account_selection_required","ntp_upsell","password_required"};
    if(!value||!*value||!strcmp(value,"missing"))return "missing";
    for(unsigned i=0;i<sizeof(names)/sizeof(*names);i++)if(!strcmp(value,names[i]))return names[i];
    return "other";
}
static const char *safe_problem(const char *value){
    static const char *const names[]={"invalidOtp","invalidOTP","invalidCode","incorrectCode","authFlowExpired","csrfFailed","pendingConfirmation","session_invalid","invalidSelection","invalidTwoFactorState","invalidRequest","tooManyAttempts","confirmationFailed","additionalVerificationRequired","accountSelectionRequired","checkpointRequired","authenticationFailed","twoFactorMethodUnsupported","twoFactorSendFailed","twoFactorLoginFailed"};
    if(!value||!*value||!strcmp(value,"none"))return "none";
    for(unsigned i=0;i<sizeof(names)/sizeof(*names);i++)if(!strcmp(value,names[i]))return names[i];
    return "other";
}
/* Worker only. Persist result metadata, never an account, code, CSRF value,
 * cookie, URL, raw server error, or native credential. */
static void save_trace(void){
    if(!s_trace_active)return;
    muse_wake_access_status_t st;muse_wake_auth_status(&st);
    cJSON *root=cJSON_CreateObject();if(!root)return;
    cJSON_AddNumberToObject(root,"at",st.signin_at);cJSON_AddNumberToObject(root,"attempt",st.signin_attempt);
    cJSON_AddNumberToObject(root,"submissions",st.code_submissions);
    cJSON_AddStringToObject(root,"step",st.step);cJSON_AddNumberToObject(root,"http",st.http);
    cJSON_AddStringToObject(root,"flow",st.auth_flow);cJSON_AddStringToObject(root,"problem",st.auth_problem);
    cJSON_AddStringToObject(root,"shape",st.reply_shape);cJSON_AddNumberToObject(root,"bytes",st.reply_bytes);
    cJSON_AddBoolToObject(root,"meta",st.meta_returned);cJSON_AddBoolToObject(root,"busy",st.busy);
    cJSON_AddBoolToObject(root,"linked",st.linked);cJSON_AddBoolToObject(root,"needs_code",st.needs_code);
    cJSON_AddBoolToObject(root,"needs_factor",st.needs_factor);
    char *raw=cJSON_PrintUnformatted(root);cJSON_Delete(root);
    if(raw){config_set_blob(TRACE_KEY,raw,strlen(raw)+1);cJSON_free(raw);}
}
static void state(const char *message, unsigned http, bool code) {
    portENTER_CRITICAL(&s_lock);
    s_status.linked = s_vm[0] != 0;
    s_status.enabled = s_enabled;
    s_status.busy = atomic_load(&s_busy);
    s_status.needs_code = code;
    s_status.needs_signin = s_reauth || !s_vm[0];
    s_status.http = http;
    s_status.challenge_active=s_expected[0]&&s_csrf[0];
    snprintf(s_status.message, sizeof(s_status.message), "%s", message);
    portEXIT_CRITICAL(&s_lock);
}
void muse_wake_auth_status(muse_wake_access_status_t *out) {
    if (!out) return;
    portENTER_CRITICAL(&s_lock); *out=s_status; portEXIT_CRITICAL(&s_lock);
}
static const char *cookie(const jar_t *jar, const char *name) {
    if (!jar) return "";
    for (unsigned i=0;i<COOKIE_N;i++)
        if (!strcmp(jar->cookies[i].name,name)) return jar->cookies[i].value;
    return "";
}
static bool persistent_cookie(const char *name) {
    return !strcmp(name,"hatch_sess") || !strcmp(name,"hatch_native_auth_device") ||
           !strcmp(name,"hatch_gw") || !strcmp(name,"hatch_vml");
}
static bool valid_header(const char *s, size_t n) {
    for (size_t i=0;i<n;i++) if ((unsigned char)s[i]<0x20 || (unsigned char)s[i]==0x7f) return false;
    return true;
}
static bool set_cookie_domain(jar_t *jar, const char *header,bool meta) {
    const char *eq=strchr(header,'=');
    if (!eq || eq==header || eq-header>=64 || !valid_header(header,strlen(header))) return false;
    const char *end=strchr(eq+1,';'); if (!end) end=header+strlen(header);
    size_t len=(size_t)(end-eq-1);
    if (len>=COOKIE_VALUE) return false;
    char name[64]; memcpy(name,header,(size_t)(eq-header));name[eq-header]=0;
    for (char *p=name;*p;p++) if (!isalnum((unsigned char)*p)&&*p!='_'&&*p!='-') return false;
    /* The request never redirects. Accept cookies only from this fixed HTTPS
     * origin, and refuse an explicitly different Domain attribute. */
    const char *attr=end;
    while (*attr) {
        attr++; while (*attr==' ') attr++;
        const char *next=strchr(attr,';'); if (!next) next=attr+strlen(attr);
        if (!strncasecmp(attr,"domain=",7)) {
            const char *d=attr+7; if (*d=='.') d++;
            size_t dn=(size_t)(next-d);
            bool valid=meta?((dn==8&&!strncasecmp(d,"meta.com",8))||(dn==13&&!strncasecmp(d,"auth.meta.com",13))):
                            (dn==7&&!strncasecmp(d,"muse.ai",7));
            if(!valid)return false;
        }
        if (!strncasecmp(attr,"max-age=0",9) && (attr+9==next)) len=0;
        attr=next;
    }
    cookie_t *slot=NULL;
    for (unsigned i=0;i<COOKIE_N;i++) {
        if (!strcmp(jar->cookies[i].name,name)) {slot=&jar->cookies[i];break;}
        if (!slot && !jar->cookies[i].name[0]) slot=&jar->cookies[i];
    }
    if (!slot) return false;
    wipe(slot,sizeof(*slot));
    if (len) {snprintf(slot->name,sizeof(slot->name),"%s",name);memcpy(slot->value,eq+1,len);}
    return true;
}
static bool set_cookie(jar_t *jar,const char *header){return set_cookie_domain(jar,header,false);}
static esp_err_t event(esp_http_client_event_t *e) {
    response_t *r=e->user_data;
    if (e->event_id==HTTP_EVENT_ON_HEADER && e->header_key &&
        !strcasecmp(e->header_key,"Set-Cookie")) {
        if (!set_cookie_domain(r->jar,e->header_value,r->meta)) {r->bad=true;return ESP_FAIL;}
        r->changed=true;
    }
    if(e->event_id==HTTP_EVENT_ON_HEADER && r->capture_location && e->header_key && !strcasecmp(e->header_key,"Location")){
        size_t n=strlen(e->header_value);
        if(n>4095||!valid_header(e->header_value,n)){r->bad=true;return ESP_FAIL;}
        if(r->location){wipe(r->location,strlen(r->location));free(r->location);}
        r->location=heap_caps_calloc(1,n+1,CAPS);
        if(!r->location){r->bad=true;return ESP_ERR_NO_MEM;}
        memcpy(r->location,e->header_value,n);
    }
    if(r->discard_body)return ESP_OK;
    if (e->event_id!=HTTP_EVENT_ON_DATA || !e->data_len) return ESP_OK;
    if (e->data_len<0 || (size_t)e->data_len>BODY_LIMIT-r->size) {r->bad=true;return ESP_FAIL;}
    size_t need=r->size+(size_t)e->data_len+1;
    if (need>r->capacity) {
        size_t cap=r->capacity?r->capacity*2:2048;if(cap<need)cap=need;
        if(cap>BODY_LIMIT+1)cap=BODY_LIMIT+1;
        char *next=heap_caps_realloc(r->body,cap,CAPS);
        if(!next){r->bad=true;return ESP_ERR_NO_MEM;}r->body=next;r->capacity=cap;
    }
    memcpy(r->body+r->size,e->data,(size_t)e->data_len);r->size+=(size_t)e->data_len;r->body[r->size]=0;
    return ESP_OK;
}
static bool allowed_path(const char *path) {
    static const char *const paths[]={"/api/auth/native/restart","/api/auth/native/send-otp",
        "/api/auth/native/confirm-otp","/api/auth/native/select-account","/api/auth/native/two-factor-send-code","/api/auth/native/two-factor","/api/auth/save-account","/api/auth/check",
        "/api/session","/api/hatch/vm/wake"};
    for(unsigned i=0;i<sizeof(paths)/sizeof(*paths);i++)if(!strcmp(path,paths[i]))return true;
    return false;
}
static cJSON *request(jar_t *jar,const char *path,bool post,cJSON *body,const char *csrf,int *status) {
    *status=0;
    if(!jar||!allowed_path(path)||atomic_load(&s_cancel))return NULL;
    const char *step=strrchr(path,'/');
    portENTER_CRITICAL(&s_lock);
    snprintf(s_status.step,sizeof(s_status.step),"%s",step?step+1:"request");
    portEXIT_CRITICAL(&s_lock);
    char url[128];snprintf(url,sizeof(url),ORIGIN "%s",path);
    response_t response={.jar=jar};
    esp_http_client_config_t cfg={.url=url,.method=post?HTTP_METHOD_POST:HTTP_METHOD_GET,
        .timeout_ms=12000,.buffer_size=4096,.buffer_size_tx=4096,
        .crt_bundle_attach=esp_crt_bundle_attach,.disable_auto_redirect=true,
        .event_handler=event,.user_data=&response};
    esp_http_client_handle_t h=esp_http_client_init(&cfg);if(!h)return NULL;
    esp_http_client_set_header(h,"User-Agent","Muse-Storyteller/0.8.4");
    esp_http_client_set_header(h,"Accept","application/json");
    esp_http_client_set_header(h,"Accept-Language","en-US,en;q=0.8");
    esp_http_client_set_header(h,"Origin",ORIGIN);
    esp_http_client_set_header(h,"Referer",ORIGIN "/");
    esp_http_client_set_header(h,"Sec-Fetch-Site","same-origin");
    esp_http_client_set_header(h,"Sec-Fetch-Mode","cors");
    esp_http_client_set_header(h,"Sec-Fetch-Dest","empty");
    if(s_waterfall[0] && strstr(path,"/api/auth/native/"))
        esp_http_client_set_header(h,"x-hatch-waterfall-id",s_waterfall);
    if(csrf&&*csrf)esp_http_client_set_header(h,"X-Hatch-CSRF-Token",csrf);
    if(csrf&&*csrf)esp_http_client_set_header(h,"x-hatch-caa-reg-entry-point","login_home");
    char *cookies=heap_caps_calloc(1,STORE_LIMIT,CAPS);char *encoded=NULL;
    bool valid=cookies!=NULL;size_t used=0;
    if(cookies)for(unsigned i=0;i<COOKIE_N;i++)if(jar->cookies[i].name[0]) {
        int n=snprintf(cookies+used,STORE_LIMIT-used,"%s%s=%s",used?"; ":"",
                       jar->cookies[i].name,jar->cookies[i].value);
        if(n<0||(size_t)n>=STORE_LIMIT-used){valid=false;break;}used+=(size_t)n;
    }
    if(valid&&used&&esp_http_client_set_header(h,"Cookie",cookies)!=ESP_OK)valid=false;
    if(post) {
        encoded=body?cJSON_PrintUnformatted(body):strdup("{}");if(!encoded)valid=false;
        esp_http_client_set_header(h,"Content-Type","application/json");
        if(encoded)esp_http_client_set_post_field(h,encoded,(int)strlen(encoded));
    }
    esp_err_t err=valid?esp_http_client_perform(h):ESP_ERR_NO_MEM;
    int code=esp_http_client_get_status_code(h);
    esp_http_client_cleanup(h);
    if(cookies){wipe(cookies,STORE_LIMIT);free(cookies);}
    if(encoded){wipe(encoded,strlen(encoded));cJSON_free(encoded);}
    *status=code;
    unsigned bytes=0;
    for(unsigned i=0;i<COOKIE_N;i++)bytes+=(unsigned)strlen(jar->cookies[i].value);
    portENTER_CRITICAL(&s_lock);
    s_status.session_cookie=*cookie(jar,"hatch_sess")!=0;
    s_status.device_cookie=*cookie(jar,"hatch_native_auth_device")!=0;
    s_status.cookie_bytes=bytes;
    portEXIT_CRITICAL(&s_lock);
    cJSON *json=NULL;
    if(!response.bad&&response.body&&err==ESP_OK)
        json=cJSON_ParseWithLength(response.body,response.size);
    if(s_trace_active&&strstr(path,"/api/auth/native/")){
        const cJSON *problem=cJSON_GetObjectItemCaseSensitive(json,"problem");
        const char *kind=field(problem,"type");if(!*kind)kind=field(json,"type");
        const cJSON *meta=cJSON_GetObjectItemCaseSensitive(json,"auth_meta_session");
        portENTER_CRITICAL(&s_lock);
        const char *flow=field(json,"registration_state");if(!*flow)flow=field(json,"flow_state");
        snprintf(s_status.auth_flow,sizeof(s_status.auth_flow),"%s",safe_flow(flow));
        snprintf(s_status.auth_problem,sizeof(s_status.auth_problem),"%s",safe_problem(kind));
        s_status.meta_returned=*field(meta,"frl_access_token")!=0;s_status.http=code;
        s_status.reply_bytes=(unsigned)response.size;
        /* Only fixed protocol field names and their types, never values or
         * arbitrary server-supplied keys. Enough to diagnose schema drift. */
        static const char *const names[]={"flow_state","registration_state","auth_meta_session","accounts","type","problem","ok","data","result","error","redirect_to","checkpoint_url","csrf_token"};
        snprintf(s_status.reply_shape,sizeof(s_status.reply_shape),"%s",cJSON_IsObject(json)?"object":cJSON_IsArray(json)?"array":json?"scalar":"invalid");
        for(unsigned i=0;i<sizeof(names)/sizeof(*names);i++){
            const cJSON *v=cJSON_GetObjectItemCaseSensitive(json,names[i]);if(!v)continue;
            size_t used=strlen(s_status.reply_shape);
            snprintf(s_status.reply_shape+used,sizeof(s_status.reply_shape)-used," %s:%c",names[i],cJSON_IsString(v)?'s':cJSON_IsObject(v)?'o':cJSON_IsArray(v)?'a':cJSON_IsBool(v)?'b':cJSON_IsNumber(v)?'n':'0');
        }
        portEXIT_CRITICAL(&s_lock);
        save_trace();
    }
    if(code<200||code>=300){cJSON_Delete(json);json=NULL;}
    if(response.body){wipe(response.body,response.capacity);free(response.body);}
    if(response.changed&&jar==s_saved)s_dirty=true;
    if(s_trace_active){portENTER_CRITICAL(&s_lock);s_status.http=code;portEXIT_CRITICAL(&s_lock);save_trace();}
    return json;
}
static const char *field(const cJSON *root,const char *name) {
    if(!root)return "";
    const cJSON *v=cJSON_GetObjectItemCaseSensitive(root,name);
    return cJSON_IsString(v)&&v->valuestring?v->valuestring:"";
}
static bool enter_factors(const cJSON *reply){
    clear_factors();
    const cJSON *methods=cJSON_GetObjectItemCaseSensitive(reply,"two_factor_methods"),*v;
    unsigned count=0;bool overflow=false;
    if(cJSON_IsArray(methods))cJSON_ArrayForEach(v,methods){
        const char *id=field(v,"method_id"),*type=field(v,"method_type"),*name=field(v,"label");
        const cJSON *length=cJSON_GetObjectItemCaseSensitive(v,"code_length");
        if((strcmp(type,"TOTP")&&strcmp(type,"SMS"))||!*id||strlen(id)>=128||!valid_header(id,strlen(id))||!cJSON_IsNumber(length)||length->valuedouble!=length->valueint||length->valueint<4||length->valueint>16)continue;
        if(count>=5){overflow=true;break;}
        snprintf(s_factors[count].id,sizeof(s_factors[count].id),"%s",id);
        s_factors[count].sms=!strcmp(type,"SMS");s_factors[count].length=(unsigned)length->valueint;
        portENTER_CRITICAL(&s_lock);
        snprintf(s_status.factor_labels[count],80,"%s",*name?name:s_factors[count].sms?"Text message":"Authenticator app");
        for(char *p=s_status.factor_labels[count];*p;p++)if((unsigned char)*p<32||*p==127)*p=' ';
        s_status.factor_lengths[count]=s_factors[count].length;s_status.factor_sms[count]=s_factors[count].sms;
        portEXIT_CRITICAL(&s_lock);count++;
    }
    if(overflow){clear_factors();return false;}
    portENTER_CRITICAL(&s_lock);s_status.needs_factor=count>0;s_status.factor_count=count;s_status.factor_ready=false;portEXIT_CRITICAL(&s_lock);
    return count>0;
}
static void code_refused(int http,bool factor){
    char problem[40];portENTER_CRITICAL(&s_lock);snprintf(problem,sizeof(problem),"%s",s_status.auth_problem);portEXIT_CRITICAL(&s_lock);
    if(!strcmp(problem,"authFlowExpired")||!strcmp(problem,"csrfFailed")||!strcmp(problem,"session_invalid")||!strcmp(problem,"invalidTwoFactorState")){
        clear_factors();wipe(s_csrf,sizeof(s_csrf));wipe(s_expected,sizeof(s_expected));
        state("Sign-in expired. Send a new email code.",http,false);
    }else if(!strcmp(problem,"tooManyAttempts")||http==429){
        state("Too many attempts. Wait before trying again.",http,!factor);
    }else if(!strcmp(problem,"invalidCode")||!strcmp(problem,"incorrectCode")||!strcmp(problem,"invalidOtp")||!strcmp(problem,"invalidOTP")){
        state(factor?"Security code incorrect. Use the current code.":"Email code incorrect. Check it or send a new one.",http,!factor);
    }else if(!strcmp(problem,"checkpointRequired")||!strcmp(problem,"additionalVerificationRequired")){
        state("Meta requires verification in its official app.",http,false);
    }else if(http==0||http>=500){
        state("Code check could not connect. Try again.",http,!factor);
    }else{
        char message[120];snprintf(message,sizeof(message),"%s check refused (HTTP %d). %s",factor?"Security code":"Email code",http,factor?"Try again or restart sign-in.":"Try a new code.");state(message,http,!factor);
    }
}
static void uuid(char out[37]) {
    snprintf(out,37,"%08lx-%04lx-4%03lx-%04lx-%08lx%04lx",
        (unsigned long)esp_random(),(unsigned long)(esp_random()&65535),
        (unsigned long)(esp_random()&4095),(unsigned long)(32768|(esp_random()&16383)),
        (unsigned long)esp_random(),(unsigned long)(esp_random()&65535));
}
/* The current website submits its newly issued native-auth credential to
 * Meta's fixed bootstrap endpoint, then returns to Muse. This is a fresh
 * sign-in, not a browser-cookie export. Only that initial POST carries the
 * credential; every followed redirect is GET with a separate per-host jar. */
#define META_ORIGIN "https://auth.meta.com"
#define META_BOOTSTRAP META_ORIGIN "/hatch/session/bootstrap/"
static bool bootstrap_url(const char *url,bool *meta){
    if(!url||strlen(url)>4095||!valid_header(url,strlen(url))||strchr(url,'\\')||strchr(url,'#'))return false;
    const char *path=NULL;
    if(!strncmp(url,META_ORIGIN "/",sizeof(META_ORIGIN))){*meta=true;path=url+strlen(META_ORIGIN);}
    else if(!strncmp(url,ORIGIN "/",sizeof(ORIGIN))){*meta=false;path=url+strlen(ORIGIN);}
    else return false;
    if(!strcmp(path,"/")||!strncmp(path,"/?",2))return true;
    if(*meta)return !strncmp(path,"/hatch/",7)||!strncmp(path,"/oidc",5)||!strncmp(path,"/oauth/",7)||!strncmp(path,"/auth/",6)||!strncmp(path,"/login",6);
    return !strncmp(path,"/api/auth/",10)||!strncmp(path,"/auth/",6)||!strncmp(path,"/login",6);
}
static bool bootstrap_location(const char *previous,const char *location,char *out,size_t cap){
    if(!location||!*location)return false;
    bool meta=false;
    if(!bootstrap_url(previous,&meta))return false;
    int n=location[0]=='/'&&location[1]!='/'?snprintf(out,cap,"%s%s",meta?META_ORIGIN:ORIGIN,location):snprintf(out,cap,"%s",location);
    return n>0&&(size_t)n<cap&&bootstrap_url(out,&meta);
}
static char *form_credential(const char *token){
    size_t n=strlen(token);if(!n||n>8192)return NULL;
    char *body=heap_caps_calloc(1,32+3*n,CAPS);if(!body)return NULL;
    strcpy(body,"frl_access_token=");size_t at=strlen(body);static const char hex[]="0123456789ABCDEF";
    for(size_t i=0;i<n;i++){
        unsigned char c=(unsigned char)token[i];
        if(isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~')body[at++]=(char)c;
        else {body[at++]='%';body[at++]=hex[c>>4];body[at++]=hex[c&15];}
    }
    return body;
}
static bool complete_meta_session(const cJSON *confirmation,int *http){
    const cJSON *meta_session=cJSON_GetObjectItemCaseSensitive(confirmation,"auth_meta_session");
    const char *token=field(meta_session,"frl_access_token");
    if(!*token||*cookie(s_login,"hatch_sess"))return true;
    jar_t *meta_jar=heap_caps_calloc(1,sizeof(jar_t),CAPS);
    char *url=heap_caps_calloc(1,4096,CAPS),*next=heap_caps_calloc(1,4096,CAPS),*body=form_credential(token),*cookies=heap_caps_calloc(1,STORE_LIMIT,CAPS);
    bool ok=false;int64_t deadline=esp_timer_get_time()+45000000;
    if(!meta_jar||!url||!next||!body||!cookies)goto done;
    strcpy(url,META_BOOTSTRAP);
    for(unsigned hop=0;hop<6&&!atomic_load(&s_cancel)&&esp_timer_get_time()<deadline;hop++){
        bool meta=false;if(!bootstrap_url(url,&meta))break;
        bool post=hop==0;if(post&&strcmp(url,META_BOOTSTRAP))break;
        jar_t *jar=meta?meta_jar:s_login;
        response_t response={.jar=jar,.meta=meta,.discard_body=true,.capture_location=true};
        esp_http_client_config_t cfg={.url=url,.method=post?HTTP_METHOD_POST:HTTP_METHOD_GET,.timeout_ms=10000,.buffer_size=4096,.buffer_size_tx=4096,.crt_bundle_attach=esp_crt_bundle_attach,.disable_auto_redirect=true,.event_handler=event,.user_data=&response};
        esp_http_client_handle_t h=esp_http_client_init(&cfg);if(!h)break;
        portENTER_CRITICAL(&s_lock);snprintf(s_status.step,sizeof(s_status.step),"%s",meta?"meta-bootstrap":"muse-return");portEXIT_CRITICAL(&s_lock);
        esp_http_client_set_header(h,"User-Agent","Muse-Storyteller/0.8.2");
        esp_http_client_set_header(h,"Accept","text/html,application/json");
        esp_http_client_set_header(h,"Origin",ORIGIN);esp_http_client_set_header(h,"Referer",ORIGIN "/");
        esp_http_client_set_header(h,"Sec-Fetch-Site",meta?"cross-site":"same-origin");
        esp_http_client_set_header(h,"Sec-Fetch-Mode","navigate");esp_http_client_set_header(h,"Sec-Fetch-Dest","document");
        size_t used=0;bool valid=true;wipe(cookies,STORE_LIMIT);
        for(unsigned i=0;i<COOKIE_N;i++)if(jar->cookies[i].name[0]){
            int n=snprintf(cookies+used,STORE_LIMIT-used,"%s%s=%s",used?"; ":"",jar->cookies[i].name,jar->cookies[i].value);
            if(n<0||(size_t)n>=STORE_LIMIT-used){valid=false;break;}used+=(size_t)n;
        }
        if(valid&&used&&esp_http_client_set_header(h,"Cookie",cookies)!=ESP_OK)valid=false;
        if(post){esp_http_client_set_header(h,"Content-Type","application/x-www-form-urlencoded");esp_http_client_set_post_field(h,body,(int)strlen(body));}
        esp_err_t err=valid?esp_http_client_perform(h):ESP_ERR_NO_MEM;
        int code=esp_http_client_get_status_code(h);*http=code;esp_http_client_cleanup(h);
        if(s_trace_active){portENTER_CRITICAL(&s_lock);s_status.http=code;portEXIT_CRITICAL(&s_lock);save_trace();}
        bool redirect=code==301||code==302||code==303;
        bool follow=redirect&&response.location&&bootstrap_location(url,response.location,next,4096);
        /* Never replay the credential through 307/308, even within Meta. */
        if(err==ESP_OK&&!response.bad&&code>=200&&code<400&&(!redirect||follow)&&code!=307&&code!=308){
            if(!meta&&*cookie(s_login,"hatch_sess"))ok=true;
            else if(!follow)ok=false;
        }
        if(response.location){wipe(response.location,strlen(response.location));free(response.location);}
        if(ok||err!=ESP_OK||response.bad||!follow||code==307||code==308)break;
        strcpy(url,next);
    }
done:
    if(body){wipe(body,strlen(body));free(body);}if(cookies){wipe(cookies,STORE_LIMIT);free(cookies);}
    if(meta_jar){wipe(meta_jar,sizeof(*meta_jar));free(meta_jar);}
    if(url){wipe(url,4096);free(url);}if(next){wipe(next,4096);free(next);}
    return ok;
}
static bool persist(void) {
    cJSON *root=cJSON_CreateObject();if(!root)return false;
    cJSON_AddStringToObject(root,"vm",s_vm);cJSON_AddBoolToObject(root,"enabled",s_enabled);
    muse_wake_access_status_t st;muse_wake_auth_status(&st);
    cJSON *last=cJSON_AddObjectToObject(root,"last_wake");
    cJSON_AddNumberToObject(last,"at",st.last_wake_unix);cJSON_AddNumberToObject(last,"attempts",st.wake_attempts);
    cJSON_AddStringToObject(last,"before",st.last_wake_state);cJSON_AddBoolToObject(last,"requested",st.last_wake_requested);cJSON_AddBoolToObject(last,"running",st.last_wake_running);
    cJSON *list=cJSON_AddObjectToObject(root,"cookies");
    for(unsigned i=0;i<COOKIE_N;i++)if(s_saved->cookies[i].name[0]&&persistent_cookie(s_saved->cookies[i].name))
        cJSON_AddStringToObject(list,s_saved->cookies[i].name,s_saved->cookies[i].value);
    char *encoded=cJSON_PrintUnformatted(root);cJSON_Delete(root);
    bool ok=encoded&&strlen(encoded)<STORE_LIMIT&&config_set_blob(STORE_KEY,encoded,strlen(encoded)+1);
    if(encoded){wipe(encoded,strlen(encoded));cJSON_free(encoded);}if(ok)s_dirty=false;
    return ok;
}
static bool session(jar_t *jar,const char *expected,bool *running,int *http) {
    *running=false;
    cJSON *root=request(jar,"/api/session",false,NULL,NULL,http);
    if(!root)return false;
    bool ok=!strcmp(field(root,"status"),"assigned")&&!strcmp(field(root,"vm_id"),expected);
    const char *reported=field(root,"vm_state");
    const char *safe=!strcmp(reported,"RUNNING")?"RUNNING":!strcmp(reported,"SUSPENDED")?"SUSPENDED":!strcmp(reported,"STOPPED")?"STOPPED":!strcmp(reported,"STARTING")?"STARTING":"UNKNOWN";
    snprintf(s_session_state,sizeof(s_session_state),"%s",ok?safe:"UNKNOWN");
    *running=ok&&!strcmp(reported,"RUNNING");
    cJSON_Delete(root);return ok;
}
void muse_wake_auth_init(void) {
    s_saved=heap_caps_calloc(1,sizeof(jar_t),CAPS);
    s_login=heap_caps_calloc(1,sizeof(jar_t),CAPS);
    if(!s_saved||!s_login){state("Wake setup unavailable: memory",0,false);return;}
    char *raw=heap_caps_calloc(1,STORE_LIMIT,CAPS);
    if(raw&&(config_get_blob(STORE_KEY,raw,STORE_LIMIT-1)||config_get_str(STORE_KEY,raw,STORE_LIMIT-1))) {
        cJSON *root=cJSON_Parse(raw);
        const char *vm=field(root,"vm");
        const cJSON *list=cJSON_GetObjectItemCaseSensitive(root,"cookies");
        if(strlen(vm)<sizeof(s_vm)&&*vm&&cJSON_IsObject(list)) {
            bool good=true;unsigned n=0;
            const cJSON *v;
            cJSON_ArrayForEach(v,list) {
                if(!v->string||!persistent_cookie(v->string)||!cJSON_IsString(v)||
                   !v->valuestring||strlen(v->valuestring)>=COOKIE_VALUE||!valid_header(v->valuestring,strlen(v->valuestring))||n>=COOKIE_N){good=false;break;}
                snprintf(s_saved->cookies[n].name,64,"%s",v->string);
                snprintf(s_saved->cookies[n++].value,COOKIE_VALUE,"%s",v->valuestring);
            }
            if(good&&*cookie(s_saved,"hatch_sess")&&*cookie(s_saved,"hatch_native_auth_device")) {
                snprintf(s_vm,sizeof(s_vm),"%s",vm);
                s_enabled=!cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(root,"enabled"));
                const cJSON *last=cJSON_GetObjectItemCaseSensitive(root,"last_wake"),*at=cJSON_GetObjectItemCaseSensitive(last,"at"),*attempts=cJSON_GetObjectItemCaseSensitive(last,"attempts");
                if(cJSON_IsNumber(at)&&at->valuedouble>=0&&at->valuedouble<=UINT32_MAX)s_status.last_wake_unix=(uint32_t)at->valuedouble;
                if(cJSON_IsNumber(attempts)&&attempts->valuedouble>=0&&attempts->valuedouble<=UINT32_MAX)s_status.wake_attempts=(unsigned)attempts->valuedouble;
                s_status.last_wake_requested=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(last,"requested"));s_status.last_wake_running=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(last,"running"));
                const char *before=field(last,"before");
                if(!strcmp(before,"RUNNING")||!strcmp(before,"SUSPENDED")||!strcmp(before,"STOPPED")||!strcmp(before,"STARTING")||!strcmp(before,"UNKNOWN"))snprintf(s_status.last_wake_state,sizeof(s_status.last_wake_state),"%s",before);
            }else wipe(s_saved,sizeof(*s_saved));
        }
        cJSON_Delete(root);
    }
    if(raw){wipe(raw,STORE_LIMIT);free(raw);}
    char trace[768]={0};unsigned previous_http=0;
    if(config_get_blob(TRACE_KEY,trace,sizeof(trace)-1)){
        cJSON *root=cJSON_Parse(trace);const cJSON *at=cJSON_GetObjectItemCaseSensitive(root,"at"),*attempt=cJSON_GetObjectItemCaseSensitive(root,"attempt"),*code=cJSON_GetObjectItemCaseSensitive(root,"http");
        if(cJSON_IsNumber(at)&&at->valuedouble>=1735689600&&at->valuedouble<=UINT32_MAX)s_status.signin_at=(uint32_t)at->valuedouble;
        if(cJSON_IsNumber(attempt)&&attempt->valuedouble>=0&&attempt->valuedouble<=UINT32_MAX)s_status.signin_attempt=(unsigned)attempt->valuedouble;
        if(cJSON_IsNumber(code)&&code->valueint>=0&&code->valueint<=599)previous_http=(unsigned)code->valueint;
        const char *step=field(root,"step");
        static const char *const steps[]={"code-received","factor-received","restart","send-otp","confirm-otp","select-account","two-factor-send-code","two-factor","meta-bootstrap","muse-return","save-account","check","session","wake"};
        const cJSON *submissions=cJSON_GetObjectItemCaseSensitive(root,"submissions");
        if(cJSON_IsNumber(submissions)&&submissions->valuedouble>=0&&submissions->valuedouble<=UINT32_MAX)s_status.code_submissions=(unsigned)submissions->valuedouble;
        for(unsigned i=0;i<sizeof(steps)/sizeof(*steps);i++)if(!strcmp(step,steps[i]))snprintf(s_status.step,sizeof(s_status.step),"%s",steps[i]);
        snprintf(s_status.auth_flow,sizeof(s_status.auth_flow),"%s",safe_flow(field(root,"flow")));
        snprintf(s_status.auth_problem,sizeof(s_status.auth_problem),"%s",safe_problem(field(root,"problem")));
        s_status.meta_returned=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root,"meta"));
        const char *shape=field(root,"shape");
        if(strlen(shape)<sizeof(s_status.reply_shape)&&strspn(shape,"abcdefghijklmnopqrstuvwxyz_ :0")==strlen(shape))snprintf(s_status.reply_shape,sizeof(s_status.reply_shape),"%s",shape);
        const cJSON *bytes=cJSON_GetObjectItemCaseSensitive(root,"bytes");
        if(cJSON_IsNumber(bytes)&&bytes->valueint>=0&&bytes->valueint<=BODY_LIMIT)s_status.reply_bytes=(unsigned)bytes->valueint;
        s_status.last_signin_interrupted=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root,"busy"))||cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root,"needs_code"))||cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root,"needs_factor"));
        cJSON_Delete(root);
    }
    wipe(trace,sizeof(trace));
    state(s_vm[0]?"Wake access saved":s_status.signin_attempt?(s_status.last_signin_interrupted?"Sign-in interrupted. Request a new code.":"Last sign-in did not finish. Request a new code."):"Sign in for automatic wake",previous_http,false);
}
bool muse_wake_auth_action(const char *op,const char *value) {
    if(!op||!s_saved||!s_login)return false;
    if(!strcmp(op,"abort_wake")){atomic_store(&s_cancel,true);return true;}
    if(!strcmp(op,"cancel")){atomic_store(&s_cancel,true);return true;}
    if(strcmp(op,"send")&&strcmp(op,"code")&&strcmp(op,"select")&&strcmp(op,"factor")&&strcmp(op,"factorcode")&&strcmp(op,"clear")&&strcmp(op,"enable")&&strcmp(op,"contact"))return false;
    if(!value)value="";
    size_t n=strlen(value);if(n>254||!valid_header(value,n)||atomic_load(&s_busy))return false;
    if(!strcmp(op,"code")){if(n<4||n>10)return false;for(size_t i=0;i<n;i++)if(!isdigit((unsigned char)value[i]))return false;}
    if(!strcmp(op,"factor")||!strcmp(op,"factorcode")){
        portENTER_CRITICAL(&s_lock);bool needed=s_status.needs_factor,ready=s_status.factor_ready;unsigned count=s_status.factor_count,selected=s_status.factor_selected,len=selected<5?s_status.factor_lengths[selected]:0;portEXIT_CRITICAL(&s_lock);
        if(!needed||!count||count>5)return false;
        if(!strcmp(op,"factor")){if(n!=1||value[0]<'0'||value[0]>'4'||(unsigned)(value[0]-'0')>=count)return false;}
        else {if(!ready||selected>=count||n!=len)return false;for(size_t i=0;i<n;i++)if(!isdigit((unsigned char)value[i]))return false;}
    }
    if(!strcmp(op,"select")){
        portENTER_CRITICAL(&s_lock);bool choosing=s_status.needs_account;unsigned count=s_status.account_count;portEXIT_CRITICAL(&s_lock);
        if(n!=1||value[0]<'0'||value[0]>'4'||!choosing||(unsigned)(value[0]-'0')>=count)return false;
    }
    if(!strcmp(op,"send")&&(!n||(!strchr(value,'@')&&n<7)))return false;
    action_t *a=heap_caps_calloc(1,sizeof(*a),CAPS);if(!a)return false;
    snprintf(a->op,sizeof(a->op),"%s",op);snprintf(a->value,sizeof(a->value),"%s",value);
    action_t *empty=NULL;
    if(!atomic_compare_exchange_strong(&s_action,&empty,a)){wipe(a,sizeof(*a));free(a);return false;}
    atomic_store(&s_busy,true);state("Queued...",0,!strcmp(op,"code"));
    return true;
}
bool muse_wake_auth_pending(void) {
    return atomic_load(&s_cancel) || atomic_load(&s_action)!=NULL || (s_vm[0]&&s_enabled&&!s_reauth&&esp_timer_get_time()>=s_renew_at);
}
void muse_wake_auth_process(bool (*resolve)(char *,size_t)) {
    action_t *a=atomic_exchange(&s_action,NULL);int http=0;bool running=false,ok=false;
    atomic_store(&s_busy,true);
    s_trace_active=a&&(!strcmp(a->op,"send")||!strcmp(a->op,"code")||!strcmp(a->op,"select")||!strcmp(a->op,"factor")||!strcmp(a->op,"factorcode"));
    if(s_trace_active){
        portENTER_CRITICAL(&s_lock);s_status.busy=true;s_status.last_signin_interrupted=false;
        if(!strcmp(a->op,"code")||!strcmp(a->op,"factorcode")){
            if(s_status.code_submissions<UINT32_MAX)s_status.code_submissions++;
            snprintf(s_status.step,sizeof(s_status.step),"%s",!strcmp(a->op,"factorcode")?"factor-received":"code-received");s_status.http=0;
        }
        if(!strcmp(a->op,"send")){if(s_status.signin_attempt<UINT32_MAX)s_status.signin_attempt++;time_t when=time(NULL);s_status.signin_at=when>=1735689600&&(uint64_t)when<=UINT32_MAX?(uint32_t)when:0;s_status.step[0]=0;s_status.auth_flow[0]=0;s_status.auth_problem[0]=0;s_status.reply_shape[0]=0;s_status.reply_bytes=0;s_status.meta_returned=false;}
        portEXIT_CRITICAL(&s_lock);save_trace();
    }
    if(atomic_exchange(&s_cancel,false)) {
        clear_accounts();clear_factors();
        if(a){wipe(a,sizeof(*a));free(a);}
        if(s_login)wipe(s_login,sizeof(*s_login));
        wipe(s_csrf,sizeof(s_csrf));
        atomic_store(&s_busy,false);state("Sign-in cancelled",0,false);save_trace();s_trace_active=false;return;
    }
    if((!a || !strcmp(a->op,"send") || !strcmp(a->op,"code") || !strcmp(a->op,"factor") || !strcmp(a->op,"factorcode")) && !wifi_mgr_is_connected()) {
        s_renew_at=esp_timer_get_time()+60000000;
        state("Connect Wi-Fi before signing in",0,false);goto done;
    }
    if(a&&!strcmp(a->op,"contact")) {
        portENTER_CRITICAL(&s_lock);snprintf(s_status.contact,sizeof(s_status.contact),"%s",a->value);portEXIT_CRITICAL(&s_lock);
        state("Account ready; tap Send code",0,false);
    } else if(a&&!strcmp(a->op,"clear")) {
        if(config_erase_key(STORE_KEY)){config_erase_key(TRACE_KEY);wipe(s_saved,sizeof(*s_saved));wipe(s_login,sizeof(*s_login));clear_accounts();clear_factors();s_vm[0]=0;s_reauth=false;state("Wake access removed",0,false);}
        else state("Could not remove saved access",0,false);
    } else if(a&&!strcmp(a->op,"enable")) {
        bool old=s_enabled;s_enabled=!strcmp(a->value,"1");if(s_vm[0]&&!persist())s_enabled=old;
        state(s_enabled?"Automatic wake enabled":"Automatic wake off",0,false);
    } else if(a&&!strcmp(a->op,"send")) {
        wipe(s_login,sizeof(*s_login));wipe(s_csrf,sizeof(s_csrf));uuid(s_waterfall);
        clear_accounts();clear_factors();
        s_expected[0]=0;
        state("Preparing secure sign-in...",0,false);
        if(!resolve||!resolve(s_expected,sizeof(s_expected))) {state("Cannot verify paired Muse; try again",0,false);goto done;}
        cJSON *root=request(s_login,"/api/auth/native/restart",true,NULL,NULL,&http);
        const char *csrf=field(root,"csrf_token");
        if(!root||!csrf[0]||strlen(csrf)>=sizeof(s_csrf)){cJSON_Delete(root);state("Sign-in could not start; try again",http,false);goto done;}
        snprintf(s_csrf,sizeof(s_csrf),"%s",csrf);cJSON_Delete(root);
        root=cJSON_CreateObject();if(!root){state("Not enough memory for sign-in",0,false);goto done;}
        cJSON_AddStringToObject(root,"contact_point",a->value);cJSON_AddStringToObject(root,"region","US");
        state("Sending your sign-in code...",0,false);
        cJSON *reply=request(s_login,"/api/auth/native/send-otp",true,root,s_csrf,&http);cJSON_Delete(root);
        ok=reply!=NULL;cJSON_Delete(reply);
        if(ok){portENTER_CRITICAL(&s_lock);snprintf(s_status.contact,sizeof(s_status.contact),"%s",a->value);portEXIT_CRITICAL(&s_lock);}
        state(ok?"Email code sent. Tap Enter email code.":"Code was not sent; try again",http,ok);
    } else if(a&&!strcmp(a->op,"factor")){
        if(!s_expected[0]||!s_csrf[0]){state("Send a new email code first",0,false);clear_factors();goto done;}
        unsigned selected=(unsigned)(a->value[0]-'0');
        portENTER_CRITICAL(&s_lock);unsigned count=s_status.factor_count;s_status.factor_ready=false;portEXIT_CRITICAL(&s_lock);
        if(selected>=count||selected>=5||!s_factors[selected].id[0]){state("Choose an available verification method",0,false);goto done;}
        if(s_factors[selected].sms){
            cJSON *body=cJSON_CreateObject();if(!body){state("Not enough memory for verification",0,false);goto done;}
            cJSON_AddStringToObject(body,"method_id",s_factors[selected].id);state("Sending a security code by text...",0,false);
            cJSON *reply=request(s_login,"/api/auth/native/two-factor-send-code",true,body,s_csrf,&http);cJSON_Delete(body);
            ok=reply!=NULL;cJSON_Delete(reply);if(!ok){code_refused(http,true);goto done;}
        }
        portENTER_CRITICAL(&s_lock);s_status.factor_selected=selected;s_status.factor_ready=true;portEXIT_CRITICAL(&s_lock);
        state(s_factors[selected].sms?"Text sent. Enter its security code.":"Open your authenticator app. Enter its current code.",http,false);
    } else if(a&&(!strcmp(a->op,"code")||!strcmp(a->op,"select")||!strcmp(a->op,"factorcode"))) {
        if(!s_expected[0]||!s_csrf[0]){state("Tap Send code first",0,false);goto done;}
        bool selecting=!strcmp(a->op,"select"),factor=!strcmp(a->op,"factorcode");
        unsigned selected=s_status.factor_selected;
        if(factor&&(selected>=5||!s_factors[selected].id[0])){state("Choose a verification method first",0,false);goto done;}
        state(selecting?"Confirming selected account...":factor?"Checking your security code...":"Checking your email code...",0,false);
        cJSON *body=cJSON_CreateObject();if(!body){state("Not enough memory for sign-in",0,true);goto done;}
        if(factor){cJSON_AddStringToObject(body,"method_id",s_factors[selected].id);cJSON_AddStringToObject(body,"code",a->value);}
        else cJSON_AddStringToObject(body,selecting?"account_id":"otp_code",selecting?s_accounts[a->value[0]-'0']:a->value);
        /* Core2 has no WebAuthn/FIDO support; declare that capability honestly,
         * as the current first-party client does on unsupported hardware. */
        cJSON_AddBoolToObject(body,"security_key_related_origins",false);
        cJSON *reply=request(s_login,factor?"/api/auth/native/two-factor":selecting?"/api/auth/native/select-account":"/api/auth/native/confirm-otp",true,body,s_csrf,&http);cJSON_Delete(body);
        if(!reply){if(selecting)state("Account check failed. Try Continue again.",http,false);else code_refused(http,factor);goto done;}
        const char *flow=field(reply,"registration_state");if(!*flow)flow=field(reply,"flow_state");
        if(!strcmp(flow,"two_factor_required")){
            clear_accounts();bool supported=enter_factors(reply);cJSON_Delete(reply);
            state(supported?(factor?"Choose the next security verification method.":"Email code accepted. Choose your second factor."):"This verification method needs the official Meta app.",http,false);goto done;
        }
        if(!strcmp(flow,"account_selection_required")){
            wipe(s_accounts,sizeof(s_accounts));unsigned count=0;char labels[5][80]={{0}};
            const cJSON *accounts=cJSON_GetObjectItemCaseSensitive(reply,"accounts"),*account;
            if(cJSON_IsArray(accounts))cJSON_ArrayForEach(account,accounts){
                const char *id=field(account,"account_id"),*status=field(account,"account_status");
                if(!*id||strlen(id)>=sizeof(s_accounts[0])||!valid_header(id,strlen(id))||(*status&&strcmp(status,"active")))continue;
                if(count>=5){count=0;break;}
                const cJSON *profiles=cJSON_GetObjectItemCaseSensitive(account,"profiles"),*profile=cJSON_GetArrayItem(profiles,0);
                const char *name=field(profile,"display_name");
                snprintf(s_accounts[count],sizeof(s_accounts[count]),"%s",id);
                snprintf(labels[count],sizeof(labels[count]),"%s",*name?name:"Muse account");
                for(char *p=labels[count];*p;p++)if((unsigned char)*p<32||*p==127)*p=' ';
                count++;
            }
            cJSON_Delete(reply);
            portENTER_CRITICAL(&s_lock);s_status.account_count=count;s_status.needs_account=count>0;memcpy(s_status.account_labels,labels,sizeof(labels));portEXIT_CRITICAL(&s_lock);
            wipe(labels,sizeof(labels));
            state(count?"Choose your account below, then Continue.":"Account selection needs the Muse app",http,false);goto done;
        }
        portENTER_CRITICAL(&s_lock);s_status.needs_account=false;portEXIT_CRITICAL(&s_lock);
        bool extra=strstr(flow,"completion")||strstr(flow,"register")||strstr(flow,"two_factor")||strstr(flow,"disclosure")||strstr(flow,"checkpoint")||!strcmp(flow,"ntp_upsell")||!strcmp(flow,"password_required")||*field(reply,"checkpoint_url");
        if(extra){cJSON_Delete(reply);state("Meta needs an additional sign-in step",http,false);goto done;}
        const cJSON *meta=cJSON_GetObjectItemCaseSensitive(reply,"auth_meta_session");
        bool completed=!strcmp(flow,"completed")||!strcmp(flow,"authenticated")||(!*flow&&*field(meta,"frl_access_token"));
        if(!completed){cJSON_Delete(reply);state("Code was not confirmed. Check or resend.",http,true);goto done;}
        state("Completing Meta sign-in...",0,false);
        completed=complete_meta_session(reply,&http);cJSON_Delete(reply);
        if(!completed){state("Meta session could not finish; resend code",http,false);goto done;}
        state("Verifying your paired Muse...",0,false);
        reply=request(s_login,"/api/auth/save-account",true,NULL,NULL,&http);cJSON_Delete(reply);
        if(http<200||http>=300){state("Account confirmation failed; resend code",http,false);goto done;}
        /* The website completes its session with auth/check after the OTP
         * and save-account stages. An OTP acknowledgement alone isn't login. */
        reply=request(s_login,"/api/auth/check",true,NULL,NULL,&http);
        const cJSON *confirmed=reply?cJSON_GetObjectItemCaseSensitive(reply,"ok"):NULL;
        bool checked=cJSON_IsTrue(confirmed)||(!confirmed&&(*field(reply,"viewer_id")||*field(reply,"access_token")));
        cJSON_Delete(reply);
        if(!checked){state("Session confirmation failed; resend code",http,false);goto done;}
        if(!resolve||!resolve(s_expected,sizeof(s_expected))||!session(s_login,s_expected,&running,&http)||
           !*cookie(s_login,"hatch_sess")||!*cookie(s_login,"hatch_native_auth_device")) {
            state(http==401||http==403?"Meta sign-in needs another step":"Session did not match this Muse",http,false);goto done;
        }
        /* Save as one NVS value; preserve the previous session if commit fails. */
        jar_t *old=s_saved;bool old_enabled=s_enabled;char old_vm[128];snprintf(old_vm,sizeof(old_vm),"%s",s_vm);
        s_saved=s_login;s_login=old;snprintf(s_vm,sizeof(s_vm),"%s",s_expected);s_enabled=true;
        if(!persist()){old=s_saved;s_saved=s_login;s_login=old;snprintf(s_vm,sizeof(s_vm),"%s",old_vm);s_enabled=old_enabled;state("Could not save wake access",0,false);goto done;}
        wipe(s_login,sizeof(*s_login));wipe(s_csrf,sizeof(s_csrf));s_reauth=false;
        clear_accounts();clear_factors();
        s_renew_at=esp_timer_get_time()+6LL*60*60*1000000;
        state("Linked. Automatic wake is ready.",http,false);
    } else if(!a&&s_vm[0]&&s_enabled&&!s_reauth) {
        ok=session(s_saved,s_vm,&running,&http);
        if(s_dirty)persist();
        if(http==401||http==403)s_reauth=true;
        s_renew_at=esp_timer_get_time()+(ok?6LL*60*60:5LL*60)*1000000;
        state(ok?"Wake access renewed":s_reauth?"Wake sign-in expired; sign in again":"Wake check will retry",http,false);
    }
done:
    if(atomic_exchange(&s_cancel,false)){wipe(s_login,sizeof(*s_login));wipe(s_csrf,sizeof(s_csrf));clear_accounts();clear_factors();state("Sign-in cancelled",0,false);}
    if(a){wipe(a,sizeof(*a));free(a);}
    atomic_store(&s_busy,false);
    portENTER_CRITICAL(&s_lock);s_status.busy=false;portEXIT_CRITICAL(&s_lock);
    save_trace();s_trace_active=false;
}
bool muse_wake_auth_wake(const char *expected,int *http) {
    if(http)*http=0;
    if(!s_vm[0]||!s_enabled||s_reauth||!expected||strcmp(expected,s_vm)||atomic_load(&s_busy))return false;
    int64_t now=esp_timer_get_time();
    if(s_last_wake&&now-s_last_wake<60000000)return false;
    s_last_wake=now;atomic_store(&s_busy,true);atomic_store(&s_cancel,false);
    time_t when=time(NULL);
    portENTER_CRITICAL(&s_lock);
    if(s_status.wake_attempts<UINT32_MAX)s_status.wake_attempts++;
    s_status.last_wake_unix=when>0&&(uint64_t)when<=UINT32_MAX?(uint32_t)when:0;
    s_status.last_wake_requested=false;s_status.last_wake_running=false;snprintf(s_status.last_wake_state,sizeof(s_status.last_wake_state),"UNKNOWN");
    portEXIT_CRITICAL(&s_lock);
    snprintf(s_session_state,sizeof(s_session_state),"UNKNOWN");
    int code=0;bool running=false,ok=session(s_saved,expected,&running,&code);
    portENTER_CRITICAL(&s_lock);snprintf(s_status.last_wake_state,sizeof(s_status.last_wake_state),"%s",s_session_state);portEXIT_CRITICAL(&s_lock);
    if(!ok)goto done;
    if(running)goto done;
    state("Waking your Muse...",0,false);
    char attempt[37];uuid(attempt);
    cJSON *body=cJSON_CreateObject();
    if(!body){ok=false;goto done;}
    cJSON_AddStringToObject(body,"vm_id",expected);cJSON_AddNumberToObject(body,"retry_count",0);
    cJSON_AddStringToObject(body,"connect_attempt_id",attempt);
    portENTER_CRITICAL(&s_lock);s_status.last_wake_requested=true;portEXIT_CRITICAL(&s_lock);
    cJSON *reply=request(s_saved,"/api/hatch/vm/wake",true,body,NULL,&code);
    cJSON_Delete(body);cJSON_Delete(reply);
    /* A wake acknowledgement is not readiness; poll the same bound session. */
    int64_t deadline=now+30000000;
    for(unsigned i=0;i<6&&!atomic_load(&s_cancel)&&esp_timer_get_time()<deadline;i++) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        ok=session(s_saved,expected,&running,&code);
        if(ok&&running)break;
        if(code==401||code==403)break;
    }
done:
    portENTER_CRITICAL(&s_lock);s_status.last_wake_running=ok&&running;portEXIT_CRITICAL(&s_lock);
    persist();
    muse_diag_record(MUSE_DIAG_WAKE,0,code,running?1:0,(int)s_status.wake_attempts);
    if(code==401||code==403)s_reauth=true;
    if(http)*http=code;
    atomic_store(&s_cancel,false);
    atomic_store(&s_busy,false);
    state(ok&&running?"Muse is awake; connecting...":s_reauth?"Wake sign-in expired; sign in again":"Muse wake is not ready yet",code,false);
    return ok&&running;
}
