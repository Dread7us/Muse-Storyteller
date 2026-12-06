# Release history

## 0.17.6 — Recover a restarted speech service

- Treat a rejected active-playback status probe as an interrupted operation. Use the existing cancellation and Module re-discovery handshake rather than waiting on a service that no longer owns the playback generation.
- Keep confirmed completion separate from interruption; retain the v0.17.5 language, repetition, backlog and playback-receipt repairs.

## 0.17.5 — English dictation and readback recovery

- Add a saved English-only / Auto + translate selector in Offline Transcribe Tools. English-only uses one recognition pass, without an automatic language guess; Auto retains multilingual transcription and English translation.
- Detect long decoder repetition loops conservatively in formatted/readback text, with an explicit omission warning. Keep original transcription and raw English files unchanged. Coalesce queued adjacent audio within bounded decoder windows rather than exhausting the small phrase queue as quickly.
- Retain bounded, generation-specific playback completion receipts. Probe the Module independently while speaking so a lost terminal message cannot leave the reader stuck. Idle without a successful receipt is an interruption, not an excuse to skip unread text. Paused or buffering players remain active.
- Clear stale capture/backlog indicators when a recording is released. Preserve Aria/Piper preferences, recordings, archives and pairing.

## 0.17.4 — Safe caption measurement

- Pass initialized text-layout attributes to the installed LVGL width API, fixing the caption-view panic found during physical replay checks. Add a native regression for that calling convention.
- Route the diagnostic header-click check through the offline workspace so it exercises the same guarded click handler as touch input.

## 0.17.3 — Real input feedback and reliable story admission

- Make the microphone card a guarded Record/Save shortcut, animate a real input-level history, and label Quiet/Good/Loud. Keep New and new capture sessions blank until their own words arrive.
- Recognize spoken story/artwork variants, deliver completed story text before audio verification, and retry deferred native-art worker admission without reducing memory or audio guards. Preserve a valid local prefix for oversized art input.
- Keep an outlined, background-free single-line caption above the playback row when the reader is dismissed. Use real playback word positions and retain paused-word restoration.

## 0.17.2 — Clear artwork and paused-word restoration

- Hide legacy one-line captions along with the dismissed reader so they cannot cover the artwork.
- Restore the current word highlight while paused, retaining the Follow preference and playback position.
- Document the listening cues and reader controls with four privacy-reviewed device captures and dedicated offline transcription and story guides.

## 0.17.1 — Consistent cues and local art under memory pressure

- Replace stale starting/listening hints when the microphone state changes, shorten captions to fit, and label playback as Not recording.
- Retain the network artwork worker's DMA guard. Add a PSRAM-only local frame path when that worker cannot start; cache the plan and draw only when the source or scene changes. Keep the PSRAM reserve, native frame identity and cleanup semantics.

## 0.17.0 — Clear listening cues and a dismissible story reader

- Add a graphical offline microphone card with explicit permission to speak, real input-level bars, separate processing details, saving, readback and pause states. Require fresh Module capture metadata before showing green; a stop request removes permission immediately.
- Add a small close control and a floating Text button for the main reader. Preserve playback, Follow settings and scene progression while dismissed, and refresh word highlighting when restored. Fit the full illustration above the playback row and hide its extra caption while the reader is dismissed.
- Keep the offline workspace, Live conversation and Library text visible; retain existing voice preferences, settings, recordings and pairing.

## 0.16.0 — Readable offline transcripts and guarded local editing

- Reflow artificial capture boundaries into sentences and paragraphs without rewriting the source recording or raw English copy.
- Add optional saved-text polishing with the existing local Qwen model, bounded neighbouring context, complete ordered coverage, progress, cancellation and checkpoint resume. Reject unsafe edits and keep the corresponding input section.
- Keep Original, Raw English and Formatted/AI views separate. Pin playback to one copy across pages, and include derived text and language metadata in SD exports.
- Prefer quiet phrase boundaries over fixed four-second cuts; retain a twelve-second maximum and stabilize low-confidence language switches. Preserve right-aligned Settings information and normal Muse/Aria/Piper preferences.

## 0.15.4 — Restore right-aligned Settings details

- Return compact Settings values to the right of each title, retaining left-side icons. Measure title width to reserve space and keep both labels on one line.
- Preserve the offline workspace, original recordings, language detection, translation and readback controls.

## 0.15.3 — Clear live sessions and readable Settings

- Open offline transcription with a blank view. Add New, preserving old sessions and saving any active recording before clearing.
- Show actual microphone/decoding activity, refresh captured text more often, and bound continuous speech phrases to four seconds with overlap.
- Keep a same-controller health check from cancelling Recorder. Drain and save final words before handing over to a genuinely restarted controller.
- Stack title and status text on compact Settings cards; keep labels on one line and move Offline transcribe to the first row.

## 0.15.1 — Independent offline following

- Enable offline word highlighting independently of the online reader preference; keep manual scrolling and Follow on/off local to the offline workspace.

## 0.15.0 — Offline transcription and English readback

- Add a full-screen, Wi-Fi-paused transcription workspace with explicit Record/Save, language detection, English translation and separate original text. Keep optional compressed audio off by default.
- Reuse the conversation renderer, rich text positions and Piper timing for English readback across pages, with Follow, Pause/Resume, Stop and Restart. Save before returning to Muse; never auto-record at boot.
- Isolate multilingual prefixes in the owned Whisper child. Normal Muse recognition stays English; retain saved Aria, volume, pairing, notifications, recordings and SD contents.

## 0.14.2 — Restore complete saved updates safely

- Fetch and check full archived text after restart before enabling Listen for a shortened preview. Back off failed fetches instead of resubmitting on every display tick.
- Keep receipt order stable when the Module clock resets backward.
- Release deleted preview slots from NVS, while retaining recent replay suppression. Reserve space before growing the inbox so pairing/sign-in storage is not crowded out.

## 0.14.1 — Open the inbox directly

- Show received updates immediately. Move receiving and speech switches into a compact cog menu so messages are not buried below settings.
- Retain the background delivery, storage, deduplication and audio ownership safeguards from 0.14.0.

## 0.14.0 — Proactive updates and a private inbox

