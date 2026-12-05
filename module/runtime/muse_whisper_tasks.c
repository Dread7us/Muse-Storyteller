/* SPDX-License-Identifier: Apache-2.0
 * Opt-in Whisper prefix adapter. Compile against the target AXERA SDK headers.
 * Loaded only by our isolated Whisper child, never into vendor audio services.
 * No audio, recognised text, credentials, or model weights are written here.
 */
#define _GNU_SOURCE
#include <ax_engine_api.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef int (*run_fn)(AX_ENGINE_HANDLE, AX_ENGINE_IO_T *);
typedef int (*cache_fn)(AX_U64, void *, AX_U32);
static run_fn real_run;
static cache_fn flush_cache, invalidate_cache;
static unsigned long sequence;

int AX_ENGINE_RunSync(AX_ENGINE_HANDLE handle, AX_ENGINE_IO_T *io) {
  if (!real_run) {
    real_run = (run_fn)dlsym(RTLD_NEXT, "AX_ENGINE_RunSync");
    flush_cache = (cache_fn)dlsym(RTLD_NEXT, "AX_SYS_MflushCache");
    invalidate_cache = (cache_fn)dlsym(RTLD_NEXT, "AX_SYS_MinvalidateCache");
  }
  if (!real_run)
    return -1;
  const char *control = getenv("MUSE_WHISPER_TASK_CONTROL");
  const char *report = getenv("MUSE_WHISPER_TASK_REPORT");
  if (!control || !report || !flush_cache || !invalidate_cache || !io ||
      !io->pInputs || !io->pOutputs || io->nInputSize < 1 ||
      io->nOutputSize < 1 || io->pInputs[0].nSize != 16 ||
      io->pOutputs[0].nSize != 4 * 51865 * sizeof(float))
    return real_run(handle, io);
  int *tokens = io->pInputs[0].pVirAddr;
  if (!tokens || tokens[0] != 50258 || tokens[3] != 50363)
    return real_run(handle, io);
  unsigned task = 0, language = 0;
  FILE *f = fopen(control, "r");
  if (f) {
    if (fscanf(f, "%u %u", &task, &language) != 2)
      task = 0;
    fclose(f);
  }
  if ((task != 50358 && task != 50359) ||
      (language && (language < 50259 || language > 50357)))
    return real_run(handle, io);
  tokens[1] = language ? (int)language : 50259;
  tokens[2] = task;
  if (flush_cache(io->pInputs[0].phyAddr, tokens, io->pInputs[0].nSize))
    return -1;
  int result = real_run(handle, io);
  if (result)
    return result;
  AX_ENGINE_IO_BUFFER_T *out = &io->pOutputs[0];
  if (invalidate_cache(out->phyAddr, out->pVirAddr, out->nSize))
    return -1;
  float *logits = out->pVirAddr;
  unsigned selected = language;
  double confidence = 1.;
  if (!language) {
    /* Causal row zero is the decoder prediction after SOT, before the
     * language/task/text tokens. Match Whisper's language-only softmax. */
    selected = 50259;
    for (unsigned i = 50260; i <= 50357; ++i)
      if (logits[i] > logits[selected])
        selected = i;
    double denominator = 0.;
    for (unsigned i = 50259; i <= 50357; ++i)
      denominator += exp((double)logits[i] - logits[selected]);
    confidence = 1. / denominator;
    if (!isfinite(confidence))
      return -1;
    if (tokens[1] != (int)selected) {
      tokens[1] = selected;
      if (flush_cache(io->pInputs[0].phyAddr, tokens, io->pInputs[0].nSize))
        return -1;
      result = real_run(handle, io); /* also replaces the matching KV cache */
      if (result)
        return result;
    }
  }
  char temporary[512];
  if (snprintf(temporary, sizeof(temporary), "%s.new", report) >=
      (int)sizeof(temporary))
    return -1;
  f = fopen(temporary, "w");
  if (!f)
    return -1;
  fchmod(fileno(f), 0600);
  fprintf(f,
          "{\"sequence\":%lu,\"language_token\":%u,\"confidence\":%.6f,"
          "\"task\":%u}\n",
          ++sequence, selected, confidence, task);
  if (fclose(f) || rename(temporary, report))
    return -1;
  return 0;
}
