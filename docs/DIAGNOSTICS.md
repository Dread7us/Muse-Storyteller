# Connection and speech diagnostics

Diagnostics stay on the devices. They contain fixed event names, numeric error
codes, uptime, available memory, durations, section numbers and a fingerprint of
an opaque playback job ID. They exclude prompts, transcripts, audio, URLs, email
addresses, cookies, tokens and account identifiers. Logging never contacts Muse.

## Retention and collection

Core2 keeps 64 records, including duplicate counts. Its existing background task saves the
ring in the separate `muse_diag` NVS namespace at idle, with writes normally spaced
at least 15 seconds apart. Flash writes are deferred during audio preparation,
playback and recording. A sudden loss of power before the next safe idle flush
can lose the newest RAM-only events. Stored history survives a normal reboot.
The existing task already has an internal-RAM stack. There is no added persistent
task stack competing with the download queue's DMA-memory reserve. Speech and UI
callbacks only append bounded metadata in memory. `dma_free` and `dma_largest`
in the snapshot show current download headroom.
Clock fields remain zero until a plausible calendar time exists; boot ID and
uptime preserve ordering without inventing a date.

On Core2's maintenance console, `diagnostics.status` returns a JSON snapshot.
`diagnostics.flush` requests a save at the next safe idle opportunity; it does not
interrupt audio. Check `durable`, `persisted`, `sequence` and `write_errors` rather
than assuming a save succeeded. `diagnostics.test` adds an explicitly labelled
synthetic test event and never submits a task or a voice request.

Module logs live under `/var/lib/muse-core2-bridge/diagnostics/`. The current
`events.jsonl` and three rotated files are bounded to about 512 KiB in total.
File creation uses private permissions. A bounded queue isolates writes from the
router and playback; disk errors and a full queue do not block speech.

Use the existing device connection to retrieve these metadata files. Do not restart
ADB, clear pairing, export NVS/account stores or read conversations to collect logs.
Keep a copy of diagnostics before changing a failed state. No public issue upload
is automatic; review any log before sharing it.

## Core2 event interpretation

| Event | Meaning |
|---|---|
| `connect_start`, `connect_result` | Connection attempt and actual HTTP upgrade/result code; 101 means connected. |
| `disconnect`, `connection_retry` | Lost connection or backoff, including status, attempt and wait. |
| `network_state` | Wi-Fi and encrypted-link state, sleep/nap and deliberate offline mode, without network names. |
| `wake_result` | Native wake result code and whether readiness was confirmed. |
| `live_end` | Numeric native call-end reason, HTTP status and malformed-audio count; no captions or server messages. |
| `voice_begin`, `voice_end` | Audio producer selection, preparation duration and producer completion/failure; these do not by themselves prove speaker playback finished. |
| `file_request` | Failed or slow read from the paired Muse reply-file service. |
| `module_rpc` | Module rejection, send failure or missing acknowledgement. |
| `section_wait`, `piper_section` | Preparation milestone or one-section fallback. |
| `voice_recovery` | Recovery attempt, failing stage and checked section prefix. |
| `module_state`, `module_timeout` | Local speech-state transition or expired operation. |

For `file_request`, codes **-201**, **-202**, **-203** distinguish an unavailable
encrypted link, request admission failure, and request deadline expiration.
Positive codes retain the real HTTP status. Expected metadata 404 polling is quiet;
a missing MP3 is logged. Stage **1000 + index** identifies section metadata and
**2000 + index** identifies its MP3, using zero-based indices. Stage 100 is the plan;
3000 is a whole-clip MP3. Detail is elapsed milliseconds.

Connection codes **-207** and **-208** distinguish a failed VM lookup and an
unconfirmed request write. Unconfirmed tasks are not automatically posted again.
Network-state bits are Wi-Fi connected (1), sleep nap requested (2), offline
workspace (4), radio napped (8), Wi-Fi setting enabled (16), encrypted link connected
(32). Stage records whether the screen is asleep. This helps distinguish remote
service failures from local power/radio transitions.

For `module_rpc`, **-204** means no acknowledgement and **-205** means the send was
not accepted; other codes are the Module's original numeric rejection. Operation
stages 1–13 are series_begin, part_begin, chunk, part_end, part_offline, series_seal,
series_status, begin, end, prefix, status, abort, series_abort.

## Module interpretation

Development Live counters include `live_supply` (decoded samples, cumulative decode time and output backlog) and `live_pipe` (samples delivered to local transport, pending packets, partial output and checked speaker credit). Compare their rates to 16,000 samples/second during speech. These are numeric counters; no waveform or caption is logged. They distinguish a slow source/decode path from a local delivery backlog.

Live call summaries also retain captured/transmitted sample counts, dropped capture
frames, empty capture steps and output gap counts. Capture runs independently of
speaker writes. An output gap may be the normal end of a reply; these counters
need timing context and do not by themselves establish an audible fault.

Events show native job start/seal, rejected operations, slow operations, queue
delay, grouped playback ranges and Piper sections. A fixed `kind` further separates
memory (1), timeout (2), integrity (3), decoder/PCM (4), word timing (5), ownership
or session (6), storage (7), cancellation (8), busy queue (9), invalid input (10)
and playback (11). Unknown categories remain zero; the exception text is not saved.

Transport `detail` subcodes distinguish invalid binary header (1), header checksum
(2), invalid binary body (3), base64 encoding (4), body checksum (5), request envelope
(6), request encoding (7), request checksum (8), decoded request structure (9), and
a missing paired session (10). Zero means unclassified. They retain the failure
category without storing the rejected packet or exception text.

During local ASR warm-up, `service_error` / `inspect` / **-23** means speech is not
ready yet. These polling responses can precede normal readiness and do not by
themselves indicate a crash. `service_ready` marks backend initialization; use the
bridge's full startup-health/Whisper-ready check to determine listening readiness.

Correlate producer events with the Module's playback/section events and numeric
service errors to establish whether audio actually finished. Correlate the `job`
number and relative timing across the two logs. A slow successful
operation is not itself a failure. A synthetic diagnostic event is not a real outage.
Logging narrows the cause; it does not promise that an external server will respond.