- Keep the supported main-chat subscription alive during idle/screen sleep, with existing bounded reconnect/backoff and offline-mode isolation.
- Route unsolicited assistant messages separately from foreground answers; deduplicate IDs and authoritative revisions. Register the authenticated `notification.show` command for explicit reminder delivery.
- Add a compact home Updates button and Settings inbox: unread counts, read/delete/listen actions, receiving/spoken/catch-up controls, Core2 restart-safe previews and separate full-text Module storage.
- Queue matched-volume local announcements behind narration, Live and Recorder; honor mute, retain Stop/Pause and normal story Restart.
- Do not claim phone-push parity or replay of events missed while fully offline. Background wake remains conditional on valid account sign-in.

## 0.13.28 — Buffer measured native timing variation

- Prefill up to 640 ms of Live speech, then refill with checked credit. The flow target plus two in-flight packets remains below the Module's one-second queue bound. Short replies still drain after a bounded quiet interval.
- Preserve the acknowledged-turn upload fix, exact packet recovery, microphone gating, End/Interrupt and ordinary Aria/Piper narration.

## 0.13.27 — Close accepted microphone padding reliably

- After an accepted turn, finish the last captured append with quiet padding and discard only the new padding remainder. Fractional resampling must not keep an acknowledged microphone turn uploading silence forever.
- Preserve all captured samples, pre-acceptance endpointing, the next microphone press, End/Interrupt, and normal narration. Add an executable remainder regression to the production uplink test.

## 0.13.26 — Give received Live speech priority over redundant uploads

- Stop generated quiet input after the server accepts the current microphone press, once captured speech and any partial append have drained. Preserve endpointing silence before acceptance and restore input on the next press; never apply an old press acknowledgement to a new turn.
- Pair symmetric anti-alias filter taps with a proven safe 32-bit accumulator, reducing decode work while preserving the exact PCM output and existing filter continuity.
- Correct the Windows native test driver to use binary PCM streams, and verify full output sample counts.

## 0.13.25 — Measure native supply and speaker delivery separately

- Add bounded numeric sample/decode/queue counters for native Live supply and the local output window. These diagnostics contain no audio, transcript, account information or credentials. They distinguish source starvation from a backed-up local link.
- Retain the compact codec and packet recovery from 0.13.24, with normal narration unchanged.

## 0.13.24 — Compact independent Live audio and packet recovery

- Keep 16 kHz speech, using IMA ADPCM for output with a predictor/index in each checked packet. This halves the coded body while allowing independent decoding, exact retries and interruption without predictor drift. Microphone replies retain the existing mu-law format.
- Retain two output-only packets in flight; keep microphone and flush requests serialized. Return cached acknowledgements for the last two packets without replaying samples or consuming capture again.
- Request a missing sequence instead of ending a Live call when a later output packet arrives first. Conflicting repeats and unavailable audio still fail safely.
- Preserve normal Aria/Piper narration, saved volume, archives, pairing and all USB/ADB settings.

## 0.13.23 — Bounded Live output window

- Return to small-burst JSON framing after physical binary tests showed corruption. Allow two immutable output-only packets in flight, with cumulative acknowledgement; microphone requests and flush barriers remain single outstanding requests.
- Keep listening closed until a real capture request is admitted and until queued output and interrupt flushes finish.
- Physical testing exposed a later-packet rejection that still ended the call; the follow-up 0.13.24 decoder/recovery change addresses it.

## 0.13.22 — Checked binary Live packets and speaker ownership

- Send bounded Live audio bodies through the stock RAW route, with the same audio/metadata checks and immutable retries. Keep JSON controls on the verified 128-byte burst path; do not change ordinary narration transfers.
- Drain interrupted binary framing before replay and ignore obsolete acknowledgements without replaying audio or consuming microphone frames twice.
- Keep the microphone closed for queued speaker audio and its tail, even if a peer asks for capture. Publish pending playback as busy and fence old output after a flush, preventing early listening and stale sample accounting.

## 0.13.21 — Live UART cadence

- Use bounded 256-byte bursts for Live requests, retaining transmit completion checks, pauses, checksums and exact retries. Ordinary control/narration requests keep their existing 128-byte pacing.
- Flush a completed reply's final partial packet after a shorter quiet interval so its final words need not wait behind a full-packet deadline.
- Record bounded numeric Live send durations and packet-arrival timings, without saving audio, captions or account data.

## 0.13.20 — More Live transport headroom

- Carry 160 ms of unchanged 16 kHz mu-law audio per checked packet, amortizing the UART request/acknowledgement and receive-burst overhead. Keep the existing baud rate and hardware configuration.
- Retain the independent capture thread, absolute input clock, bounded speaker credit and exact-packet retries. Accept the earlier microphone profiles for helper compatibility.
- Move larger receive/voice-task scratch packets to bounded PSRAM storage instead of growing the small task stacks. Preserve Aria/Piper narration and all saved device settings.

## 0.13.19 — Feed the Live speaker by verified buffer credit

- Send ready output sooner when the Module's checked buffer is low, rather than adding a fixed wait between every packet. Stop feeding at a bounded target and preserve the existing interrupt flush.
- Keep microphone steps on an absolute 80 ms clock, preventing task-tick rounding from slowing capture over a long call. Faster output delivery never accelerates open microphone input.
- Seal speaker-buffer feedback separately, include the jitter FIFO in its sample count, and retain identical cached acknowledgements on retries. Older helpers retain the conservative pacing path.

## 0.13.18 — Independent microphone and cleaner Live resampling

- Give native microphone capture its own thread and IPC socket. The installed speaker driver blocks for about 20 ms despite its nonblocking flag; it must not pace 10 ms microphone packets.
- Preserve packet retry deduplication, explicit microphone ownership, End/Interrupt, bounded queues, Aria/Piper narration settings and local voice fallback.
- Apply a continuous anti-alias filter before converting native 24 kHz speech to 16 kHz, with less than one millisecond of filter delay.
- Record numeric native call-end reasons and capture starvation/drop counters, without saving speech or transcript contents.

## 0.13.17 — Measure native signal interpretation

- Compare only three non-silent packets' PCM signal statistics and float-range plausibility to check native sample interpretation. No audio or transcript is logged or saved.

## 0.13.16 — Verify native audio format

- Report the first three native audio packets' declared format, rate, channel/frame counts and decoded byte count, without logging or recording the audio. Use these measurements to distinguish stream decoding from speaker/codec distortion.

