# Validation scope

Development reference: one physical Core2 v1.1 + Module LLM stack, tested during
October–December 2026. These statements describe observed development checks, not
certification of every installation or a promise about all future upstream versions.

## Edition 0.17.6 — Speech-service interruption recovery

- All 362 source tests passed on Python 3.12 in isolated Linux. The new executable check compiles the production probe response handler: rejected probes use cancellation, wrong request/session/generation responses are ignored, and an idle player without a receipt is not successful completion. The Core2 ESP-IDF build passed.
- The final 0.17.6 image passed guarded application-only write/readback and boot verification. Restarting the Module speech service during a public Piper sample recovered to Ready in 30.62 seconds, including service/model startup; Restart then played and Stop worked. No CPU fault was observed. This is a recovery measurement, not normal voice-start latency. Saved sign-in and Aria/60% were retained. Original recording/text hashes, unaffected Module components and archive integrity matched the pre-repair baseline; SuperDisplay remained running without a routing or configuration change.

## Edition 0.17.5 — Offline dictation and completion recovery

- All 361 source tests passed on Python 3.12 in isolated Linux, including executable C receipt-policy checks, raw-file preservation, repetition safeguards, ordered queued-audio coalescing and saved inactive-status recovery. The ESP-IDF 6.0.1 Core2 application build passed.
- On the reference Module, the installed English recognizer processed a 19.7-second locally synthesized English sample in 4.316 seconds and returned 56 recognized words. English was explicitly selected; no detection confidence was invented. The retained public Spanish clip was detected as Spanish and translated in 6.477 seconds. These are two controlled decoder checks, not a microphone accuracy or universal latency claim.
- The guarded Module update retained all original text/language files, unchanged voice/player components and archive integrity. The first Core2 application passed write/readback, healthy boot and saved sign-in/Aria/60% checks. A subsequent test-only rebuild enables the language-selection bench control; the edition version is unchanged because user-facing behavior is unchanged.
- The final test-instrumented application passed guarded write/readback and healthy boot with saved sign-in and Aria/60%. A temporary local test service deliberately discarded the first completed speech event. A matching joined receipt was returned 0.580 seconds later, and the physical reader advanced to the next page and completed both pages. Pause froze the word position; Resume advanced it, and Stop/Restart worked. No CPU fault was observed.
- The English-only Tools selection was visually verified, and the following real-microphone session reached SPEAK NOW and submitted the English-only recording mode. The input was quiet; this is a capture/control test, not a fresh owner pronunciation/accuracy test. New returned to a blank reader. Both diagnostic sessions were archived separately, and the normal Module service was restored. A fresh owner English dictation test remains pending.
- Original text/language files and the conversation archive were preserved; the voice model, pronunciation, audio-player components and saved preferences were retained. No ADB server, tablet route or SuperDisplay configuration was changed.

## Edition 0.17.4 — Input feedback and collapsed captions

- All 349 source tests passed on Python 3.12 in isolated Linux. All 52 affected native Windows cases, including the caption-API regression, also passed. The ESP-IDF 6.0.1 application build passed. A real 0.17.3 replay exposed a null text-layout-options pointer in the new caption width call; the captured panic decoded to that call. Edition 0.17.4 supplies initialized LVGL attributes, and its new executable regression checks that contract.
- The 0.17.3 microphone check verified actual changing input levels, capture, Save and a blank New view. The existing two owner recordings were reviewed privately to address the misleading non-interactive header, unwanted initial text and input visibility. Public files contain none of those transcripts.
- A real short request containing “creepy pasta” displayed an illustration on 0.17.3. The missing wording variants and audio-verification dependency are repaired; a deferred native-art worker also retries resource admission without lowering its memory reserve. This is not a guarantee that a provider will finish generating native images or that every request will receive one.

- The final 0.17.4 application passed guarded application-only write/readback and boot verification with saved sign-in and Aria/60% retained. The real microphone check invoked the actual header Record/Save click handlers through LVGL events, observed changing input levels, and verified a blank New view. This was an automated callback check, not an owner finger test.
- The physical caption check passed while narration advanced with the reader collapsed. Paused restoration selected the current word; Resume, Stop and Restart passed, including another collapsed playback. No CPU fault was observed during the repaired sequence. Screenshots were captured and visually reviewed. The cached test cover is not evidence of a fresh native generation job completing.
- The two short automated microphone sessions were archived separately from the recording list. All pre-existing original transcript/language hashes and Module runtime hashes matched; the archive passed SQLite integrity. The reference device was returned to normal Muse operation with recording and playback stopped. SuperDisplay's service remained running; this update changed no ADB routing, driver, service, pairing, voice model or volume preference.

## Publication checks — 0.17.2

- The complete final source suite passed **341 tests** on Python 3.12 in an isolated Linux container, including the native C/C++ checks skipped on Windows. The file-batch host harness now includes the production diagnostics header and its existing non-device stubs. The settings-worker harness gives its string-copy stub a distinct name to avoid colliding with newer libc declarations. No test assertions were removed.
- Publication hygiene and staged whitespace checks passed. The four new screenshots were visually reviewed, metadata removed, and their exact hashes pinned. Account/status strips were cropped from the two story images. Personal configuration labels were replaced with generic wording in the public source only.
- The README, offline guide and story guide document the installed controls. The screenshot notes distinguish actual captures from illustrations and state the captured editions. No new firmware was installed for this documentation publication.

## Editions 0.17.0–0.17.2 — Microphone cues and reader visibility

- The source suite passed 317 tests with 19 Windows platform skips before the final caption/paused-selection UI refinements; those refinements passed the application build and physical checks described below. Seven native tests exercise the production cue selector: input level alone cannot permit speech; recording, live frames and fresh status are required; starting, saving, output, pause, offline handoff and stale-frame states override permission correctly. Decoding does not disable simultaneous capture. Seven additional tests run the production local frame/publish functions without a transport implementation, covering unchanged frames, scene progression, allocation failure, the PSRAM reserve, native worker identity and clearing an image.
- The Core2 v1.1 ESP-IDF 6.0.1 builds passed. Font advances were checked against the installed Montserrat data while fitting the additional close button; the existing 14/16-pixel fonts are retained. Versions 0.17.0 and 0.17.1 passed guarded application-only write/readback and healthy boot with saved sign-in and Aria/60% retained. Real microphone checks verified fresh capture/green permission and its removal after Save. Screenshots verified the Listening-to-you hint and explicit reading/paused cues; Piper highlighting and Pause/Resume/Stop passed. These short controlled microphone checks do not establish transcription accuracy.
- The final 0.17.2 application passed guarded write/readback and healthy boot with saved sign-in and Aria/60% retained. Physical tests verified advancing narration metadata with the panel dismissed, an unobstructed illustration and Text control, restoration of the correct highlighted word while paused, and working Resume/Stop. Both the stored Follow preference and playback position were retained. Screenshots were reviewed locally; the final device was left in a fresh offline workspace with recording stopped.
- The artwork check initially hit the existing 17 KiB network-worker DMA gate with 16,063 bytes free. The new local path does not weaken that gate or allocate a network task. Its production frame/publish functions passed native reserve/failure/scene tests. After a fresh boot, the normal worker also displayed a cached native cover and local scenes during the physical reader test; that observation does not establish native network-art availability under all low-memory conditions.
- Pre-install safety checks found the bridge idle, the existing conversation archive and original text/language files. Runtime hashes were recorded for comparison. SuperDisplay reported healthy without a repair. This update contains no Module runtime replacement or ADB routing change.
- Both controlled microphone sessions were moved out of the recordings list into a private device backup after testing. All pre-existing original files and runtime module hashes matched, with the conversation archive retained. Temporary public readback text was used only for playback checks; it was not presented as a recognition result. Source capture text from the controlled sessions was retained separately.

## Edition 0.16.0 — Offline transcript formatting and local editing

- The source suite passed 303 tests with 19 Windows platform skips. New executable checks cover full ordered coverage, preservation of numbers and negations, rejection of unrelated output, cancel/checkpoint/resume, stale-copy invalidation, unexpected model errors and release, separate readback views, weak-language hold, quiet capture boundaries and SD export of each transcript copy. After the reflow implementation was made linear in the number of capture fragments, its nine focused tests passed again.
- The Core2 v1.1 ESP-IDF 6.0.1 application build, guarded application-only write/readback and healthy boot passed. Saved sign-in, Aria/60%, brightness and playback preferences were retained. The real screen showed live section progress, then an AI-copy result after all three sections of the latest saved note completed. Highlighted Piper readback, stationary highlight while paused, Resume, Restart and Stop passed with Wi-Fi off and no reported Core2 fault. Screenshots were reviewed locally; private notes are not published. SuperDisplay reported healthy with no repair or route change.
- The guarded Module update passed readiness and SQLite integrity, retaining all existing conversation messages and the hashes of the original text/language files. Unchanged runtime modules and the installed Whisper prefix adapter retained their hashes. No ADB server, tablet, SuperDisplay, SD format or pairing operation was performed.
- One real saved transcript was processed locally in six sections in 66.77 seconds: four candidates passed conservative checks and two retained their input. A prior larger-prompt experiment produced unrelated repeated text and was rejected. These measurements establish execution and guard behaviour, not transcription accuracy; the resulting text still contains recognition errors. The raw transcript and English translation hashes were unchanged. A native reader check covered every word across both pages of each Original, Raw English, Formatted and AI view. Reflow of a synthetic text over 500 KiB took 1.133 seconds on this Module.
- The Qwen 2.5 0.5B model remains a limited editor. Cleanup is explicit, uses bounded sections with neighbouring context, and retains originals. It cannot reconstruct audio that was not saved or reliably repair severe recognition mistakes. A fresh owner microphone/endurance and bilingual-accuracy test of the new quiet-boundary/language-hold behaviour remains pending.

