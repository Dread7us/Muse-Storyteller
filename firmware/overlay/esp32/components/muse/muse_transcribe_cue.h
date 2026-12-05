/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>

typedef enum {
  MUSE_CUE_READY,
  MUSE_CUE_STARTING,
  MUSE_CUE_LISTENING,
  MUSE_CUE_MIC_CHECK,
  MUSE_CUE_SAVING,
  MUSE_CUE_PREPARING,
  MUSE_CUE_SPEAKING,
  MUSE_CUE_PAUSED,
  MUSE_CUE_POLISHING,
  MUSE_CUE_SAVED,
  MUSE_CUE_MODULE,
  MUSE_CUE_WIFI,
  MUSE_CUE_ERROR
} muse_transcribe_cue_t;

typedef struct {
  bool wifi, module_ready, recording, starting, saving, reading, paused;
  bool preparing, polishing, error, has_text, capture_live, fresh;
} muse_transcribe_cue_input_t;

/* Decoding is intentionally not a gate: capture continues during decoding.
 * Only fresh, acknowledged capture may give the user permission to speak. */
static inline muse_transcribe_cue_t
muse_transcribe_cue(muse_transcribe_cue_input_t in) {
  if (in.wifi)
    return MUSE_CUE_WIFI;
  if (in.reading) {
    if (in.paused)
      return MUSE_CUE_PAUSED;
    return in.preparing ? MUSE_CUE_PREPARING : MUSE_CUE_SPEAKING;
  }
  if (in.saving)
    return MUSE_CUE_SAVING;
  if (in.starting)
    return in.module_ready ? MUSE_CUE_STARTING : MUSE_CUE_MODULE;
  if (in.recording) {
    if (!in.module_ready)
      return MUSE_CUE_MODULE;
    return in.fresh && in.capture_live ? MUSE_CUE_LISTENING
                                       : MUSE_CUE_MIC_CHECK;
  }
  if (!in.module_ready)
    return MUSE_CUE_MODULE;
  if (in.error)
    return MUSE_CUE_ERROR;
  if (in.polishing)
    return MUSE_CUE_POLISHING;
  return in.has_text ? MUSE_CUE_SAVED : MUSE_CUE_READY;
}

static inline const char *muse_transcribe_cue_name(muse_transcribe_cue_t cue) {
  static const char *const names[] = {
      "ready",     "starting", "listening", "mic_check", "saving",
      "preparing", "speaking", "paused",    "polishing", "saved",
      "module",    "wifi",     "error"};
  return (unsigned)cue < sizeof(names) / sizeof(names[0]) ? names[cue]
                                                          : "error";
}

/* The header delegates to the same guarded Record/Save actions as the footer. */
static inline unsigned muse_transcribe_cue_action(muse_transcribe_cue_t cue) {
  if (cue == MUSE_CUE_READY || cue == MUSE_CUE_SAVED) return 1;
  if (cue == MUSE_CUE_LISTENING) return 2;
  return 0;
}
static inline unsigned muse_transcribe_input_level(bool live, float db) {
  if (!live || !(db > -65.f)) return 0;
  if (db >= -10.f) return 100;
  return (unsigned)((db + 65.f) * (100.f / 55.f));
}