## 0.13.15 — Use the Core2's register-based AES engine

- Enable hardware AES for the original ESP32 Core2 v1.1 profile. This chip uses register-based blocks rather than the DMA staging path disabled by the shared Muse profile.
- Retain the existing internal DMA reserve, TLS authentication and Noise encryption, with the same native audio format and microphone packets.
- Keep the mutable Noise payload word-aligned behind its WebSocket headroom.

## 0.13.14 — Fit live batches into a TLS record

- Cap each batch at six appends so its NDJSON, Noise envelope and WebSocket header fit within a 16 KiB TLS record.
- Limit detailed successful-transmit timing logs to one per second so diagnostics do not add work to every audio batch. Retain backlog and failure diagnostics.

## 0.13.13 — Service both directions of Live traffic

- Yield the receive pump after its current frame when a Live receive burst has used 10 ms, allowing pending microphone input to run before more inbound decryption.
- Batch up to eight existing microphone appends and retain a bounded sixteen-append uplink poll. Flush immediately when capture runs out, with End checks before each transmission.

## 0.13.12 — Keep Live networking awake and submit complete frames

- Hold the Core2 radio awake for the call, with a balanced release on End or failure, as ordinary network speech already does.
- Reserve 14 bytes of headroom in the existing connection buffer and mask WebSocket payloads in place. Submit a complete batched frame to TLS without extra stack copies or per-frame allocation.
- Separate fixed crypto and TLS-write timings in local diagnostics.

## 0.13.11 — Live timing diagnostics

- Record fixed transmit duration, stream presence and microphone-poll gaps while diagnosing sustained live input. Never log audio or transcript contents.

## 0.13.10 — Low-latency Muse socket

- Disable Nagle buffering on the Core2's Muse TLS socket and verify the option with a readback. Keep normal connection behavior if the socket option is unavailable.
- Retain bounded append batching, packet integrity, compact home-only controls and actual-capture readiness. No PC, ADB or tablet network settings are changed.

## 0.13.9 — Batch microphone appends without delaying capture

- Send the already-captured microphone burst as bounded NDJSON batches, retaining each native append and flushing a partial batch immediately. Avoid a separate network write per 40 ms append.
- Check hang-up before every batch and discard any unsent batch after End.
- Enable the fixed backlog diagnostics in Module-enabled builds.

## 0.13.8 — Continuous live-input transport

- Coalesce each normal live append's WebSocket header and masked payload into one TLS write, reducing small-record overhead while retaining bounded handling of larger frames.
- Add fixed input-backlog and uplink pacing counters to the local diagnostic build, without logging speech or credentials.
- Retain the compact home-only controls and native microphone/turn repairs from 0.13.7.

## 0.13.7 — Native turn endings and a compact home shortcut

- Stream the listening turn to native Muse VAD, replacing the local fixed-amplitude start/stop detector. Release the playback hold when the current input ends or its turn is accepted; tag that signal by microphone press so an old event cannot cut a newer question.
- Offer Send turn while listening and Interrupt during a reply, including the middle front button. Preserve explicit End call, full transcripts and manual scrolling.
- Replace the wide entry bar with a centered 118-pixel Live chat pill. Parent Live controls to home and hide them in Library, popups, menus and other pages. Hide ordinary push-to-talk captions during a live call.
- Announce microphone readiness only after a complete actual capture frame arrives; detect missing/stalled capture, retain error feedback and keep normal speech services available. Add capture counters without storing speech.
- Retain quiet nonzero microphone samples so the native recognizer hears quiet openings and the real noise floor; omit only digital silence or a closed microphone gate.

## 0.13.6 — Use real activity for Live admission

- Enable Live conversation from actual microphone, narration and request state, independently of the avatar's last displayed mode. Check the same admission rule again before opening the call.
- Preserve recording, offline-workspace and pending-Muse-request exclusions, and expose the gate in local UI diagnostics.

## 0.13.5 — Keep live Follow independent

- Toggle live auto-scroll directly from the reader while preserving the saved narration Follow preference.
- Exercise the actual Follow button callback in the device's reader controls check.

## 0.13.4 — Recover a declined live turn

- Return to listening when Muse explicitly declines the current input as side speech; ignore suppression of an older input.
- Retry the same checked packet if a damaged replay follows an already committed packet. Advance only on its valid cached acknowledgement.
- Extend local, content-free diagnostics with native turn events and microphone sending state.

## 0.13.3 — Check complete live packets

- Verify the microphone gate, volume, flush flag, sample count and audio as one packet before committing it. Check reply controls and audio together too, so a damaged packet is retried without changing the stream.
- Keep duplicate acknowledgements idempotent and log only changed field names if a conflicting replay is detected.

## 0.13.2 — Diagnose live input transitions

- Count accepted and rejected microphone samples and expose fixed gate/turn state in local diagnostics without logging speech.
- End an overflowed input stream visibly rather than silently waiting for a reply to incomplete audio.

## 0.13.1 — Keep live calls through rejected packets

- Request a bounded retry for unapplied corrupt packets and temporary queue pressure. Preserve fatal handling for a changed audio sequence or conflicting replay.
- Retain up to 64 complete recent messages in the existing bounded reader buffer, so a live call can scroll beyond four question/reply pairs without increasing its text allocation.

## 0.13.0 — Live conversation on the home screen

- Add a home-screen Live conversation button and balanced End call / Interrupt controls. Keep the avatar, translucent reader, three reader sizes and manual scrolling available during a call.
- Display full recognized sentences and streaming replies in the conversation reader. Update drafts in place and archive finalized turns locally; handle provider partial-input events when available.
- Replace repeatedly reset 4-bit speaker blocks with sample-independent 8-bit mu-law at 16 kHz, carry all quiet audio, assemble complete blocks and add a short playback buffer. Keep the audio device clocked through temporary network gaps and count hardware underruns.
- Preserve ordinary Aria/Piper narration, matched fallback volume, word-following, pairing and sign-in.

## 0.12.8 — Separate adjacent UART replies

- Recognize complete JSON objects even when a stock system error lacks its newline and runs into the next audio acknowledgement. Respect quoted/escaped braces and preserve strict reply identity, size, generation and integrity checks.
- Keep bounded idempotent retries for genuinely missing packets, instead of discarding an otherwise valid acknowledgement because it followed a system message.

