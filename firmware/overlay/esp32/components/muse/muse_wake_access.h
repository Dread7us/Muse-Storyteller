#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Public UI state only. Session cookies, codes and CSRF values never leave
 * the internal-RAM account worker through this interface. */
typedef struct {
    bool linked, enabled, busy, needs_code, needs_signin;
    unsigned http;
    char step[24];
    char auth_flow[32],auth_problem[40];
    char reply_shape[192];
    unsigned reply_bytes;
    bool needs_account;
    bool needs_factor,factor_ready;
    unsigned factor_count,factor_selected;
    unsigned factor_lengths[5];
    bool factor_sms[5];
    char factor_labels[5][80];
    unsigned account_count;
    char account_labels[5][80];
    bool meta_returned,last_signin_interrupted;
    uint32_t signin_at;
    unsigned signin_attempt;
    unsigned code_submissions;
    bool challenge_active;
    bool session_cookie,device_cookie;
    unsigned cookie_bytes;
    unsigned wake_attempts;
    bool last_wake_requested,last_wake_running;
    uint32_t last_wake_unix;
    char last_wake_state[16];
    char contact[256];
    char message[120];
} muse_wake_access_status_t;
