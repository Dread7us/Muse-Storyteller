# Offline Transcribe

Dictate locally, review the English text, and listen back with word highlighting.
This workspace uses the Core2 and powered Module LLM. It does not send speech or
transcripts to Muse or an internet speech service.

## Record without guessing

1. Open **Settings → Offline transcribe**.
2. Tap **New** for a clean view. Previous sessions stay saved.
3. In **Tools → Language**, choose **English only** for English speech or **Auto + translate** for multilingual input. This selection is saved.
4. Tap **Record**, then wait for the green **SPEAK NOW** microphone card.
5. Speak naturally. You can keep talking while earlier phrases are processed.
6. Tap **Save** when finished. Wait while the final phrase is processed and saved.

| Cue | What it means | What to do |
|---|---|---|
| **READY TO RECORD** | Recording has not started | Tap Record and wait for green |
| **WAIT / STARTING MIC** | The local microphone is preparing | Wait before speaking |
| Green **SPEAK NOW** | Recording is active and recent capture frames are confirmed | Speak naturally |
| **WAIT / MIC CHECK** | Capture frames or Module status are no longer fresh | Pause speaking; check Module power if it persists |
| **SAVING LAST WORDS** | The recording is finishing | Pause and let the last phrase save |
| **SAVED / READY** | Text is available for review | Scroll, tap Read, or start a new session |
| **PREPARING READBACK** | Piper is preparing local audio | Wait; transcription is not running |
| **READING ALOUD** | The saved English copy is playing | Follow the words or use playback controls |
| **PLAYBACK PAUSED** | Playback is paused | Tap Resume to continue |
| **POLISHING TEXT** | Optional local AI cleanup is running | Watch the section count or cancel from Tools |

The input bars follow the real microphone level. A pending-phrase count means
recognition is working on earlier audio; **green still means you can keep
speaking**. A level reading alone is not permission to speak. The green cue also
requires an active recording, live capture and a fresh Module response.

## Review and listen

**Read** plays the English copy through local Piper. Highlighting and Follow
scrolling use the existing reader. **Pause/Resume**, **Stop** and **Restart** remain
available, and readback continues through all pages.

In **Tools**, compare **Original words**, **Raw English** and **Formatted / AI copy**,
browse saved sessions, or turn on compressed audio for the next recording.
**Polish saved text / Local AI** creates a separate, conservatively edited copy;
it never overwrites the original. Cleanup can be cancelled and resumed.

In **Auto + translate**, Whisper Base detects the spoken language and produces English after each phrase. **English only** uses the existing English recognition path without a language guess or a second translation pass.
This is phrase-based processing, rather than immediate word-by-word captions.
Language detection, translation and recognition can be wrong. The small local
Qwen editor helps with light cleanup; it cannot reliably reconstruct badly
misheard speech. Keep the original for comparison.

## Return to Muse

Tap **Muse** to save any active recording and return to normal operation.
Wi-Fi resumes, with the saved Muse pairing and voice preferences retained.
Rebooting into Offline Transcribe never starts recording automatically.

See [device captures](../README.md#on-the-device),
[validation scope](VALIDATION.md) and [SD exports](MICROSD.md).

## Tappable microphone card

Tap the large microphone card to start from Ready or Saved, and tap it again while
SPEAK NOW is green to Save. The footer Record and Save buttons remain available.
Starting, saving, microphone checks and readback disable the card action.

The animated waveform shows a short history of the actual microphone input level.
Quiet / Good / Loud describes signal level, not recognition accuracy. It is flat
when capture is not confirmed; processing activity cannot imitate captured speech.
New and Record clear the reading area immediately. Older sessions remain in Tools;
a new session's status cannot carry over the previous session's text.

## Repetition and interrupted playback

Obvious long repetition loops from the decoder are replaced by a visible
**Unclear repeated speech omitted** warning in formatted/readback text. This does
not reconstruct missing speech. **Raw English** and **Original words** keep the
unmodified recognizer output. Ordinary short repetitions and numeric identifiers
are retained. Saving compressed audio provides a source for later reprocessing;
text alone cannot recover words that were never recognized.

The Module retains a small completion receipt for each recent playback generation.
The reader checks it periodically if the original completion message is lost. It
advances pages only on confirmed completion. A Module interruption without that
receipt offers Restart rather than silently skipping the remaining text.