## 0.12.7 — Identify rejected packet structure

- Extend live acknowledgement diagnostics with parse offsets and field types only, keeping speech and string contents out of logs.

## 0.12.6 — Diagnose rejected live acknowledgements

- Record fixed framing, memory and call-identity diagnostics when a live acknowledgement is rejected; never log microphone audio, captions or account secrets.

## 0.12.5 — Recover a lost live audio packet

- Pace checked call packets in small UART bursts and retry a missing acknowledgement within a bounded deadline, repairing only the live JSON framing when needed.
- Reuse the same sequence and payload for retries. The Module returns its cached acknowledgement without replaying speaker audio or consuming another microphone frame; Core2 ignores stale acknowledgements.

## 0.12.4 — Preserve the stream between spoken turns

- Wake the native call task without forcing a reconnection when a spoken turn ends or an interruption starts.
- Show listening only after the native call is live and accepting microphone input.

## 0.12.3 — Keep the live conversation page open

- Preserve the call page when listening starts, instead of applying the ordinary push-to-talk transition that reveals the home reader and ends a call on navigation.
- Resolve the Module's installed audio library in the service environment and contain optional live-audio failures without restarting the normal speech worker.

## 0.12.2 — Fit the real-time audio budget

- Reclaim unused Core microphone and MP3 reserves on the Module LLM profile; normal ASR and narration stay on the Module. Size native call queues for this half-duplex link and leave the network reserve unchanged.
- Return to local listening only after matched caller work settles and the speaker drains. A new SDK speech turn begins on actual speech, with a short pre-roll to preserve opening sounds.
- Keep End and Interrupt in a fixed top row, show live captions and expose bounded memory/start-failure diagnostics.

## 0.12.1 — Isolate live calls from normal startup

- Initialize the live-call engine only after an explicit Start; keep synchronization variables in internal memory and large audio buffers in external RAM.
- Gate microphone return during playback and encode silence without an audio payload, preserving UART capacity for the direction currently speaking.
- Show the current live caption on the call page. Keep call failures recoverable through an explicit Start, with no automatic microphone reopening.

## 0.12.0 — Native live conversation

- Add an explicit Start/End call page with live microphone status, automatic turn-taking and an Interrupt button. Stream through Muse’s native call protocol instead of preparing a separate Aria narration file for each reply.
- Use independent checked ADPCM blocks on the local UART and a persistent Module speaker handle. Bound queues, guard call identities, reject corrupted/out-of-order packets, and close failed or abandoned calls without automatically reopening the microphone.
- Keep Aria/Piper storytelling, word-following, offline tools and existing pairing separate. Place live-call working buffers in external memory to protect the network/audio reserve.

## 0.11.4 — Artwork with the protected audio reserve intact

- After moving queued request bytes into PSRAM, require 1 KiB of extra headroom for artwork above the existing 16 KiB transport floor. Keep the 2 KiB contiguous-allocation check. The earlier artwork-only 2 KiB allowance unnecessarily blocked images on a connection that could already deliver audio.
- Continue to prioritize capture and opening audio sections; low-priority artwork never changes the transport's safety limits.

## 0.11.3 — Keep connection bytes outside the transfer reserve

- Put identity responses, authorization copies, handshake buffers and queued request bytes in PSRAM on Muse boards with PSRAM. Preserve their exact bytes and reject external-allocation failure instead of borrowing the protected DMA pool.
- Preserve the existing 16 KiB send reserve and contiguous-allocation floor. Keep original OTA validation behavior; the final repair targets connection buffers rather than changing update policy.

## 0.11.2 — Refresh local artwork on workspace entry
- Rebuild the selected local story's graphics when reopening the local workspace, preventing an unrelated online picture from being reused for a saved local story.

## 0.11.1 — Saved local story covers and picture browsing

- Remember whether the latest saved local turn requested a story, independently of the visible text page or the chat's first topic. Reopening a saved story can rebuild its local graphics without inference or Wi-Fi.
- Put a readable title and illustration number on the offline cover, support plain-text title lines, and add a Scene button to browse pictures without leaving the local reader.

## 0.11.0 — Illustrated storytelling

- Add optional native Muse covers and story scenes. Launch the image helper beside narration, without waiting for generation, through the existing account and paired file connection.
- Add an allocation-bounded offline graphics renderer, with ten setting themes, local covers, scene cues and saved-text reconstruction. Offline AI chat remains independent of Muse and Wi-Fi.
- Add Settings → Storybook, an automatic two-line cover layout, manual picture browsing and scene changes tied to original spoken-text positions. Keep Markdown, reader sizes, word anchors and narration controls intact.
- Validate fixed image names, source and JPEG hashes, byte limits and actual decoding. Keep artwork allocations in PSRAM, preserve audio's internal-memory reserve, prioritize capture/opening buffers and fall back to local graphics on artwork failure.
- Preserve Aria at the user's saved volume, matched-volume Piper, Recorder, archives, pairing and SuperDisplay.

## 0.10.7 — Keep reconnect registration out of the download reserve

- Allocate retained registration JSON in PSRAM on Muse boards with PSRAM. Reconnecting beside a live chat connection must not retain a 2–4 KiB message in the same internal pool whose free-space gate controls sending that message and audio-file requests.
- Preserve the existing 16 KiB total DMA reserve and 2 KiB contiguous-allocation floor. If external allocation fails, report failure rather than silently borrowing the protected internal reserve.

## 0.10.6 — Release settings-worker memory and bound restarted preparation

- Make each local voice-settings save use a one-shot internal-stack worker. Release its stack after the save instead of retaining it indefinitely. On the reference unit the old worker reduced DMA headroom from 20,559 to 16,171 bytes, below the 16,384-byte download gate.
- Arm the missing-audio deadline when a restarted or cached reply's text was already complete before its new audio producer started. Keep the existing matched-volume fallback, with no task resubmission or prefix replay.

## 0.10.5 — Download headroom and initial-audio fallback

- Save Core2 diagnostics from the existing internal-RAM background task. Remove the added persistent stack that left the reference unit below the downloader's 16 KiB DMA reserve and prevented requests from draining.
- If Aria fails before any audio is claimed, read the retained reply through the existing matched-volume Piper path. Keep Aria selected for the next reply; never post the original task again or replay an already-claimed prefix.
- Expose current DMA headroom in diagnostic snapshots and distinguish transport-validation failures with fixed numeric subcodes.