## Edition 0.15.4 — Right-aligned Settings details

- The UI-only change passed the Core2 v1.1 ESP-IDF build, application-only write/readback and healthy boot with saved sign-in, Aria/60%, brightness and playback preferences retained.
- A real screen capture verified left-side icons/titles and right-side values on one line, including the full “Offline transcribe” title and “Auto / English” value. The offline workspace was left blank, Wi-Fi paused and microphone closed for the owner’s longer bilingual test.
- SuperDisplay reported healthy without a repair or routing change. The recognizer and playback runtime were not updated in this patch; their prior validation remains scoped above/below. The new [bilingual test passage](OFFLINE_TRANSCRIPTION_TEST.md) is an owner test, not an already-passed endurance claim.

## Editions 0.15.0–0.15.3 — Offline transcription workspace

- The source suite passed 293 tests with 19 Windows platform skips. New executable checks cover the exact language-token map, stale/wrong-task result rejection, separate original/English files, reboot recovery, multibyte paging without missing words and refusal to treat missing translation metadata as verified output.
- An isolated Module test decoded a public 17.07-second Spanish clip, detected Spanish (model confidence 0.927) and produced both Spanish transcription and English translation in 6.53 seconds after warm-up. This is one sample, not a language-accuracy or latency guarantee. The reference is the first Spanish training clip in PolyAI/MInDS-14; no private recording was used.
- The opt-in prefix adapter is compiled against the matching AXERA SDK ABI and loaded only into the owned Whisper child. It uses the decoder's causal SOT logits for language detection and the standard Whisper translation task. Its private control files contain task/language metadata, never recorded audio or transcript text. Vendor binaries and model files are retained.
- The guarded Module update passed readiness and SQLite integrity, preserving all existing messages present before installation and unchanged Piper, native audio, pronunciation and notification-store hashes. The 0.15.0 Core2 application passed write/readback, healthy boot, retained sign-in/Aria/60% and a Wi-Fi-off playback check of Pause, Resume, Stop, Restart and advancing/frozen word offsets. A screen review caught the inherited Follow-off preference; 0.15.1 scopes offline highlighting independently. The first owner microphone test captured six English phrases; it then reported a controller interruption. Executable reconnect tests now verify that an unchanged owner cannot cancel capture, and a real owner restart requests a final-word save. The final 0.15.3 Core2 passed application-only write/readback and healthy boot with saved sign-in and Aria/60%. Physical screenshots verified compact Settings titles/statuses, blank New sessions and a visible synchronized highlighted word during paused Piper playback. Pause/Resume/Stop/Restart and complete playback of both fixture pages passed with Wi-Fi off. The temporary public fixture was removed from the recordings list; the owner's captured session was retained. A fresh owner microphone-quality/endurance retest remains pending.
- Updates appear after short phrases, not individual spoken words. English readback uses Piper's existing word timing. Translation errors and low-confidence language guesses remain possible; originals are always retained. The current UI font set may not cover every original-language script, while exported UTF-8 source text is retained.

## Editions 0.14.0–0.14.2 — Proactive updates

- The final source suite passed 287 tests with 19 Windows platform skips. Executable production-code checks cover foreground/background routing, final/delta/structured messages, duplicates and revisions, bounded inbox eviction, mute/busy fences, bounded speech retries, complete-text integrity and fetch backoff. Module tests cover atomic UTF-8 uploads, restart/retry, full-disk isolation, pruning and a backward clock reset.
- Core2 v1.1 passed the ESP-IDF 6.0.1 build, guarded application-only write/readback and healthy boot. Aria, 60% volume, brightness and playback settings were preserved. The separate Module update retained voice-file hashes and passed archive integrity: existing messages were retained across both helper installations; none were deleted by the update.
- A real Muse invocation of `notification.show` reached the Core2 inbox and played through Module LLM. A repeated test notification was suppressed. Four saved previews and replay suppression survived a Core2 reboot. The final build reloaded all 7,950 bytes of a long test update from the Module, including its last sentence, with no reported NVS write errors. Real notification Pause, Resume and Stop passed with Aria/60% unchanged.
- One scheduled test reminder eventually arrived and spoke, but was late: it had not arrived during the initial 150-second observation. Immediate device-command delivery and eventual reminder receipt do not establish a punctuality guarantee for Muse's scheduler.
- The device's automatic-wake sign-in was already unlinked before this change. The owner subsequently completed email/authenticator verification. Both required saved credential flags survived a real Core2 reboot, the post-boot session renewal returned HTTP 200, and the background subscription reopened. A PC-off/phone-closed notification test remains owner-validation work; this does not establish all cold-start conditions. The public SDK does not establish a complete phone-push mirror or guaranteed replay of events missed while powered off.
- The test inbox items were removed separately. Conversation archives, recordings, SD originals and pairing were retained. This work changes no ADB routing, tablet driver or SuperDisplay settings. Existing Live perceptual audio-quality limitations remain outside these notification checks.

## Editions 0.13.20–0.13.24 — Live transport investigation

- The owner continued to report stuttering/scratchiness on 0.13.20. Measured output packets arrived more slowly than their audio duration. A timed, muted real-speaker injection sustained all 128,000 payload samples with one end-of-input gap and no hardware XRUN, separating upstream delivery starvation from speaker scheduling.
- Larger JSON bursts (0.13.21) and short RAW bodies (0.13.22) still produced checked integrity rejects on hardware. They were removed from active playback. The 0.13.23 small-burst JSON window then exposed a missing-sequence rejection that still ended the call. These experiments did not validate clean Live quality.
- Edition 0.13.24 retains small JSON bursts and uses independently decodable IMA output packets, a bounded two-packet output window, serialized microphone requests and flush barriers, and two cached exact acknowledgements. A later packet is rejected with the expected missing sequence rather than immediately cancelling the call. Conflicting repeats remain fatal.
- The source suite passed 269 tests with 19 Windows platform skips. Real SDK C encoder output matches the Module's Python decoder exactly across packet boundaries and independent replay; synthetic waveform error, corrupted packets, invalid predictor states and lengths are checked. An executable window test covers cumulative acknowledgements and loss without skipping microphone frames. A Module test covers a missing first packet followed by recovery without duplicate audio.
- The Core2 ESP-IDF 6.0.1 build, guarded application-only write/readback, healthy boot, saved sign-in and Aria/60% checks passed. The Module retained all existing archive messages and passed database integrity. Three controlled public-input turns completed and returned to listening without call error or input rejects, including a recovered missing packet, but 106 output gaps over 277,760 samples showed unresolved starvation. A gap can also be the normal end of a reply; these counters do not alone measure subjective audio quality.
- Local Piper's public playback test completed with zero Muse posts; Pause/Resume and advancing/paused word highlighting passed. That long, locally synthesized control sample started in 20.92 seconds, so zero synthesis latency is not established. Aria and 60% remained selected afterward.

## Editions 0.13.25–0.13.27 — Native supply and redundant quiet input

- Numeric profiling separated decoded native supply from local delivery. Native decode spent about 1.68 seconds for 93,440 samples in the initial profile; the output queue repeatedly emptied. The code also kept uploading generated silence after the native service had accepted the current press.
- Edition 0.13.26 reduced equivalent filter work and attempted to stop accepted-turn quiet uploads. Three controlled replies completed with no call/input error, but 72 gaps over 257,280 samples remained. A fractional resampler remainder could keep the quiet-upload condition false. Edition 0.13.27 finishes the append containing captured input, then discards only the newly generated padding remainder.
- A 101,000-sample comparison, including full-scale and deterministic random PCM, produced byte-identical filter output across the optimization. The corrected Windows C test driver uses binary input/output and checks full resampled lengths. Executable uplink cases cover a residual padding sample, captured input, partial appends, pre-acceptance quiet and End.
- The 0.13.27 application-only write/readback, healthy boot and retained-settings checks passed. Three controlled public-input turns completed with no call error, input rejects, capture drops or CPU fault. Quiet uploads stopped during replies. Speaker gaps fell to 21 over 256,000 samples (16 seconds), with zero hardware XRUNs; quality remained unresolved and led to the separate prefill change.

## Edition 0.13.28 — Measured jitter cushion

- Replayed the first controlled reply's measured arrival schedule through the real muted Module speaker using 35 fixed 160 ms PCM blocks. The 160 ms prefill produced 18 output gaps; 320 ms produced 4; the chosen 640 ms produced 2. All 89,600 samples played in each run, with zero hardware XRUNs and capture around 16,000 samples/second. No audio was saved, no Muse request was sent and the service was unchanged during those comparison probes. A gap can be the normal end of input; these are transport observations, not an owner listening test.
- The 640 ms prefill has matching checked Core credit. The target plus two in-flight blocks is at most 15,360 samples, below the Module's 16,000-sample FIFO bound. Short input still drains after a bounded quiet interval. The source suite passed 269 tests with 19 Windows platform skips, and the ESP-IDF 6.0.1 build passed.
- The guarded Core2 application-only write/readback, healthy boot, saved sign-in and Aria/60% checks passed. Both deployed Module sources matched the candidate; Recorder and playback were idle, archive integrity passed and all existing messages were retained. SuperDisplay was healthy without repair or ADB/routing changes.
- The fresh physical three-turn public-input test completed and returned to listening after every reply. All 246,400 samples (15.4 seconds) played with zero detected output gaps, zero hardware XRUNs, zero capture drops, zero input rejects and no CPU fault. The synthetic microphone fixture was unloaded after End. This validates that controlled run, not all future network conditions or long-call endurance.
- A user-started real-microphone listening check is pending. Native Live uses the provider's streaming voice, independently of narration's selected Aria/Piper voice; no perceptual clean-audio or zero-latency claim is made before that check.

