/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef enum { MUSE_RECEIPT_WAIT, MUSE_RECEIPT_DONE, MUSE_RECEIPT_FAILED } muse_receipt_t;
/* Only called for an authenticated, matching status response. A quiet player
 * without a receipt is an interruption, never evidence of successful reading. */
static inline muse_receipt_t muse_playback_receipt(uint32_t wanted, uint32_t active,
    uint32_t finished, bool joined, int result, bool busy, unsigned *missing)
{
    if (wanted && finished == wanted && joined && result >= 1 && result <= 3) {
        *missing = 0;
        return result == 1 ? MUSE_RECEIPT_DONE : MUSE_RECEIPT_FAILED;
    }
    if (active == wanted || busy) { *missing = 0; return MUSE_RECEIPT_WAIT; }
    return ++*missing >= 2 ? MUSE_RECEIPT_FAILED : MUSE_RECEIPT_WAIT;
}