## 0.10.4 — Persistent connection and voice diagnostics

- Retain numeric connection, wake, file-download, Module acknowledgement and section-fallback events after recovery. Store a bounded Core2 ring in its own NVS namespace while playback and recording are idle.
- Add bounded, rotating Module diagnostics on a separate low-priority writer. Record operation latency, queue delays, fixed error categories and resource counters without free-form error messages or personal content.
- Correlate both devices with a fingerprint of the opaque audio job identifier. Preserve unset-clock markers, relative uptime, duplicate counts and storage-error counters.
- Preserve Aria/60%, matched-volume Piper fallback, playback controls, archives and pairing. This release adds evidence collection; it does not claim an unobserved intermittent server problem is permanently fixed.

## 0.10.3 — Reopened local-chat header

- Give the local-chat heading explicit bounds on the compact display, keeping it visible after reopening the page.
- Preserve local question and history order across system-clock changes. Keep original timestamps and text, rebuilding only the pagination index.

## 0.10.2 — Local reader polish

- Bring completed local answers into view, add a clear scrollbar and give the reader more space. Keep the full status available in Tools.
- Save the Read answers aloud preference. Disable switching modes while local work is active. Stop during a recorded question preserves the transcript without asking the AI.

## 0.10.1 — Offline startup

- Read the saved offline selection before the display task starts. Skip the initial Wi-Fi scan, join and Muse connection on an offline boot, then restore Notes or Local AI without starting a recording.

## 0.10.0 — Offline notes and local AI chat

- Add a separate local chat workspace using the installed Qwen 0.5B model, Whisper Base English and Piper. Support hold-to-talk, typed questions, automatic draft/history saving, paged reading and local playback controls.
- Keep full original recorded questions, and send a bounded recent conversation to the small model. Save before inference and deduplicate delivery retries. Run generation away from the UART and display tasks.
- Serialize local chat and transcript cleanup through an exclusive model lease. Release only owned model tasks; recover owned tasks after an interrupted service. Preserve original notes and the separate Muse archive.
- Restore the selected offline workspace after reboot and suppress Wi-Fi joins until Return to Muse. Keep recording, saving and active model work protected from idle sleep.
- Retain the selected online voice and volume. Aria at 60% and the existing matched-volume Piper fallback remain the reference-device preference.

## 0.9.5 — Direct voice recovery and partial word timing

- Rejoin the receiver cache after lost upload acknowledgements before replaying the identical packet. Reject missing/forward-jumped prefixes, and allow a bounded clean retry if the native source changes.
- Bound Direct preparation and no-progress waits. When a Direct message fails, read only that message through the existing matched-volume Piper path; preserve Direct for later messages and never repost the completed task.
- Keep well-spaced acoustic word anchors around ambiguous numbers, group expanded digits by their original display span, and interpolate only gaps. Retain partial anchors when optional analysis is still running. Keep cached replays off the optional analysis thread too.
- Clarify in Sound that Direct waits for a full clip while Aria/Helio buffer by section.

## 0.9.4 — distinguish email and authenticator verification

- Add the standard authenticator-app and SMS second-factor flow returned by Muse. Present server-offered supported methods and validate code length before sending to the second-factor endpoint.
- Label the stages Email code, Two-factor, and App code/SMS code; display the source inside the field and scroll to the next required action. Keep Verify and the keyboard checkmark.
- Distinguish incorrect codes, expired sessions, temporary connection failures and attempt limits. Do not replay verification codes or automatically send more SMS/email messages.
- Save access only after full authentication and matching the existing paired Muse. Keep unsupported security-key and other security checkpoints on the official Meta/Muse flow.

## 0.9.3 — visible sign-in submission and notes recovery

- Add an explicit Verify button to the code form, retain the keyboard checkmark, reject duplicate completion events, and keep entered text if allocation fails.
- Keep sign-in awake for a bounded ten minutes without changing sleep preferences. Persist only a submission count and sanitized processing stage, never the code.
- Add guarded synthetic UI-path tests that require no active challenge and make no authentication request. Native session persistence and standalone cold wake remain unverified until owner sign-in completes.
- Fix offline notes sibling-page cleanup on repeated visits, pause background page polling during local readback, distinguish microphone startup from Listening, and expose recorder errors and AI-copy readiness.

## 0.9.0–0.9.1 — offline notes preview

- Add a separate Wi-Fi-paused local notes workspace using the existing Whisper Base, local LLM cleanup and Piper readback. Preserve original transcripts and optional compressed audio, with existing SD export.
- Protect capture/saving and join local readback before leaving; restore saved networking and Muse voice settings on return.
- Show Starting until the Module confirms recording, before asking the user to speak.

## 0.8.6 — guided on-device sign-in

- Give Muse sign-in its own page under Automatic wake, with the next action visible first and separate from advanced device/SDK credentials.
- Show local submission failures, accept spaces and hyphens around numeric verification codes, and keep only nonsecret queued/not-queued acknowledgements in diagnostics.
- Keep the UI status snapshot in bounded PSRAM. Preserve voice, volume, pairing, archives and existing SuperDisplay routing.
- The real native code-send request and real code-entry callback are verified on the reference M5. Signed-in session persistence and PC-off wake remain pending owner code entry and end-to-end testing.

## 0.8.5 — safe sign-in diagnostics

- Move the account-status snapshot off the small serial task stack and into bounded PSRAM. Keep an allocation-failure response and free the snapshot after each read.
- Avoid copying account labels in the action dispatcher. Keep all account choices and final paired-session checks from the native sign-in preview.

## 0.8.4 — native account selection preview

- Read the native confirmation's `registration_state` and offer its existing account choices on the M5. Keep account identifiers and labels out of diagnostic records.
- Continue only after confirmed authentication or a fresh native completion credential, then validate the session against the gadget's paired Muse before saving access. Stop for registration, consent, security checkpoints and unknown states.
- Record only fixed response field names/types and response size to diagnose protocol changes. Unsynchronized uptime is no longer presented as a sign-in timestamp.
- Preserve pairing, Aria selection, volume, archives and SuperDisplay. Real authenticated wake, reboot persistence and PC-off operation remain pending verification.

## 0.8.3 — persistent sign-in results and legacy cleanup