## Edition 0.13.19 — Live buffer feedback and clock repair

- The source suite passed 261 tests with 19 Windows platform skips. Executable production helpers cover absolute microphone pacing across task ticks, bounded output credit, compatibility without credit, and preserving input pace during accelerated output. Module cases cover credit across router/FIFO moves, flushes and duplicate acknowledgements.
- The ESP-IDF 6.0.1 Core2 build, application-only write/readback, healthy boot and retained sign-in/Aria/60% checks passed. The guarded helper update retained all existing archive messages and passed database integrity.
- The owner test for perceptual Live quality is pending. Output can now refill without waiting a fixed 80 ms per packet, using checked credit for the complete Module backlog and a bounded target. No fast-input or uniformly low cloud latency claim follows from that change alone.

## Edition 0.13.18 — independent capture and filtered Live audio

- Reproduced a speaker/capture scheduling defect on the real Module. Vendor speaker writes blocked for about 19.6 ms while microphone packets arrived every 10 ms. The old combined loop consumed about 8,015 samples/second from a 16 kHz microphone. The candidate's separate socket-owning capture thread consumed about 16,015 samples/second with the same real speaker and microphone. Both short timing checks played digital silence, saved no audio and submitted no Muse request; they do not establish perceptual output quality or cloud response latency.
- The source suite passed 260 tests with 19 Windows platform skips. New executable cases verify capture continues during blocking speaker writes, socket ownership and failure cleanup. Production C resampling tests verify speech-band gain, identical output across packet sizes and attenuation of a synthetic 10 kHz tone before conversion to 16 kHz. The diagnostic tests passed after adding numeric call-end records.
- The ESP-IDF 6.0.1 Core2 build, application-only write/readback, healthy boot, retained sign-in and Aria at 60% passed. The guarded Module update passed readiness and database integrity with all existing archive messages retained. SuperDisplay remained healthy without repair or server changes.
- The owner test recognized the 39-character question, supplied six partial updates and a spoken 164-character reply without call error or input overflow. First observed playback followed the native speech-stopped event by about 3.16 seconds, with polling uncertainty. The owner still reported stuttering/scratchiness; Module counters showed 24 output gaps over 9.8 seconds of speech. This led to the separate 0.13.19 buffer/clock repair. Native Live still uses Muse's live-call voice independently of narration's Aria/Piper selector; local AI and dictation remain separate offline tools.

## Editions 0.13.7–0.13.17 — compact Live controls and sustained microphone input

- The Core2 v1.1 ESP-IDF 6.0.1 candidates compiled successfully. The latest source suite ran 258 tests with 19 Windows platform skips, including production predicates for current/older input identities, press-tagged completion signals, microphone readiness, quiet speech, native append batching and WebSocket framing/write failures.
- An isolated test on the real Module used the candidate's actual capture loop and codec with the existing PCM publication. It received 37,280 real microphone samples and passed 32,000 samples through 25 checked microphone packets; readiness followed a complete capture frame in 129 ms. No synthetic input, speaker playback, Muse request, audio file or service restart was used. This tests local input transport, not native recognition, reply latency or the complete device call.
- The replacement Live chat pill is 118×26 pixels and belongs to home. The actual home screen was captured and visually checked. Final 0.13.17 physical callback checks confirmed visibility on home, hiding in Sound, Settings, Weather, Recorder and the usage popup, and restoration afterward. The code also excludes Library, menus and the splash. The dedicated Live settings page retains its own call controls.
- Early actual-microphone calls exposed sustained-input overflow that the short generated-input tests missed. Bounded append batching and receive-pump fairness helped, but software encryption still fell behind. Enabling the original ESP32's register-based hardware AES path in 0.13.15 removed the observed overflow without the DMA staging allocation used on other chips. TLS authentication, Noise encryption and the internal DMA reserve remain enabled.
- A separate quiet-input run accepted over 1.2 million samples with zero rejects. A user-started physical microphone call then accepted over 3.6 million samples with no observed input overflow or CPU fault, delivered seven partial transcript updates, a final recognized turn and a spoken reply, and returned to listening. The user confirmed the response but reported scratchy/static output. **Clean Live audio has not been validated; its quality remains unresolved.** These checks do not establish long-call or PC-off endurance.
- A fresh ordinary Aria sample on 0.13.15 started in 21.48 seconds and passed Pause/Resume/Stop/Restart and advancing/paused word progress. Restart submitted no additional Muse task. Local Piper on 0.13.14 passed speech, Pause/Resume, highlighting and completion with zero cloud posts. The subsequent editions add bounded format/signal diagnostics and leave normal narration code unchanged.
- The 0.13.17 generated-input format test is separate from the real microphone test. Native output declared 24 kHz mono with an empty sample-type label; non-silent signal statistics support the current PCM16 little-endian interpretation. Actual speaker rate/layout and thresholds matched the installed vendor ABI, with zero reported hardware underruns. These observations do not rule out software jitter, gain or speaker start-up problems. No audio was recorded, and test input was explicitly disabled and freed afterward.
- Final application-only flash/readback, healthy boot, saved sign-in and Aria/60% checks passed on 0.13.17. Both devices were idle, Recorder and Live were closed, archive integrity passed with existing messages, and the existing SuperDisplay connection remained healthy without repair. No ADB server, tablet routing, voice model, pairing, recording or SD original was replaced.

## Editions 0.13.0–0.13.6 home reader and cleaner live audio

- The reference Core2 v1.1 ESP-IDF 6.0.1 build, application-only flash digest, healthy boot and saved sign-in/Aria/60% checks passed on 0.13.6. The source suite ran 253 tests successfully with 19 Windows platform skips; public-tree and all 95 overlay-hash checks passed.
- Production-code tests retain corrected user drafts and full replies, split a 9,000-byte turn without dropping its tail, preserve prior messages and reject late events. The bounded reader now retains up to 64 recent messages within its existing 32 KiB text limit. Final live turns queue for archive sync after End; this is not immediate power-loss durability during a call.
- The actual C mu-law encoder matched all 65,536 PCM inputs against Python's implementation, and its decoder matched all 256 codes. A synthetic speech comparison measured codec SNR of 37.45 dB versus 17.36 dB for the old independently reset 4-bit blocks. This measures digital codec error, not analog speaker noise or perceptual microphone quality.
- The 0.13.5 physical three-turn test passed home entry, provider partial transcripts, full final recognized text, reader resizing, the real Follow button callback, manual-scroll retention, Sound navigation, interruption, automatic listening for another turn and End. Corrupt audio and malformed encoding were retried successfully; a deliberately incomplete UART frame did not end the call. The Module played 197,760 speech samples with zero reported hardware underruns. Interrupt took 1.31 seconds and End 0.81 seconds in that sample.
- The same audio/transcript path is retained in 0.13.6, which replaces presentation-mode gating with actual request/audio activity. Its real active home screen was captured and visually inspected: avatar, translucent Card reader, Follow, End call and Interrupt remain visible. A silent bench input prevented ambient microphone upload during the screenshot check, and the call ended afterward. Live opened again after ordinary Aria and Piper playback, and its home button became available after End without forcing an avatar mode.
- On 0.13.6, a fresh ordinary Aria sample started in 22.81 seconds and passed Pause/Resume/Stop/Restart and advancing/paused word progress. Restart did not post another Muse task. Local Piper then passed playback, Pause/Resume, word progress and completion with zero Muse requests. Aria and 60% remained selected.
- Response latency remains a material limitation. The three-turn live test opened listening in 6.66 seconds and first playback in 22.70 seconds, including the generated 1.62-second question. A later follow-up waited roughly a minute. Earlier 40-second test deadlines therefore reported timeouts even when a later response could arrive; the final test used a 75-second response deadline. These checks do not establish uniformly fast native recognition, immediate input captions, acoustic echo cancellation, or long-call endurance. Fixed native gate/turn diagnostics are available for further investigation without recording speech or captions in logs.
- The guarded Module update preserved all 677 archive messages present before it. The final read-only check counted 678 messages and passed database integrity, with the expected runtime hashes, saved sign-in, Aria/60%, Recorder idle and microphone closed. Voice files, pairing, Wi-Fi, recordings and SD originals were not replaced. SuperDisplay remained healthy on its existing server without a repair or routing change.

## Edition 0.12.8 live-call receiver repair

- Diagnosed an intermittent physical failure: the stock router emitted a 103-byte system error without a newline, immediately followed by the valid 296-byte acknowledgement. The old line receiver rejected the combined 399-byte packet on every retry despite ample memory. The receiver now separates complete JSON objects, respecting quoted and escaped braces. Individual replies still pass the existing strict validation.
- The Core2 v1.1 ESP-IDF 6.0.1 build, application-only digest, healthy boot and saved sign-in/Aria/60% checks passed. The source suite ran 248 tests with 19 Windows platform skips, including the production receiver on adjacent errors, single-byte fragmentation, escaped braces, oversize input and embedded NULs.
- The final physical test completed three generated spoken turns, explicit interruption, automatic listening for a follow-up, recovery after a deliberately incomplete UART frame, and clean End. Listening opened in 1.80 seconds; the first response reached speaker playback 8.92 seconds after Start, including the 1.62-second question. Interrupt responded in 0.53 seconds and End in 0.52 seconds. Four acknowledgement waits recovered with one retry each. No panic, assertion or user-facing call error occurred.
- An earlier cold-route sample on the same repair reached listening in 5.39 seconds and first playback in 13.03 seconds. Connection state, server work and request length affect latency; the warm sample is not a guarantee. Generated fixtures establish the protocol and speaker path, not perceptual microphone quality, echo cancellation or long-call endurance.
- After the final call, a fresh ordinary Aria reply began in 23.83 seconds and passed Pause, Resume, Stop, cached Restart and advancing/paused word highlighting. Restart submitted no extra cloud task. Local Piper then passed speech, Pause/Resume, highlighting and normal completion with zero Muse requests. Aria/60% remained selected, database integrity passed with all original messages retained, and the existing SuperDisplay connection reported healthy without a repair.

