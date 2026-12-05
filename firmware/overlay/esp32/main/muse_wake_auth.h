#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "muse_wake_access.h"

void muse_wake_auth_init(void);
void muse_wake_auth_status(muse_wake_access_status_t *out);
/* Copies and queues UI input; no network or flash work on the UI task. */
bool muse_wake_auth_action(const char *operation, const char *value);
bool muse_wake_auth_pending(void);
/* Called on the existing internal-RAM heartbeat while the account gate is held.
 * resolve must return the selected VM from this device's paired account. */
void muse_wake_auth_process(bool (*resolve)(char *, size_t));
/* Does not submit/replay a conversation. A successful result only means the
 * web session reports RUNNING; the chat owner must still verify Noise. */
bool muse_wake_auth_wake(const char *expected_vm, int *http);