- Retain only sanitized sign-in stage, HTTP result and known flow/problem names across restarts. Never store the code, account, raw response or credentials in this diagnostic record.
- Reject incomplete native confirmation responses before account/session completion. Preserve pairing and the previous verified session on failure.
- Retire Chrome/native-host installers and USB usage syncing. Keep paired Wi-Fi usage receipts and existing allowance learning/history; reject the obsolete PC queue operation.
- Keep the shared keyboard repair, voice selection, volume and archives. Standalone authenticated wake and automatic reminder delivery remain unverified.

## 0.8.2 — native sign-in completion preview

- Complete the Meta session-bootstrap step when Muse's native OTP response supplies it. Send that credential only to the fixed Meta sign-in endpoint; keep Meta and Muse cookies separate, restrict redirects to authentication paths, and never replay a credential through a redirect.
- Advertise only the native sign-in capabilities implemented by this client. Stop for security checkpoints and account-linking disclosures.
- Separate the Wake access: linked/not linked heading from the existing gadget-pairing status.
- Retain a private last-wake record with the prior server state, whether wake was requested, and whether RUNNING was confirmed. This distinguishes real wake attempts from already-running checks.
- Build, source checks, regression tests, and synthetic sign-in/wake cases passed. Live owner authentication and PC-off wake remain pending.

## 0.8.1 — sign-in and keyboard repair

- Anchor short-screen text entry to the top of the screen. Keep the field, Show control, keyboard and confirmation keys visible for all shared settings forms.
- Complete the separate save-account and auth/check stages before verifying the paired VM. Report a failed stage instead of treating an OTP acknowledgement as a saved login.
- Store the bounded wake-session record as an NVS blob, with compatibility for the earlier string record. Keep session values out of diagnostics.
- Add secret-free sign-in-stage diagnostics and a native short-screen layout regression test.
- Hardware boot, retained settings, and four keyboard forms passed. Live signed-in wake and autonomous reminder delivery remain unverified.

## 0.8.0 — automatic-wake preview

- Add an on-device Muse account and masked email-code sign-in flow under Settings → Muse. Network work runs on the existing background worker.
- Save the session only after its VM matches a fresh lookup through the device's existing pairing. Keep the old session if verification or saving fails.
- Add optional Wi-Fi session renewal and bounded wake attempts after gateway errors. Require actual RUNNING state and the normal Muse connection before declaring success.
- Add an Automatic wake switch and a separate, confirmed Remove wake access action. Preserve pairing, Wi-Fi, playback, voice selection, and archives.
- The web protocol is unofficial. Live owner sign-in and PC-off cold-wake verification remain pending; this preview does not claim those checks have passed.

## 0.7.9

- Run paired VM credential lookup on the existing internal-RAM heartbeat worker. Later reconnects no longer need a new contiguous 8 KiB task stack after display/audio startup.
- Refresh a paired VM route after HTTP 502/503/504, once immediately and then through the existing retry schedule. Leave custom direct VM settings alone; never repost an accepted task.
- Retain the queued-question countdown, Retry now, Cancel, narration and device settings. No PC helper or new credential destination is required.
- Versions 0.7.6–0.7.8 were private diagnostic builds. The rejected wake API experiment is not included in this release; server-side wake access remains unverified.

## 0.7.5

- Keep the current unsent question through transient Muse connection failures. Retry with exponential backoff and equal jitter, capped at 60 seconds between attempts.
- Show the connection attempt, actual retry countdown and HTTP status, with balanced Retry now and Cancel controls. Cancel and a new recording prevent the queued question from being submitted.
- Recover an accepted request by reconnecting and reading its correlated reply, within the existing 15-minute turn limit. Never automatically repost a task with uncertain delivery. Access refusals pause automatic retries for manual attention.

## 0.7.4

- Keep checking for the Module LLM if it powers on after the Core2. Recover an idle serial link on a cooldown, even after multiple missed checks.
- Show when the Core2 is waiting for the Module and reserve the reply progress bar for actual Muse replies.

## 0.7.3

- Wait for Wi-Fi to rejoin after a battery wake, and keep it available while a Muse request is pending.
- Distinguish sending, accepted requests, active work, and reconnection on the Core2. Give accepted requests more time to return a reply.
- On a broken reply stream, reconnect and check for the matching saved response through the existing Muse pairing. Never automatically resubmit an email or other task whose delivery is uncertain.

## 0.7.2

- Reflow short source lines within a paragraph to fit the reader width. Keep blank-line paragraphs, headings, lists, quotes, code, and explicit Markdown line breaks.

## 0.7.1

- Clean up stray spaces, blank lines and paragraph breaks in the conversation reader. Bold speaker labels and keep code indentation, nested lists and word highlighting intact.

## 0.7.0

- Show a live reset countdown in the Muse usage popup using the exact UTC timestamp returned by its subscription-status tool.
- Keep recording the displayed estimate before each verified check. Preserve the last confirmed allowance when a reset is due, until a fresh check confirms the new period.

## 0.6.1

- Learn the Muse allowance estimate from separate prompt, reply and turn counts. Preserve recent calibration history across weekly resets and account for recurring increases while the device is idle.
- Save the displayed estimate at the start of each device check and compare it with the verified reading. Show the latest miss and recent average in the usage popup.

## 0.6.0

- Add **Settings → microSD** for Module LLM card capacity, mounting, safe eject, browsing, text previews, folder creation, move, rename and confirmed deletion.
- Export completed recordings, raw or reviewed transcripts, and a consistent SQLite conversation backup while keeping the device originals. Recorder can export the selected session.
- Offer confirmed FAT32 formatting on Module images that provide the formatter. Copy mounted-card files to a PC through a Module-only USB connection.

## 0.5.12

- Check the weekly Muse allowance through the device’s existing Wi-Fi pairing, on demand and daily while online. Keep the last confirmed reading when Muse cannot complete a check.

## 0.5.11

- Show verified section counts, Aria availability rechecks, and Piper fallback while buffering.
- Recover a missing section even when Muse leaves the generation job without a terminal status. Keep checking each later section for verified online audio.
- Match Piper to the online voice using the shared volume control, including during section-level fallback.

## 0.5.10

- Read any section Muse failed to generate with the installed offline voice and continue with the remaining verified online audio. The device labels the offline section during playback.