## Edition 0.12.5 native live conversation

- The Core2 v1.1 ESP-IDF 6.0.1 build, application-only flash digest, healthy boot and retained sign-in/Aria/60% settings passed. The Windows source suite ran 247 tests with 19 platform skips. Native lifecycle, reply fencing, resampling, UART pacing, exact-packet replay and service-failure isolation execute production code with synthetic input.
- A generated 1.62-second “What is two plus two?” fixture passed a complete three-turn physical call. Listening became ready in 2.64 seconds; the first streamed reply reached the Module's speaker path 9.00 seconds after Start, including the question and turn-ending silence. Explicit interruption responded in 0.52 seconds, a later turn began automatically, and End responded in 0.53 seconds. These are observed samples, not latency guarantees or a perceptual microphone-quality assessment.
- Earlier candidates exposed external-memory allocation pressure, a missing vendor-library lookup in the service environment, a listening transition that navigated away from the call page, and a wake command that forced reconnection. The final integration initializes calls explicitly, preserves the network reserve, resolves the already-installed library and keeps call edges on the existing stream.
- Live captions are not narration's per-word timing. The microphone is gated during speaker playback; Interrupt or the middle front button opens the next turn. Acoustic echo cancellation and automatic full-duplex interruption have not been validated on this stack. Calls never start at boot or automatically reopen the microphone after an error.
- Native calls use the existing Muse account and may consume its allowance. On-device narration usage estimates do not establish exact real-time call consumption; use verified allowance readings. Long-call, poor-network and PC-off live-call endurance remain owner-validation work. The prior standalone Muse wake checks do not prove this new mode under every power/network condition.

## Editions 0.11.0–0.11.4 illustrated stories

- Native Muse generation produced a cover and three scenes on the reference stack. Local graphics appeared first, the checked JPEGs replaced them, narration completed and Pause/Resume/Stop/Restart and word-following passed. Four illustrations do not limit story length.
- A saved local story recreated its cover and browsable scene graphics after reboot with Wi-Fi paused. These are deterministic local drawings, not an on-device diffusion model. Online artwork is not yet included in SD chat exports.
- The combined illustrated story sample began narration in 105.38 seconds, compared with a separate 22.18-second audio-only sample. These were not controlled latency measurements. The native live-call feature uses a separate streaming route; it does not establish faster long-story Aria generation.

## Edition 0.10.7 connection and audio diagnostics

- The Core2 v1.1 ESP-IDF 6.0.1 build, application-only write digest and healthy boot passed. The source regression suite ran 222 tests with 19 Windows platform/dependency skips. Public-tree and overlay-hash checks passed.
- Reproduced a local settings-command resource problem: the old retained worker reduced free DMA memory from 20,559 to 16,171 bytes, below the 16,384-byte download gate. Three unchanged-volume commands on the repaired device each returned to 20,375 bytes. No Muse task was submitted by these local commands.
- Removed the diagnostics worker's separate stack and moved retained reconnect registration JSON to PSRAM. The existing DMA reserve and contiguous-allocation floor remain unchanged. Production allocator tests cover PSRAM, ordinary boards and external-allocation failure without borrowing the internal reserve.
- A labelled synthetic diagnostic record survived a controlled Core2 reboot. Saved sign-in, Aria selection and 60% volume survived too, with zero diagnostic-storage errors. Sudden power loss before the next idle flush can still lose recent RAM-only events.
- A fresh harmless Aria reply started in 17.22 seconds on the reference device. Pause, Resume, Stop, Restart and advancing/paused word progress passed. Restart did not submit another Muse question. This is a short observed sample, not a latency guarantee for longer stories or a cold backend.
- A deliberately nonexistent audio-cache fixture progressed to local Piper speech after 95.01 seconds, advanced word highlighting and completed without submitting a Muse task. The selected voice stayed Aria at 60%, with the existing offline gain-matching path unchanged.
- The next fresh Aria reply started in 23.56 seconds and again passed Pause, Resume, Stop and Restart. Word progress advanced after Resume, and no user-facing voice error occurred. DMA headroom remained 20,371 bytes after playback, above the unchanged 16,384-byte reserve. The two normal Aria samples did not require automatic producer recovery.
- Phone-style notification mirroring is not implemented. Automatic wake and an active chat connection do not establish reminder delivery while the device is idle.

## Edition 0.10.3 offline workspace

- The Core2 v1.1 ESP-IDF 6.0.1 build and application-only flash digest passed. The source suite ran 209 tests successfully, with 19 platform/dependency skips on Windows. Publication hygiene and overlay hash checks passed.
- The installed Qwen 0.5B model answered the synthetic two-plus-two question on the Module in 5.52 seconds. The final Core2 Notes → Local AI → Muse workflow answered in 6.77 seconds, with Wi-Fi paused and no Muse question posted. These are short-test observations, not a latency promise for longer prompts.
- An offline reboot retained the saved chat and native Muse sign-in. The boot log confirmed that initial Wi-Fi/Muse connection was skipped, with no Wi-Fi join event observed; Return to Muse restored connectivity and Aria at 60%. No recording started automatically.
- A saved, harmless Aria test reply played on the real Module. Pause, Resume, Stop, Restart and advancing word highlighting passed; word progress stopped while paused. Restart did not post a new Muse task. The 1.2-second start was a cached replay, not a measurement of fresh cloud generation.
- Local history, UTF-8 pagination, bounded recent context, retry deduplication, cancellation, interrupted-work recovery, original transcript preservation and full recorded-question retrieval are covered by synthetic tests. Recording input must finish before inference starts. The small model remains fallible and has no Muse/email/internet tools.
- A fresh owner microphone test in the new local-chat screen remains useful; synthetic text/model tests do not establish microphone accuracy in a particular room. PC-off/phone-closed cold waking of the Muse backend remains a separate pending check. SuperDisplay's service remained running; its server, drivers and tablet routing were not changed.

## Edition 0.9.5 Direct voice repair

- Observed the reference device's error 24 after a partial Direct transfer. A monitored playback-only Restart reproduced lost chunk acknowledgements and recovered the original reply to a complete 1.4 MB online clip. The email-processing task was not posted again.
- Seven focused production C++ cases passed for committed/uncommitted lost acknowledgements, missing/forward cache state, cancellation, provider isolation, and same-message local fallback. The source regression run passed 195 tests with 19 platform/dependency skips, including partial timing around a long identifier and retaining acoustic anchors during optional timing timeout.
- Core2 v1.1 ESP-IDF 6.0.1 build, application-only write digest, healthy boot and retained Direct/60% settings passed. Saved automatic-wake access survived the update. The guarded Module update passed readiness and archive integrity with the original 607 messages retained.
- A nonexistent synthetic Direct audio ID exercised automatic local fallback on the physical device. Speech began in 16.83 seconds, Pause and Resume acknowledged, and the reader reached byte 109 of 109 with no voice error. No email task or chat prompt was submitted by that fixture.
- A separate harmless one-sentence cloud question used actual Direct audio: 24,960 checked bytes, speech start in 13.73 seconds, speaker activity and normal completion verified. Direct selection, volume and sign-in stayed saved.
- After the Module service restarted, the existing short Direct sample replayed from its checked cache. The playback report verified 99,840 of 99,840 PCM bytes and normal completion. Optional alignment on a loaded cache now runs off the playback thread with a short wait budget.
- New long-number timing is covered by synthetic tests. A new owner long-identifier readback is still needed to assess perceptual sync. Direct still requires a full download; these results do not establish fast startup for every long reply. PC-off/phone-closed cold wake remains pending.

## Edition 0.9.4 second-factor support

- A real owner email code was accepted with HTTP 200 / two_factor_required on the reference Core2. The previous screen did not support that next step, and entering app codes in its email field was not a valid second-factor submission.
- Fifty-one native production-code cases passed, including authenticator completion, explicit SMS sending, rejected/expired/rate-limited codes, unsupported factors, cancellation and saving only after session verification. Ten email callback cases and thirteen authenticator callback cases passed with synthetic input; no owner codes were read.
- The Core2 v1.1 ESP-IDF 6.0.1 build, application-only flash digest, healthy boot and retained Aria/60% settings passed. The source regression run passed 187 tests with 19 platform/dependency skips. A code-free page screenshot could not be retrieved, so the new labels have not been visually verified from a device image. The owner completed email and authenticator verification through the actual M5 forms. The native Meta bootstrap, session check and paired-VM match succeeded; saved access survived an intentional Core2 reboot. A subsequent benign cloud request completed with downloaded online voice, and the device reported Muse Connected / link Online. A native wake request was recorded, but the API readiness state remained unknown; that is not proof of a cold VM wake. The PC-off/phone-closed test is still pending.

## Edition 0.9.3 connection/sign-in repair

- ESP-IDF 6.0.1 Core2 v1.1 build passed. The Windows source regression run passed 187 tests, with 19 platform/dependency skips. Forty-one production native-auth cases and ten production code-entry normalization/queue-rejection cases passed using synthetic fixtures only.
- The live reference device reproduced gateway HTTP 502 while Wi-Fi and the Module speech bridge were healthy. No saved automatic-wake session was present. This does not establish that account access will cure every cloud outage.
- The application-only flash digest, healthy boot and retained Aria/60% settings passed on the reference Core2. Both the real Verify click event and the real numeric-keyboard checkmark event reached the native worker, which rejected the fixed synthetic input before any HTTP because no live challenge existed. Reboot persistence of a real session and PC-off cold wake remain pending. A successful code-send response is not proof of completed sign-in.
- The Module offline-notes update booted ready and the archive integrity check passed. Core2 v0.9.1 entry/Tools/exit kept recording inactive, disconnected/rejoined Wi-Fi and retained Aria at 60%; no cloud question was posted. Two consecutive final-patch entry/Tools/exit cycles passed, retaining the selected voice and volume, restoring Wi-Fi and posting no cloud questions. An owner microphone capture test remains pending.

