"""Execute the production receiver on adjacent stock-router JSON objects."""
from pathlib import Path
import json,os,shutil,subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
class ObjectFrames(unittest.TestCase):
    def test_adjacent_errors_fragmentation_quoted_braces_and_drop_limits(self):
        protocol=ROOT/'firmware/overlay/esp32/components/muse'
        source=(protocol/'muse_module_llm_protocol.c').read_text(encoding='utf8').split('bool muse_llm_reply_parse(')[0]
        escaped=json.dumps({'text':'A } and { and "quote" and \\ tail','nested':{'x':1}},separators=(',',':'))
        harness=r'''
        #include <assert.h>
        #include <stdio.h>
        static char frames[16][1024];static unsigned count;
        static void accept(const char *data,size_t n,void *ctx){
            (void)ctx;assert(count<16&&n<1024);memcpy(frames[count],data,n);frames[count++][n]=0;
        }
        int main(void){
            char buffer[1024];muse_llm_framer_t f;
            const char *first="{\"request_id\":\"-\",\"work_id\":\"sys\",\"error\":{\"code\":-1}}";
            const char *ack="{\"request_id\":\"live-test-7\",\"data\":{\"seq\":7}}";
            muse_llm_framer_init(&f,buffer,sizeof(buffer));
            for(size_t i=0;i<strlen(first);i++)muse_llm_framer_feed(&f,first+i,1,accept,0);
            assert(count==1&&!strcmp(frames[0],first));
            for(size_t i=0;i<strlen(ack);i++)muse_llm_framer_feed(&f,ack+i,1,accept,0);
            assert(count==2&&!strcmp(frames[1],ack));
            muse_llm_framer_feed(&f,"\n",1,accept,0);assert(count==2);
            const char *quoted=ESCAPED;
            muse_llm_framer_feed(&f,quoted,strlen(quoted),accept,0);
            assert(count==3&&!strcmp(frames[2],quoted));
            muse_llm_framer_feed(&f,ack,strlen(ack),accept,0);assert(count==4);
            count=0;muse_llm_framer_init(&f,buffer,64);
            char big[100];memset(big,'x',sizeof(big));
            muse_llm_framer_feed(&f,big,sizeof(big),accept,0);
            muse_llm_framer_feed(&f,ack,strlen(ack),accept,0);assert(!count);
            muse_llm_framer_feed(&f,"\n",1,accept,0);
            muse_llm_framer_feed(&f,ack,strlen(ack),accept,0);assert(count==1);
            count=0;muse_llm_framer_init(&f,buffer,sizeof(buffer));
            const char bad[]={ '{','"','x','"',':','0',0,'}','\n'};
            muse_llm_framer_feed(&f,bad,sizeof(bad),accept,0);assert(!count);
            muse_llm_framer_feed(&f,ack,strlen(ack),accept,0);assert(count==1);
            puts("ok");return 0;
        }
        '''.replace('ESCAPED',json.dumps(escaped))
        with tempfile.TemporaryDirectory() as directory:
            temp=Path(directory);(temp/'cJSON.h').write_text('typedef struct cJSON cJSON;\n')
            file=temp/'frames.c';file.write_text(source+harness,encoding='utf8')
            out=temp/('frames.exe' if os.name=='nt' else 'frames')
            cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
            if cc:command=[cc,'-std=c11','-I'+str(temp),'-I'+str(protocol),str(file),'-o',str(out)]
            elif shutil.which('cl'):command=['cl','/nologo','/std:c11','/I'+str(temp),'/I'+str(protocol),str(file),'/Fe:'+str(out)]
            else:self.skipTest('C compiler required')
            build=subprocess.run(command,cwd=directory,capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            result=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(),'ok')