## 0.5.9

- Renew the narration retry budget when another verified section completes, so separate interruptions later in a story can each recover.

## 0.5.8

- Check the Module's verified audio before resending a section with a lost confirmation, reducing the wait before narration starts or resumes.

## 0.5.7

- Clear damaged audio-transfer frames in separate steps and retry a lost section-opening acknowledgment sooner.

## 0.5.6

- Recover an interrupted Aria upload during narration and continue from the last acknowledged bytes.
- Reuse checked sections on retry and remove extra readiness checks from the audio transfer.

## 0.5.5

- Fill the startup and reply loading bars from 0% to 100%, with matching labels. The bars fill completely when the voice is ready.

## 0.5.4

- Honor an Offline voice selection while a Muse reply is buffering. Restart reads the same reply through Piper when Offline is selected.

## 0.5.3

- Recover a stalled ASCII upload while narration is acknowledged paused, without cancelling audio, changing its position or discarding checked sections.
- Retry the serial framing repair at most twice for a stuck Resume acknowledgment. Recorder activity and queued user commands retain priority.

## 0.5.2

- Clear the acknowledged paused state when Resume lands exactly at the end of an audio block, allowing the next sentence and its controls to continue normally.
- Keep the device in Buffering when a resume acknowledgment arrives before the next sentence is ready; only actual playback can restore Speaking.

## 0.5.1

- Activate the first conversation page explicitly at startup so the reader updates before any swipe or Settings visit.

## 0.5.0

- Show a full-to-empty work-remaining bar inside the reader and animated startup splash, with current activity, estimated time and real readiness gating.
- Estimate opening preparation from its word count and locally learned response/preparation times. Retain a visible nonzero bar and elapsed-time message when an estimate is exceeded; freeze estimates while paused.
- Overlap local timing-model loading, the first two online synthesis calls and the device's script transfer, retaining all speech, alignment and checksum checks before playback.

## 0.4.1

- Use a dedicated English acoustic CTC model for word boundaries, while Tiny Whisper separately checks generated speech for mismatch/repetition. This avoids zero-length word anchors produced by the former attention-based timing analyzer.
- Preserve the following word and its original highlight span after a bare clock time such as "9:40 will".
- Recheck failed timing jobs using their existing audio, with source/plan/hash checks and metadata backups; no new speech is required for a timing-only repair.
- Reject an unexpected second copy of a phrase, including short whole-script loops; retry recognition before rejecting a suspicious section.
- Explicitly stop the background transfer on Stop, preserving verified sections for Restart.
- Use standard resumable HTTPS for the one-time public checker-model download.

## 0.4.0

- Prepare Helio/Aria narration as bounded sections with two concurrent generation workers, admitting opening sentences before the complete story finishes transferring.
- Check generated speech for script agreement and unexpected repetition using a free English Whisper Tiny model in the existing Muse environment; retry a rejected section once before reporting failure.
- Align each checked section to its exact audio before publishing it. Preserve original UTF-8 word offsets without proportional timing fallback on this path.
- Buffer a complete sentence before playing any of its pieces. Join adjacent ready sentences into bounded native audio calls and report any later buffering explicitly.
- Resume pause and live-volume changes at the actual audio position instead of rewinding to a delayed highlighted word. Avoid bursts of obsolete highlight events.
- Preserve checked section caches across Restart, recover incomplete transfers, and keep Pause/Resume available during a sentence-buffering wait.

## 0.3.9

- Increase interface palette saturation by 12.5%, preserving hue and peak brightness. Colors are precomputed, adding no per-frame color processing.
- Move task-only transcript, archive, usage and Recorder view state into PSRAM to preserve the network's internal-memory reserve after repeated playback and Settings use.

## 0.3.8

- Batch prepared Helio/Aria audio into bounded 32 KiB network reads, while keeping the Module link's individually checked packets at 1536 bytes.
- Avoid a redundant end-of-file request when the final audio size is already known.
- Run optional word alignment in its own low-priority process, with bounded messages, timeouts and worker cleanup; retain complete-audio fallback if analysis fails.
- Poll for replies promptly while voice preparation is active and drain the Core2 UART FIFO earlier, while preserving the encrypted network's memory reserve.
- Add regression coverage for ranged batches, late callbacks, limits, worker failure and isolation from voice-control threads.

## 0.3.7

- Fix Restart after a failed or cancelled direct download by binding healthy work to the new playback generation, or fetching the same existing response afresh when the old job failed.
- Send verified audio blocks as single-layer base64 JSON packets, avoiding the vendor binary RAW framing path that stalled during a longer real reply.
- Escape literal braces inside ordinary JSON strings without changing their decoded text, and clear accumulated parser nesting left by interrupted binary traffic.
- Recover a lost packet before retrying the same offset, with at most two transfer recoveries; coordinate recovery on the UART operation owner so capture, playback, Recorder and queued user actions take priority.
- Keep per-block integrity, duplicate checks, final-file hashing and decoder success mandatory before native playback.
- Distinguish cache, connection, download, transfer and final-check failures on screen. Stop automatic retries on access refusal.
- Add guarded existing-message replay for maintenance without posting a new chat question or adding duplicate archive entries.
- Keep direct cache identity tied to the exact message and script; on a retry, verify the retained prefix and upload only missing audio to the Module.
- Preserve the full prefix acknowledgement when resuming and split a packet at any retained-prefix boundary.
- Give active voice preparation priority over periodic status, usage and archive requests; use a short JSON-only repair for interrupted native packets.

## 0.3.6

- Recover an unresponsive idle UART link after a failed status check and hello timeout, without rebooting either device or restarting the Module's services.
- Limit recovery to two attempts per outage, with a cooldown and a stable-ready period before replenishing the allowance; protect Recorder, listening and playback operations.
- Pace small control/archive JSON messages as well as larger requests in bounded bursts, preserving the exact serialized bytes.
- Add a guarded serial maintenance fixture for checking recovery from an incomplete, non-executable frame.

## 0.3.5

- Fix lost tool-task confirmations: persisted message sequences and live-update sequences use different counters; a valid saved final reply must not be discarded as an old live event.
- Keep long-running Muse tasks open after short progress acknowledgements, until their work finishes or an explicit overall deadline is reached.
- Track running subtasks; unrelated completion events and idle activity cannot prematurely finish them.
- Accept revised final messages and structured transcripts, refreshing stale audio while preserving an active acknowledgement's playback.
- Prepare native narration after task completion, allowing final text to settle before fetching its audio.
- Keep working feedback visible between responses; report task failure and timeout explicitly.