## Edition 0.8.6 automatic-wake preview

- ESP-IDF 6.0.1 Core2 v1.1 build passed. Application-only installation, flash digest verification, healthy boot, advancing UI frames, and retained Aria/60% volume, brightness, speed, speaker state, and reader size passed on the reference device.
- Forty native C11 tests execute the production authentication/wake implementation with synthetic HTTP responses. They cover matching and mismatched accounts, invalid codes, security checkpoints, failed persistence, warm and cold session states, cookie rotation, expired access, cancellation, offline operations, allocation failure, fixed-origin/path restrictions, wake cooldown, native account selection, incomplete confirmations and sanitized diagnostic persistence.
- The existing regression run reported 184 tests, with 19 platform-specific skips on Windows. Publication hygiene passed for the isolated candidate.
- An anonymous first-party login-start request returned HTTP 201 with a CSRF token using ordinary certificate-verified TLS and an honest application User-Agent. This did not send an account code or prove signed-in wake access.
- The real sign-in screen was captured and inspected. Owner code entry, session persistence after reboot, real dormant-VM wake, and PC-off/phone-app-closed operation are pending. Do not infer these outcomes from a successful build or fixture test.
- Existing pairing, Module services, and SuperDisplay routing were not replaced. No browser cookies were exported, and no account state belongs in this repository.
- The owner's real v0.8.3 attempt reached HTTP 200 at code confirmation but did not save a verified session. Current first-party client code uses `registration_state` and account selection; v0.8.4 adds those paths. Fixture success does not establish real sign-in success.
- Hardware status polling found a serial-task stack overflow in the expanded v0.8.4 diagnostic. v0.8.5 moves that snapshot to PSRAM and removes the large action-dispatch temporary. Application-only installation and retained-settings/healthy-boot checks passed. Ten consecutive live status reads returned with no panic or restart. Live sign-in verification remains required.
- The legacy PC usage queue and Chrome/native-host source installers were retired. The independent M5 Wi-Fi reading receipt and allowance history remain. The PC alert monitor reads only confirmed receipt metadata, and does not run while its PC is off.
- v0.8.6 application-only flash digest, healthy boot and retained settings passed. The real sign-in screen was inspected with Send verification code visible. One native code request returned HTTP 201 / `otp_sent`, and the opened code form's actual sign-in callback was verified without reading the code. Ten synthetic cases exercised the production code-entry callback, including separators, invalid input and queue rejection. These checks do not establish signed-in access.

## Edition 0.7.9 reconnect repair

- Windows regression run: 180 tests, 19 platform/dependency skips. The production credential dispatcher completed once, preserved a busy request, and refused invalid buffers or a not-ready startup without waiting. Retry tests include gateway-only route refresh and protection of direct/custom routes.
- Full Core2 v1.1 build passed with ESP-IDF 6.0.1. The application-only image was digest-verified on the reference device, followed by a healthy boot, ready Module bridge and retained settings.
- One harmless two-sentence cloud request connected after that reboot and was submitted once. Speech began after 20.6 seconds. Pause and Resume were acknowledged; the cached narration completed with advancing word positions and responsive UI. Aria and 60% volume were retained.
- The connected test does not establish recovery from every sleeping/unavailable cloud instance. The independent battery/power-bank test is pending owner feedback. Earlier observed HTTP 502 failures and the wake probe's HTTP 401 are distinct from the corrected local task-allocation hazard.
- The private wake experiment was removed. This release adds no wake endpoint or credential destination, and does not use a PC or browser helper for connection recovery. A server outage or access refusal remains outside what local retries can guarantee.

## What was exercised

- English Whisper Base through hold-to-talk and Recorder, including final-word draining.
- Local Piper narration, sentence-aware buffering, speed choices and punctuation handling.
- Pause/Resume; Stop from paused; Restart from paused and after Stop; native word-position reset.
- The full reader text, word highlighting, three reader sizes, and scrolling.
- Actual volume changes, out-of-range rejection, brightness, speed and mute/unmute.
- Muted-header screenshot checks: MUTED and its icon appear, then the retained volume returns on unmute.
- Settings restoration, archive integrity and protected Module-source checks after tests.
- The usage popup’s on-demand website-to-device sync in the maintainer’s configured PC setup.
- Owner feedback on weather, library save/open/resume, Recorder capture and transcription.

The control tests used a synthetic local story and transient reader entries, without
posting a new Muse question or adding test messages to the saved archive. Public tests
also use synthetic fixtures. Personal clips, transcripts and device reports are not published.

## Edition 0.2.0 reference checks

The application-only image was written with digest verification, then observed through
one healthy Core2 boot, a ready Module bridge and advancing UI heartbeats. The saved
30% volume was retained. No NVS erase was performed.

Device callback checks confirmed that a muted-header tap unmutes without opening
Settings, while an enabled-header tap opens Sound. The exact “on mute” alias was
handled locally. The Voice Commands guide and compact Startup page were captured
from the device. Both splash preferences survived separate guarded reboots; the final
color-avatar preview and visible version were inspected on the corrected image.

Pause and Resume were acknowledged by the playback owner; Stop returned it to Ready,
and Restart began local playback again. The final transport screenshot was inspected
for equal spacing, purple colors and the paused Resume label. Test entries were cleared
and the previous mute state was restored.

The public source passed publication checks, portable tests and ESP32 compiler checks
for the changed UI/settings sources plus the new startup and encoded-avatar sources.
Native C command-boundary cases passed on the Module as an additional check.

## Recognition comparison

The same roughly thirty-second English clip was processed by the original recognizer,
Whisper Base and Whisper Small. Under the comparison’s normalization of equivalent
numbers/currency and acronym spelling, the original had 11 errors in 47 reference words;
Base and Small each had zero. Base decoding was roughly 3.4 seconds versus Small’s
9.3 seconds on that clip. Base was selected for the better speed/accuracy tradeoff there.

This is **one controlled comparison**, not a broad word-error-rate benchmark. Accent,
distance, noise, speech length and hardware load can change results. Model loading adds
startup time; keeping Base loaded avoids repeating that load for every recording.

## Public source checks

The isolated public SDK preparation passed its pinned-source checks. ESP32 compiler
checks passed for the sanitized UI, input, settings, weather and LVGL renderer sources.
The GitHub portable suite also passed, including native command-parser checks. A full
cold build/link of the sanitized profile was not completed for this source preview;
the complete built/flashed application checks above refer to the reference installation.

## Current boundaries

- The public weather configuration and generic self-test greeting differ from the private
  reference build; no maintainer location is embedded.
- Factory provisioning, automatic installation/rollback on every vendor firmware, and
  other M5 hosts are not validated by this release.
- Replay controls use the current reply text retained in Core2 RAM. Complete native
  audio caches and timing can survive a Module service restart, while the Core2 still
  holds that reply. This does not restore playback controls after a Core2 reboot,
  regenerate a missing answer, fetch an old web chat, or remove response-size bounds.
- Local library recall and bounded recent context are not unlimited or perfect memory.
- AI transcript review is a suggestion. Raw transcription remains available and the
  reviewer can reject or defer uncertain edits.
- The local estimate remains approximate between verified Muse allowance checks.
- There is no auto-rotation feature or claim of a sustained 60 fps on this hardware.

The CI checks source integrity, explicit-command boundaries, portable runtime behavior
and publication hygiene. It does not record audio, run NPU models, or test a real board.

## Edition 0.6.0 removable storage checks

Portable tests cover folder navigation, rename, move, confirmed deletion, card-swap
protection during format, exclusion of onboard eMMC, consistent SQLite backups, selected
transcript export, and recovery from a full card. The tests use temporary files and a
simulated card. The reference Module's 32 GB FAT card was verified through a read-only view
of its automatic mount. The application-only Core2 update passed digest, boot, and settings
checks, and the Module runtime passed readiness and archive integrity checks. In a later
maintenance check, the card was backed up and formatted as FAT32, then remounted. A synthetic
export with compressed audio, raw and reviewed transcripts, and a SQLite archive passed
preview and checksum-verified USB copy checks. The test export was removed afterward.

## Edition 0.6.1 allowance accuracy checks

The reference Core2 image passed application digest, boot, and saved settings checks.
The Module update preserved its existing allowance anchor and learned rate. Portable tests
use synthetic readings to verify check-start predictions, repeated deliveries, reset
boundaries, and equal-sized accuracy comparisons. Live accuracy history builds from
subsequent verified checks.

## Edition 0.7.0 reset countdown checks

The Core2 application passed compilation, flash digest, healthy boot, advancing UI
frames, and saved voice, volume and playback-setting checks. The Module estimator
update preserved its calibration anchor, counters and prior learned rate.

The real device's Check now action completed through diagnostic UI control. The
result included an exact reset timestamp, and the check-start estimate and verified
reading were saved in the private accuracy history. Successive device status samples
confirmed the countdown decreased with elapsed time. A native screenshot confirmed the
countdown, sync status, accuracy text and both buttons fit inside the popup. The tablet's
SuperDisplay tunnel and established display connection remained active.

The portable suite ran 121 tests successfully on Windows with 21 platform-dependent
skips. Reset-time tests cover invalid or conflicting timestamps, expiry without an
assumed allowance reset, clock changes, reboot behavior, legacy date-only checks and
new weekly periods. The C helper's timer-wrap regression runs on hosts with a native
C compiler. The reference firmware build and live countdown supplied device coverage.

## Edition 0.7.1 reader formatting checks

The Core2 firmware compiled and passed the application size check. Ten native
renderer cases passed, including paragraph boundaries, whitespace cleanup,
source offsets for word highlighting, code indentation, and link hit ranges.
Five reader layout cases and four conversation model cases also passed on Windows.
The portable suite ran 121 cases with 21 platform-dependent skips.

The Core2 application passed flash digest and boot checks. The built-in local
playback sample completed after a pause and resume, with advancing word offsets.
A device screenshot captured the bold speaker label and active word highlight.
Voice and volume settings passed the before-and-after check. The tablet route
remained healthy during the update.

## Edition 0.7.5 connection retries

The Core2 application compiled and passed app-only flash readback, startup, UI
heartbeat and saved-setting checks. The first installation was rolled back when
the short UI startup check did not pass; the final check waits for the splash to
close and an advancing UI heartbeat before accepting the installation.

On the reference device, simulated HTTP 502 connection failures exercised the
actual retry state and countdown. Retry now advanced the pending attempt in about
1.4 seconds. Cancel ended the queued question with no chat submission. A separate
test survived three simulated connection failures, submitted one harmless prompt
exactly once, then received and played real Aria audio through completion with
advancing word highlighting. A framebuffer capture was inspected for the retry
status and balanced controls. A local narration regression check passed Pause,
Resume, Stop and Restart after recovery, with voice and volume unchanged. These
checks do not force an outage in Muse itself.

The portable suite runs 176 cases on Windows, with 19 platform-dependent skips.
New native tests execute the production queued-request code for backoff/jitter
bounds, transient errors, authentication refusals, Wi-Fi recovery, cancellation
during connection, a full command queue, replacement by a new question, and the
real retry deadline. Existing lifecycle tests cover correlated saved replies and
protection against duplicate submission. Unsent requests live in RAM; they do not
survive a Core2 reboot. Accepted-request recovery retains the 15-minute turn cap.

## Edition 0.7.4 late Module startup

The Core2 waited while the Module's voice service was unavailable for about 75 seconds.
The reply progress bar stayed hidden. The Core2 reached Ready about 30 seconds after
the service was started, without restarting the Core2. The local playback test
started on the Module speaker and finished normally. The application flash passed
readback verification and retained the saved voice selection and volume.

The UART host tests exercise recovery across five missed intervals, the cooldown,
and protection for recording and active narration.

## Edition 0.7.3 Muse connection recovery

The native lifecycle harness checks an accepted turn still waiting at 67 seconds,
the bounded unconfirmed-send timeout, saved-reply correlation and deduplication,
and recovery that reads the reply without submitting another prompt. The Core2
application built within its slot, passed flash readback, and booted with the existing
voice and volume. A harmless request on the connected Core2 was accepted in about
2 seconds and the turn completed in about 17 seconds. These checks do not reproduce
the original email timeout or the full battery-only hardware setup.

## Edition 0.7.2 paragraph wrapping checks

Twelve native renderer cases passed, covering prose reflow, explicit line breaks,
structured blocks, and word offsets. A representative saved reply reflowed
within its original paragraph boundaries, and every word mapped to the correct
display range. The portable suite ran 121 cases with 21 platform-dependent skips.
The firmware passed build, flash digest, and boot checks. On Core2, the local
playback sample finished after pause and resume with advancing word highlights
and the saved voice settings intact. SuperDisplay's tablet route remained healthy.

## Edition 0.2.1 startup checks

The firmware compiled and the application-only update passed digest and healthy-boot
checks, with advancing UI heartbeats and the saved 30% volume retained. The installed
Module passed actual Whisper synthetic-speech warm-up and readiness inspection.
A guarded voice-service cold restart changed the real Core2 header to Loading Voice
and back to Ready after recovery. Stale-capture and failed-health rejection tests passed.
The owner confirmed the first press goes straight to Listening and captures the beginning.


## Edition 0.3.0 native voice checks

The reference application compiled, was written only to its application slot,
and passed digest/healthy-boot checks, retaining pairing and 50% volume. The
Module bridge recovered after guarded updates with exact source backups.

A fixed native clip passed pause/resume, Settings, stop and cached restart, with
advancing reader frames and word offsets through the complete script. Fresh
native replies passed for Aria and Helio. The final Helio test had no bridge error,
word offsets reached the end of its 201-byte script, and reader frames continued.
The UI did not block on download or local forced alignment.

A short isolated VM job measured first audio bytes at 948 ms and total synthesis
at 3,051 ms. That excludes Muse's response generation and device buffering.
The final fresh reference test began speaking at about 18.0 seconds from its
recognized-text request, versus 24.7 seconds before prefetch. Its final text
arrived at about 13.1 seconds. These are individual observations, not a service
latency guarantee. Longer response generation can still increase the initial wait.

Four isolated Linux helper tests passed. Real Module cache tests verified block
ordering rejection, final hashes, MP3 decoding and original-text timing offsets.
The portable suite passed with platform-specific tests skipped on Windows;
the four helper tests were run separately on the Linux Module. The sanitized
public profile retains its separate weather configuration; the hardware build
above refers to the reference installation.

## Edition 0.3.1 playback checks

The reference Core2 application compiled, passed application-slot digest and
healthy-boot checks, and retained its pairing and 50% volume. The factory
115200-baud Module link was restored after higher-rate reconnect checks failed.

The previously shortened native reply was transferred completely: 1,173,696 MP3
bytes, with matching SHA-256 and a decoded duration of 146.712 seconds. Actual
Core2 cached playback then played all 4,694,784 PCM bytes in one native call.
All 463 scheduled words were retained; the reader reached byte 2,232, the end of
the original script. No playback error was reported. The speaking interval was
152.63 seconds including local setup/volume scaling. Two cached restarts entered
Speaking in 3.059 and 2.954 seconds; these are observations, not latency promises.

Additional reference checks exercised Pause/Resume, Settings, Stop and Restart,
including a muted 32-second real-audio replay after a fresh cache-store instance.
Real Module decoding tests checked ordered transfers, duplicate chunk/end
acknowledgements, hashes, aborted-transfer recovery and original word offsets.
Portable tests cover the actual volume scaler with a 147-second reply and verify
that a larger reply chooses an earlier sentence boundary without omitting PCM.

The final Windows source suite passed 24 tests with five platform skips; Linux
CI runs all 29. Personal audio, scripts and device reports are excluded from the
public repository. Full initial buffering can still take minutes for long clips
on the factory serial link; cached replay avoids that transfer. Timing falls
back to complete-audio estimates if local alignment fails.

## Edition 0.3.2 recovery checks

Investigation reproduced a shortened audio block that still formed valid JSON/base64.
The receiver had fewer bytes than the sender counted. The previous final hash check
prevented corrupt playback, but the preparation failure selected Piper. Requests now
have an exact-payload SHA-256 envelope; blocks have their own length/hash, and the
sender requires the exact receiver byte acknowledgement before advancing. Legacy
unprotected partial caches are preserved but are not resumed.

The reference application compiled and passed application-slot digest and healthy-boot
checks, retaining the selected Muse/Helio voice and 50% volume. Both sides start at a
matched fixed 460800 baud. Two Core2 cold starts reached voice-ready in 2.386 and
2.435 seconds with the Module already warm. A coordinated Module/Core2 restart
reached ready within the 50.6-second observation interval, including screenshot
capture. Two actual boot frames showed different animated dot/rail positions.
The public profile keeps its factory 115200-baud default; serial configuration
must be migrated and rolled back on both sides together.

Two new normal recognized-text story requests—not just fixture/cache replays—
transferred and played completely in native Muse voice. With preparation stages
performed serially, the first started at 148.433 seconds. After overlapping compact
encoding, transfer and decoded-window analysis, the second started at 91.175 seconds.
Its first received audio was at 27.571 seconds and complete transfer at 83.034 seconds.
These are separate roughly 340-word stories, not a controlled service benchmark.
They do not promise the same wait for other lengths or server conditions.

The optimized run verified all 414,720 MP3 bytes against SHA-256, decoded 3,317,760
PCM bytes (103.68 seconds), and played every sample in one continuous native call.
The reader reached the final offset of all 341 scheduled words. That run used the
complete-audio timing fallback because forced alignment did not yield anchors for
every word; exact per-word timing is not claimed. Timing failure did not shorten
speech or freeze the reader.

Cached restart entered Speaking in 0.479 seconds from completion and 0.472 seconds
after Stop. Actual Module pause acknowledgement, Resume, Settings and reader resize
callbacks passed during playback. All 279 pre-update archived messages remained
present. The final Core2 had advancing UI frames, no speech error, Helio selected
at 50%, and the Module/tablet remained connected to the existing SuperDisplay server
with its Windows service running. No ADB server restart or NVS erase was performed.

Linux CI passed all 39 tests, including compact output becoming downloadable before
synthesis finishes, stalled-encoder timeout, exact payload/block corruption rejection,
and timing analysis before completion without publishing unverified results.
Reference Module tests also exercised actual MP3 resume/decoding and volume math.

## Edition 0.3.3 recovery checks

A failed reference job had stopped at 229,376 received bytes while its Muse VM
already held the complete, hash-verified 662,400-byte MP3. The Module had since
restarted; the evidence did not establish exactly what caused the original
interruption. The prior firmware could retain the text but did not automatically
reopen and resume a failed transfer after reconnecting.