## 0.3.4

- Wait for the vendor's audio handlers during cold startup, then complete the real microphone/decoder warm-up before Ready. Runtime stop retries remain short and bounded.
- Retry one temporary Muse lookup failure during account/setup startup without discarding the first question.
- Allow the factory startup cue only once per boot, using Python's direct atomic directory claim; preserve its original audio asset.
- Add the SDK's direct message-addressed Muse audio route, avoiding per-answer file/helper orchestration. Keep Local, Helio and Aria selectable.
- Clearly label direct narration as using the Muse app's voice and pace; preserve the stored device speed for the other voices.
- Transfer protected native requests in an ASCII envelope so punctuation, Unicode and unmatched code braces cannot confuse the vendor's brace-counting UART extractor.
- Send audio blocks with StackFlow RAW binary framing to avoid base64 on the wire; verify both block metadata and audio before admitting bytes.
- Keep optional alignment on one low-priority CPU thread, preserving time for microphone, UART and controls.
- Use bounded 8 KiB direct audio blocks without a local base64 round trip; retry missing block acknowledgements promptly.
- Limit the extra wait for optional word timing to two seconds after complete audio is ready.
- Re-synchronize interrupted JSON/binary framing when Core2 starts, before opening its voice session.
- Buffer and verify each finished message before playback; continue receiving subsequent messages while cached audio plays.
- Retain cached playback across a connection drop and keep Pause/Resume, Stop, Restart, volume and reader controls in the existing playback path.

## 0.3.3

- Automatically reconnect and resume the same protected native audio job after a temporary Module/service or transfer failure, with at most two recovery attempts.
- Show recovery and buffering status; keep exhausted voice errors visible instead of returning a misleading Ready label.
- Stop retries on permanent synthesis/voice-identity errors and on cancellation; never silently switch the selected voice.
- Keep valid complete audio playing when background timing or optional timing/report cache writes fail.
- Bound the extra wait for background timing; fall back to complete-audio word estimates when necessary.
- Release incomplete decoder/analysis work cleanly on service shutdown, preserving protected MP3 prefixes.
- Preserve the original startup/worker fault when secondary cleanup also fails.

## 0.3.2

- Protect exact UART requests and audio blocks with checksums and exact receiver byte acknowledgements; retry rejected blocks.
- Resume protected interrupted native downloads, including partial caches from before a Module restart.
- Reuse verified complete caches without uploading the same MP3 again.
- Keep the selected Muse voice explicit: preparation failures show an error instead of silently speaking with Piper.
- Give slow Muse replies time to create their audio, with progress and elapsed time visible.
- Add an animated, skippable welcome screen throughout microphone/voice startup.
- Preserve the original Muse MP3 and offer smaller 16 kHz mono delivery through the existing VM helper.
- Overlap native synthesis/encoding, downloading and word-timing analysis, while still requiring complete verified audio before speaking.
- Validate a matched fixed 460800-baud reference link through cold starts; retain the factory 115200-baud public build default.
- Speed up volume processing while preserving every sample and the existing rounding behavior.
- Add regression checks for resume integrity, complete-cache reuse, volume math and compact delivery failure.

Two fresh normal story requests completed in the selected Muse voice. The optimized
reference run began speaking at 91.2 seconds, versus 148.4 seconds before overlapping
preparation. All 103.7 seconds of cached PCM and all 341 scheduled words were retained.
Cached Restart, Pause/Resume, Stop, Settings and reader resizing passed. Linux CI passed
all 39 tests. See [validation scope](docs/VALIDATION.md) for limits and measured results.

## 0.3.1

- Fully download, hash-check and decode native Muse audio before speaking.
- Play ordinary replies in one continuous native call, with all timing prepared first.
- Match the volume scaler's 5 MiB ceiling to the native playback block budget.
- Keep valid audio playing if alignment fails; retain complete-text timing as fallback.
- Persist completed-cache identity and timing so Restart survives Module service restarts.
- Reuse an in-flight download when Stop is followed by Restart during buffering.
- Preserve all PCM through bounded playback blocks for exceptionally long replies.
- Reject early hardware completion instead of treating a shortened clip as successful.
- Handle terminal native-file errors without leaving a request falsely pending.
- Retry interrupted file ranges and lost transfer acknowledgements without duplicating audio.

## 0.3.0

- Corrected published overlay checksums to use canonical LF source bytes on all platforms.
- Added optional native Muse narration and Sound voice-source/voice selectors.
- Verified Helio and Aria without changing the Muse account's global voice.
- Prefetch native audio while Muse prepares its reply; upload/decode off the UI thread.
- Use local forced alignment against the exact script for word-following.
- Keep live volume, pause/resume, stop and cached replay in the existing playback path.
- Verify script identity, selected voice/speed, byte counts and final audio hashes.
- Retain Piper when native preparation is unavailable before playback.
- Keep the confirmed first-press startup repair from 0.2.1.

## 0.2.1

- Start Module discovery during the splash instead of after the boot-animation delay.
- Keep loading visible until local speech is ready; Wi-Fi alone no longer means Ready.
- Distinguish Connecting Muse, Muse Offline and pairing needs from speech readiness.
- Warm the actual Whisper Base decoder with fixed synthetic speech before accepting input.
- Verify live microphone frames and withdraw readiness if capture or the decoder fails.
- Recover the recognizer on the background hello worker, preserving UI responsiveness.

## 0.2.0

- Added the on-device Settings → Voice Commands guide.
- Tapping a muted header speaker now unmutes in place; an enabled speaker opens Sound.
- Added exact “on mute” transcription aliases for Unmute, with standalone-command checks.
- Added an optional, skippable color-avatar splash with a persisted Startup setting.
- Added a separate visible edition version and release-version rules.
- Matched the transport row to the README illustration: equal widths, consistent gaps,
  dark purple Stop/Restart and a lighter Pause/Resume, with correct disabled states.

The initial public source preview preceded numbered edition releases. See
[validation scope](docs/VALIDATION.md) for the distinction between reference builds,
source checks and fresh-device provisioning.