The recovery candidate compiled and passed application-only write/digest and
healthy-boot checks, retaining 50% volume and the matched serial link. A fresh
normal 102-word request was deliberately interrupted after 16,384 received bytes
by restarting only the idle Module speech service. Core2 showed recovery,
rejoined the service and resumed the same job without another synthesis request.
It verified all 140,256 MP3 bytes and played all 1,122,048 PCM bytes (35.064 seconds)
in one call, with highlighting reaching the final byte of all 102 scheduled words.
One reconnect attempt was needed. The temporary not-ready/busy responses during
the deliberate restart cleared before playback; they were not playback errors.

A permanent metadata-error fixture failed without an automatic retry loop and
without starting Piper. Its local Piper-result fingerprint stayed unchanged.
An actual screen capture showed the persistent **Voice error – Restart** header
after the transient error caption, rather than a misleading Ready label.

The original failed reply then resumed from its protected 229,376-byte prefix.
It verified all 662,400 MP3 bytes and played every one of its 5,299,200 PCM bytes
across two bounded calls (165.6 seconds of audio). All 462 scheduled words reached
the final original-script offset. No new answer or synthesis was requested for
that recovery. On the final firmware, cached Restart entered Speaking in 0.481
seconds from completion and 0.450 seconds after Stop. Pause/Resume, Settings and
reader resizing passed during playback; the final view was restored to Max.
All 293 messages in the pre-repair archive backup remained present, Helio stayed
selected at 50%, UI frames advanced, and the existing Module/tablet connections
and SuperDisplay service remained healthy.

Public regression checks cover failed background analysis, optional timing/report
write failures, shutdown with an incomplete protected prefix, and preservation
of the original initialization error when cleanup also fails. These checks do
not claim to repair absent Module power, a permanent provider outage, or every
possible hardware fault. Exact alignment remains optional; estimates preserve
continuous complete audio when analysis is unavailable.

The final Linux source suite passed all 43 tests. Private job files, screenshots,
device reports and archive backups are not part of the public repository.

## Edition 0.3.4 startup and direct-voice checks

The cold-start failure was traced to the vendor audio router rejecting an
idempotent stop while its handlers were still registering. Startup retries that
specific temporary rejection within a bounded window; Ready still requires the
actual microphone capture and Whisper decoder warm-up. Repeated reference
Module cold boots reached readiness on the first service attempt, with roughly
44–49 seconds from reboot to warmed readiness. Runtime stop retries remain short.

The factory startup script now invokes a once-per-boot wrapper on the reference
installation. Its atomic lock was observed after a real cold boot; a repeated
invocation was suppressed and the factory audio asset was unchanged. A separate
Linux concurrency test also verifies twelve simultaneous calls admit one cue.

The direct Muse option uses the SDK's message-addressed speech endpoint through
the existing paired connection. Real requests returned HTTP 200 and native MP3
without asking an agent to create files or run a speech helper. Local Piper also
completed a normal recognized-text question/reply path. Those development requests
injected recognized text; they do not constitute a new physical microphone
accuracy benchmark.

A roughly 122-second native story verified all 973,056 MP3 bytes and played all
3,892,224 decoded PCM bytes in one continuous playback call. All 301 scheduled
words were retained, with the final highlight reaching the final script offset.
Its timing used complete-audio estimates; this is not a claim of exact alignment.

Protected 8 KiB direct transfers, removal of a Core2 base64 round trip, shorter
missing-acknowledgement retries and a two-second optional-timing budget reduced
clip preparation. Approximately 0.97 MB clips took 71.5 seconds with the earlier
4 KiB path and 44.0 seconds with the optimized 8 KiB path. The latter story began
speaking 89.1 seconds after request submission. These were separate generations
from the same 300-word prompt, not an identical-file controlled benchmark. Full
buffering and answer generation still impose substantial latency on long stories.

A higher 921600-baud trial lost transfer acknowledgements and was rejected. The
reference installation was returned to its proven matched 460800-baud setting;
the public profile retains the factory 115200-baud default. Both ends must match.
No reliability claim is made for the rejected faster configuration.

The actual vendor framing extractor recovered at 222 interrupted JSON/binary
positions using the startup resynchronization procedure. Portable checks cover
both 4 KiB and 8 KiB header/body corruption, optional timing delays and complete
playback retention. The 51-case suite passed locally with ten Windows platform
skips, and the corresponding Linux source workflow passed. The reference
firmware compiled fully and passed application-only write/digest and healthy-UI
boot checks. This remains a reference build, distinct from a full cold build of
the sanitized public installation profile.

After returning to the stable configuration, a fresh two-sentence direct Muse
reply began speaking in 9.165 seconds, verified and played its complete 52,800-byte
MP3, and reached the final reader word. Cached Restart began in 0.248 seconds
after completion and 0.245 seconds after Stop, resetting to the opening word.
Module-acknowledged Pause/Resume, Settings and reader resize passed during audio.
These are individual observations, not worst-case latency guarantees.

The final Core2 retained direct Muse voice at 50%, reported no speech error and
had advancing UI frames. All existing original pre-repair archive messages remained
present. The tablet and Module stayed connected to the pre-existing ADB server,
and the SuperDisplay Windows service remained running. No ADB restart, tablet
routing change or NVS erase was performed. Private clips, device reports,
account state, archive backups and rejected candidate binaries remain unpublished.

A follow-up GitHub run exposed an intermittent failure in the shell-command-based
startup claim. Trace output showed multiple callers proceeding past the claim
in that runner environment. The wrapper now uses Python's direct atomic
`os.mkdir` call instead of depending on the platform `mkdir` utility's exit
behavior. The Linux test repeats twelve concurrent starts over twenty fresh
lock directories (240 calls), with diagnostic traces retained on failure. All
51 checks passed with this implementation. The reference Module received the
boot-only wrapper after a silent isolated first/repeat check; no service restart
or device reboot was requested for this follow-up. Its next cold boot was not
part of that follow-up verification.

## Edition 0.3.5 reply delivery

A harmless delayed-tool test reproduced the missing-result bug: the initial
acknowledgement arrived through live deltas, but the saved final message used a
lower chat-event sequence than the most recent live status. Comparing those
different sequence spaces incorrectly discarded the completed result.

The fix keeps persisted assistant messages out of the live-event replay filter.
Authoritative messages remain deduplicated by message ID and final text, and
changed final text remains eligible for playback. Running work is retained beyond
the old short acknowledgement timeout; task failure and the overall deadline
are reported explicitly.

Fifteen native tests exercise the production event dispatch, task lifecycle,
structured final text, revisions and playback completion. They passed on the
Module and in the 66-test Linux suite. In the physical reference check, a request
containing an intentional 35-second tool delay delivered both the acknowledgement
and final result. Both native clips downloaded successfully; playback reached the
last word of the final result and the turn completed with two messages. The final
result was also verified in the local archive.

Pause/Resume, Stop, Restart, Settings and reader resizing passed against the repaired
reply. Application-only write/digest verification, a healthy UI heartbeat, retained
voice/volume settings and read-only archive integrity checks passed. Original
archive entries were preserved. No ADB restart, SuperDisplay change, pairing reset,
Module service restart or NVS erase was used. Private task confirmations and
diagnostic captures are excluded from the public repository.

## Edition 0.3.6 idle-link recovery

Follow-up checks also encountered a stalled Module UART parser. Re-synchronizing
the Core2 restored communication, but the old runtime only performed that operation
at startup. This release adds bounded recovery following idle status/hello timeouts,
and paces small JSON messages as well as large ones. The exact trigger of every
observed serial stall has not been established; this is recovery protection, not a
claim that all transport failures are prevented.

Eleven additional native tests exercise the production timeout handler and UART
writer, including Recorder protection, paused playback, listening, attempt limits,
cooldown, unchanged bytes and failed writes. They passed on the Module and in the
77-test Linux suite. The reference application compiled, passed application-slot
write/digest verification and retained its settings.

A controlled physical test injected an incomplete frame with no executable action
or work target. The runtime detected the timeout and restored Ready automatically
in 29.8 seconds, including the recovery cooldown. UI frame counts confirmed that
Core2 did not reboot. Recorder was idle throughout; Module services and SuperDisplay
were not restarted. This fault injection was performed through a guarded serial
maintenance fixture, which refuses recording, playback and active native transfers.

An existing public native-voice fixture then played its complete 57,600-byte clip,
reached its final reader word and returned to Ready. Pause/Resume, Stop, Restart,
Settings and reader resizing passed on that saved clip. Cached Restart began in
about 0.24 seconds in two observations. These are fixture observations, not network
latency guarantees. No new Muse question or private conversation was submitted for
this final fixture check.

## Edition 0.3.7 transfer and replay recovery

The reference stack played a previously failing 2,980-byte story through its last
word. Its complete 1,602,624-byte MP3 decoded to roughly 200 seconds of speech;
final hashes and playback completion were checked. The initial transfer still
took minutes, so this was a completeness/recovery check, not a latency success.

The native endpoint returned HTTP 200 with the whole body when asked for a later
byte range. Accordingly, direct recovery re-reads and hashes the retained prefix
locally, then uploads only the missing suffix to the Module. This is not a claim
of HTTP range support. A physical partial-cache check uploaded only the remaining
suffix and reached verified playback. Forced failed-job Restart checks retained
an explicit failure instead of silently changing the selected voice.

## Edition 0.3.8 Aria preparation checks

The reference application compiled and passed application-slot digest and boot
checks, retaining Aria, 60% volume and pairing. The network returned online with
about 19–20 KiB of DMA-capable memory available. An experimental internal-RAM
interrupt/stack configuration failed validation and was discarded; the installed
build preserves the working allocation policy and network reserve.

A fixed, already generated 58-second Aria clip was transferred into a cold Module
cache. First speech improved from 40.2 seconds on the initial batching candidate
to 24.8 seconds with prompt reply handling and the safer receive configuration.
The latter transferred all 232,992 MP3 bytes with no recovery retries. Its
preparation profile recorded 10 file requests, 157 checked packets, 12.8 seconds
in UART writes and 2.9 seconds waiting for acknowledgements. These profile
intervals are diagnostic observations, not throughput guarantees.

Both copies had identical MP3/source hashes. All 1,863,936 decoded PCM bytes played
in one block, with true local alignment retained for 161 words; the final reader
offset was 899, the end of the script. This controlled replay excludes a new
Muse response and new voice generation. It must not be compared directly to a
fresh-question response time.

A separate fresh 201-byte reply began speaking in 17.0 seconds and finished through
its final word. An earlier observation of the same requested passage was 21.9
seconds. Muse's text arrived sooner in the later run, so the difference cannot be
attributed wholly to this firmware. Server generation, reply length and network
conditions still affect first speech; complete buffering remains mandatory.

A fresh longer public story began speaking in 35.8 seconds and finished through
byte 815, its final word, with no voice error or transfer recovery.
That fresh story used complete-audio timing estimates rather than true alignment;
the fixed reference clip above retained true alignment.
Pause/Resume, Stop, Sound access and reader resizing passed during cached playback. Restart
from stopped began at the opening words in 0.67 seconds. Local Piper then spoke
and completed a local setting confirmation; Aria and 60% volume were restored,
and the reference device returned to Ready with advancing UI frames.

The Linux source/runtime suite passed all 99 tests, including capacity-limited
file callbacks, stale generations, acknowledgement fences, subprocess failure and
active/idle reply polling. The Windows run passed 60 tests with 19 platform skips.
The physical firmware build refers to the reference installation; the sanitized
public weather/profile differences described above remain applicable.

## Edition 0.3.9 palette and sustained-use headroom

A later repeated-use check exposed a remaining failure after successful initial
playback: DMA-capable free memory had fallen to about 15 KiB, below the existing
16 KiB send reserve. The next online reply could receive text but stall while
preparing its voice. Initial cold-boot success alone did not cover that sequence.

The update moves 5,485 bytes of task-only transcript and archive/Recorder/usage
view state from internal BSS into external RAM. The linker's allocation map
confirmed the placement. UART buffers, task stacks and the network safety floor
retain their working configuration. This is additional headroom, not removal
of the safety check or a claim of unlimited memory.

The interface's palette saturation is increased by 12.5%, with hue and peak RGB
brightness retained. Grayscale remains unchanged. Palette values are precomputed;
the renderer does no extra per-pixel conversion. Actual Sound and Ready captures
were inspected for legible text, controls and the battery indicator.

The reference application compiled, passed application-slot digest and boot
checks, and retained Aria, 60% volume and pairing. After using Sound and the
voice-selection screen, a fresh reply started in 21.2 seconds, played completely
and reached its final word. Available DMA memory during preparation was about
24–25 KiB. Muse's text generation took longer in this run, illustrating the
server-dependent portion of the initial wait.

Pause/Resume, Stop, Sound access and reader resizing then passed again. Cached
Restart began at the opening words in 0.69 seconds; local Piper completed its
confirmation and Aria/60% were restored. After an idle interval, another fresh
reply started in 23.8 seconds and finished through its final word without a
transfer retry. DMA headroom remained around 20 KiB, and the raw/control links
stayed up through the sequence that had previously stalled.

## Editions 0.4.0–0.4.1 verified sentence narration

The reported repeated sentence was present in generated audio, rather than being
only a display problem. The previous long-clip timing fallback could also drift
independently of speech. The new Helio/Aria route prepares bounded, sentence-aware
sections with two generation workers. Tiny English Whisper checks actual speech
against the script and rejects unexpected repetition. A separate quantized English
Wav2Vec2 acoustic model assigns word boundaries using a bounded CTC path; missing,
zero-length or low-confidence anchors fail explicitly. Accepted sections carry
source, MP3 and decoded-audio checksums. Playback uses complete sentence buffers.

The reference v0.4.1 application compiled, passed application-slot write/digest and
boot checks, and retained Aria, 60% volume and pairing. A complete 144.252-second
public story played all 22 sections and 460 word anchors, reaching its final text
byte. Another 173.808-second story played all 28 sections and reached its final
word; all of those saved sections also passed the final acoustic analyzer.
Independent whole-file recognition checks found no unexpected repeated phrases
in either generated story. These are controlled observations, not an accuracy
guarantee for all future generated speech.

With the screen awake, Pause/Resume, live volume adjustment, Sound access, reader
resizing, Stop and Restart passed. Cached Restart began at the opening words in
0.60 seconds. A separate partial-transfer Restart check took 1.04 seconds and
continued the producer rather than treating a partial cache as complete. Pausing
and live volume changes now bookmark the actual audio clock, and delayed display
events skip obsolete words rather than rapidly emitting a catch-up sequence.
Local Piper also spoke and completed; Aria and 60% volume were restored.

Startup remains a material limit. Replaying an already generated long story into
a cold device cache began in 6.27 seconds of buffering, which excludes Muse text
and speech generation. A genuinely fresh public reply took 50.02 seconds to first
speech: its text completed around 36 seconds. It then played all eight sections,
176 word anchors and 55.548 seconds of audio through its final word, completing
about 55.83 seconds after first speech. The faster documented native file-write
route returned HTTP 403 on this installation. That experiment was removed; the
installed path keeps the supported Muse-generated-file workflow. Neither a fresh
six-second start nor elimination of the server delay has been demonstrated.

Final read-only checks matched the installed Module sources, confirmed Recorder
and playback idle, preserved all existing original archive messages and passed SQLite
integrity. The existing ADB server, tablet and SuperDisplay remained connected;
no ADB restart, tablet routing change, pairing reset or NVS erase was used.

The Linux source/runtime suite passed all 129 tests, including real bounded CTC
paths, repeated-letter handling, unexpected audio repetition, audio-clock replay,
section ordering, exact decoded length, hash validation, buffering and cancellation.
The Windows run with the isolated analysis dependencies passed 88 tests with 19
platform skips. The initial branch workflow failed because a new test called
`.case` instead of `.run_case`; correcting that test restored successful checks.
Private recordings, transcripts, logs, account state and device backups remain local.

## Editions 0.5.0–0.5.1 loading feedback

The reference 0.5.0 application compiled, passed application-only flash/digest and
boot checks, and retained Aria, 60% volume and pairing. Its real loading screen was
captured and visually inspected. The reader's new bar started at 100% work remaining,
decreased without refilling, reached zero when speech started, then disappeared.
The complete public test reply finished. Pause/Resume, Sound access, reader resizing,
Stop and cached Restart passed; Restart began in 0.73 seconds.

That fresh reply began in 30.45 seconds, including a diagnostic screen capture
during preparation. Server response time, test length and capture overhead differ
from earlier runs, so this is not a controlled measurement of the speedup. The
model-loading overlap is separately covered by a test that blocks model loading
until synthesis starts and checks that no playable section bypasses verification.
Actual future startup times remain variable.

The countdown model is tested against word-count scaling, invalid saved values,
bounded learning, revised estimates, overdue responses and new sessions. Zero is
reserved for readiness, rather than the estimate's expiry. The Linux suite passed
all 137 tests; Windows passed 90 with 20 platform skips. The build also caught a
formatting warning in the first candidate, corrected before installation.

A subsequent first-page check found that the reader could retain its hint until
a Settings visit because the tile view's initial active page was not explicit.
Edition 0.5.1 selects that page during construction, before navigation callbacks.
The corrected application passed flash readback and boot checks. Its first cached
reply rendered 910 characters and advanced its word highlight before any navigation;
Pause/Resume and Stop passed again. Aria, 60% volume and the native network connection
were retained. Final read-only checks matched every deployed Module runtime source,
preserved all existing original archived messages and passed database integrity. Recorder
and playback were idle, both USB devices were connected and SuperDisplay was running.

## Editions 0.5.2–0.5.3 Resume repair

A deterministic playback test reproduced a missing unpaused acknowledgment when
Pause landed at the exact end of a PCM block. That path now acknowledges Resume
before returning to the sentence player. The Core2 acknowledgment handler also
retains Buffering when the next sentence is not yet available.

The first physical long-pause test exposed an additional failure: while audio was
paused, checked upload replies stopped arriving and Resume remained requested but
unacknowledged. The existing ASCII framing repair was prohibited during playback,
including acknowledged pauses. Edition 0.5.3 permits that bounded delimiter repair
while paused and adds at most two repair attempts for a stuck Resume transition.
It preserves the session, audio position and checked cache. Recorder activity,
listening/cancellation states and queued user commands remain protected.

Both application-only writes passed readback and boot checks. In the final cold-cache
test, speech began while later sections were still transferring. Audio was paused
for 65.57 seconds; the native speaker reported stopped and the highlight stayed at
the same word. All 22 sections and 577,008 MP3 bytes finished transferring during
that pause. Resume cleared the pending state in 1.56 seconds, the native speaker
reported running and highlighting advanced from the paused position. Another
Pause/Resume, Sound access, temporary volume adjustment, Stop and Restart passed.
The device returned to Ready with Aria and 60% volume.

The passing run retried rejected damaged blocks but did not need a delimiter
repair. Attempt limits, cooldown, acknowledged-pause admission and Recorder/queued
command protection are covered by the production-code host tests; this is not a
claim that every source of physical serial corruption has been eliminated.
The Linux suite passed all 150 tests. The Windows run passed 91 with 21 platform
skips. The playback boundary regression also passed on the actual Module.
Final source checks matched the deployed Module files. All existing messages present
before this repair, including the earlier 382-message baseline, were preserved;
database integrity passed. The devices returned to idle and SuperDisplay remained
running on its existing USB server. No pairing/Wi-Fi erase or tablet routing change
was performed. Private test reports and cache backups remain outside the repository.
