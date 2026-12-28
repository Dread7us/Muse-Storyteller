<div align="center">

# Muse Storyteller

**Edition v0.17.6 · safer offline dictation and reliable readback completion**

### A small companion. A better voice. Stories worth listening to.

[![Hardware](https://img.shields.io/badge/Core2-v1.1-A78BFA?style=flat-square)](docs/HARDWARE.md)
[![Module](https://img.shields.io/badge/Module_LLM-AX630C-5EEAD4?style=flat-square)](https://docs.m5stack.com/en/module/Module_LLM)
[![Speech](https://img.shields.io/badge/Speech-local_%26_offline-7DD3FC?style=flat-square)](#what-runs-where)
[![Source](https://img.shields.io/badge/Release-source_preview-FBBF24?style=flat-square)](docs/INSTALL.md)
[![License](https://img.shields.io/badge/Code-Apache--2.0-C4B5FD?style=flat-square)](LICENSE)
[![Checks](https://github.com/Dread7us/Muse-Storyteller/actions/workflows/checks.yml/badge.svg)](https://github.com/Dread7us/Muse-Storyteller/actions/workflows/checks.yml)

**Whisper Base listening · Piper or native Muse narration · Word-following**

<img src="docs/assets/storyteller-hero.svg" width="1000" alt="Muse Storyteller interface illustration: a highlighted story, centered playback controls, and separate Core2 display and Module LLM speech hardware">

<sub>Interface illustration—not a photograph, benchmark, or captured device screen.</sub>

[Screenshots](#on-the-device) · [Features](#what-this-edition-adds) · [Hardware](#the-hardware-you-need) · [Get started](#getting-started) · [Voice commands](#voice-commands-that-actually-control-the-device) · [Validation](docs/VALIDATION.md)

**Built on [Meta’s Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk),
[M5Stack StackFlow](https://github.com/m5stack/StackFlow), [Whisper](https://github.com/openai/whisper),
and [Piper](https://github.com/rhasspy/piper).**
This community edition adds the speech, reader, recorder, and control experience described below.

</div>

---

## New in v0.17

- **Know when to speak.** Open **Settings → Offline transcribe**, tap the microphone card or **Record**, and wait for green **SPEAK NOW**. An animated input waveform and Quiet/Good/Loud feedback show actual captured sound; saving, reading and paused cues remain distinct. [Offline guide](docs/OFFLINE_TRANSCRIBE.md)
- **Let the artwork breathe.** Tap **×** to collapse the main conversation panel to an outlined, background-free caption above the playback buttons. A small **Text** button restores the reader, its Follow preference and the current highlighted word—even while paused. [Story controls](docs/ILLUSTRATED_STORIES.md#read-or-watch)

## On the device

Real device captures from **v0.17.4**, using a public test story and an empty transcription session. Story images are cropped to omit the account/status header; interface pixels are unchanged. Click any image for the full published capture. [Screenshot notes](docs/SCREENSHOTS.md)

<table>
  <tr>
    <td align="center" width="50%">
      <a href="docs/assets/screenshots/offline-ready.png"><img src="docs/assets/screenshots/offline-ready.png" width="320" alt="Offline Transcribe ready screen with a tappable microphone card and a blank new-session reader"></a><br>
      <strong>Start with a clean slate</strong><br>
      <sub>Tap the microphone card or Record; wait for green.</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/assets/screenshots/offline-listening.png"><img src="docs/assets/screenshots/offline-listening.png" width="320" alt="Green SPEAK NOW microphone card with live input bars and transcription activity"></a><br>
      <strong>Green means you can speak</strong><br>
      <sub>The real input waveform animates as sound is captured.</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/assets/screenshots/story-artwork.png"><img src="docs/assets/screenshots/story-artwork.png" width="320" alt="Story illustration with the reader dismissed, a Text control and available playback controls"></a><br>
      <strong>Give the artwork the screen</strong><br>
      <sub>Tap × for artwork plus a caption; Text restores the card.</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/assets/screenshots/story-reader.png"><img src="docs/assets/screenshots/story-reader.png" width="320" alt="Restored translucent reader with a highlighted word and Resume playback control"></a><br>
      <strong>Return to the right word</strong><br>
      <sub>Restore the reader—even while narration is paused.</sub>
    </td>
  </tr>
</table>

The centered **Stop · Pause/Resume · Restart** row remains available when the story reader is hidden. Unavailable actions dim automatically.

If Muse is temporarily unreachable, the Core2 keeps the current unsent question in RAM and retries the connection with increasing, randomized waits (up to 60 seconds). The screen shows the attempt and real next-try countdown, with **Retry now** and **Cancel**. A new question replaces the queued one; rebooting clears it. Once a task has been sent, recovery checks for its matching reply without automatically posting that task again. Authentication and non-transient rejections require attention before automatic retries resume.

Reconnect lookup reuses the existing background worker, avoiding a new internal-memory task allocation after the display and audio are running. Gateway errors (502/503/504) refresh the paired VM route once before backoff. Neither repair depends on this PC. A Muse server outage or refusal can still prevent an answer; automatic retries cannot grant server permissions.

### An offline transcription workspace

The microphone card clearly separates **READY TO RECORD**, **SPEAK NOW**, **SAVING LAST WORDS**, **READING ALOUD**, and **PLAYBACK PAUSED**. Speak only after the card turns green and says **SPEAK NOW**. This requires a confirmed active recording and fresh capture frames. The input waveform follows the real microphone level; ongoing decoding is shown separately, so you can keep talking while phrases are processed. Missing frames or stale Module status change the cue to **WAIT / MIC CHECK**.

On the normal conversation panel, tap **×** to uncover the story artwork. A small **Text** button restores the panel with your Follow preference retained and the current spoken word refreshed. The single-line caption follows actual playback word positions, with a thin dark text outline for contrast over artwork. Narration, scene changes and playback controls continue while the card is hidden. Offline transcription, Live conversation and the Library keep their essential text panels visible. This view preference resets at reboot. If the network artwork worker cannot start within its DMA-memory reserve, local illustrations can still be prepared in PSRAM at scene changes. That fallback makes no network request and leaves the network reserve unchanged.

Open **Settings → Offline transcribe** (the first Settings row) for a full-screen local reader. **New** clears the view for a fresh session while keeping earlier recordings saved. Tap **Record**, wait for the green **SPEAK NOW** cue, and speak naturally. **Tools → Language** selects **English only** for English dictation, or **Auto + translate** for language detection and English translation. English only avoids a mistaken language guess and a second translation pass. **Save** drains the final phrase and keeps both the original transcription and English text on the Module. Audio saving is optional and off by default. No Muse request or internet speech service is used.

**Read** plays the saved English copy through Piper with the existing word highlighting, follow scrolling, Pause/Resume, Stop and Restart controls. It continues through all pages. **Tools** switches English/Original, browses pages and saved recordings, or enables compressed audio for the next recording. **Muse** saves any active recording before restoring normal online operation; your online voice and volume preferences remain saved. Rebooting into this workspace never starts recording automatically.

This is phrase-based transcription, not an instantaneous word stream. Non-English input requires recognition and translation passes; language detection and translation can be wrong, especially on very short or noisy speech. Both source and translated text are retained for review. Obvious decoder repetition loops are flagged and replaced by an explicit warning in the formatted/readback copy; Raw English and Original remain untouched. The tested AXERA adapter requires the matching offline model/runtime installation described in [validation](docs/VALIDATION.md).

Saved English text now joins capture fragments into sentences and readable paragraphs. **Tools → Polish saved text / Local AI** optionally creates a separate edited copy using the installed Qwen 2.5 0.5B model. It visits every section in order, with neighbouring context, shows completed section counts, and supports cancellation and continuing from saved progress. **Formatted / AI copy**, **Raw English** and **Original words** let you compare the results; your source files are never overwritten. SD transcript exports include the English and AI copies plus language metadata.

The small onboard model is suited to light cleanup, not dependable reconstruction of badly misheard speech. Checks reject lost numbers, negations, large omissions and unrelated rewrites; rejected sections keep their input. Review the result before relying on it. Editing uses approximately 50-word sections with eight words of context on either side, with a 256 KiB input limit. It is an optional saved-text task, not an extra delay during every live phrase. **Read** uses a fixed copy for the whole playback, retaining the existing word-following and controls. Capture now prefers short quiet gaps after four seconds, with a twelve-second maximum, and holds a previously confident language when a new fragment's language guess is weak.

### A native live conversation

The home screen's compact **Live chat** button starts an explicit hands-free call. Speak,
then pause; Muse replies through its native audio stream and listens again.
While listening, **Send turn** or the middle front button finishes your question.
During a reply, **Interrupt** or the middle button lets you cut in; **End call**
closes the microphone. The avatar and scrollable reader stay visible; full recognized
sentences and Muse's replies replace the old short captions. Partial input text appears
when the native service supplies it; the final sentence appears after its transcription
arrives. Follow can be turned off to browse older text. It never starts at
boot or silently reopens after an error. This uses your account’s live voice;
your Aria/Piper story settings stay intact. See [live conversation](docs/LIVE_CONVERSATION.md)
for hardware limits and validation scope.

### Updates that find you

The compact **Updates** button opens a private inbox. **Settings → Muse updates**
controls receiving and spoken alerts; tap its cog for alert options. Keep Wi-Fi connected and both boards powered:
new main-chat messages can arrive while the display sleeps, with reconnect/backoff
rather than the former ten-minute idle disconnect.

Reminders can use the registered **notification.show** device command. Updates wait
for narration, recording and calls, then use matched-volume local Piper; mute is
respected. Ordinary stories keep your selected Aria/Piper voice. Read, listen, mark
read or delete individual updates. Eight recent previews survive a restart on Core2;
full messages are archived separately on Module LLM and included in its database backup.

This is the SDK's main chat/device-command delivery path, not a mirror of every
phone push category. Power-off catch-up is not guaranteed by the public SDK.
Automatic backend wake still needs a valid on-device sign-in. See
[updates and reminders](docs/NOTIFICATIONS.md) for setup, limits and a test prompt.

### A cover and scenes for your stories

**Settings → Storybook** adds a book cover and relevant illustrations to narrated
stories. Local graphics appear first; native Muse artwork replaces them when ready,
without holding up speech. The reader opens in its two-line size to show the cover;
tap its title for Card or Max. Playback controls and word-following remain available.

Choose **Muse art + local graphics**, **Local graphics only**, or **Pictures off**.
Offline AI stories also get covers and scene graphics, drawn entirely on the device
with Wi-Fi disabled. These local illustrations are not a diffusion image model.
Native Muse generation uses the existing account and may count toward its allowance;
this adds no new provider, subscription or API key. Four pictures never limit a
story to four paragraphs. See [illustrated stories](docs/ILLUSTRATED_STORIES.md).

### An offline workspace, without Muse

Open **Settings → Offline tools** for local dictation, note review, local AI chat
and Piper readback. Wi-Fi stays paused in this workspace, including after a reboot.
**Return to Muse** restores your saved network and online voice preferences;
account pairing stays saved. The Module needs its own power.

- Tap **Record** for continuous notes, or hold the middle button for one phrase.
- **Stop & Save** drains final words before saving. Phrase updates use local English Whisper Base; they are not instant word-by-word captions.
- **Tools** offers original/AI-cleaned text, note browsing, local readback, audio controls and Export to SD. Cleanup uses the installed local LLM and keeps the original.
- Audio capture is optional and off by default in this workspace. SD exports keep device originals.
- Choose **Tools → Local AI chat** to talk to the installed Qwen 0.5B model. Hold the middle button, wait for **LISTENING**, then release after your question. **Type** is an alternative.
- Local answers can be read with Piper. **Tools** contains Pause/Resume, Stop, Read answer and older/newer local chats. **New** starts another saved chat; during work it becomes **Stop**.
- Chat drafts and replies save automatically in a separate local database. Earlier/Later pages retain the full text; only bounded recent context is supplied to the small model. This activity does not enter Muse's allowance estimator.

The local model has limited knowledge and can make mistakes. It cannot access Muse,
email, reminders or the internet. Long dictation belongs in **Notes**; chat questions
are bounded, with the original recorded transcript retained if a question is too long.
Whisper updates arrive by phrase, rather than as instant per-word captions.

### Troubleshooting that survives recovery

The Core2 keeps a bounded history of connection results, voice-download timeouts,
Module acknowledgements, Piper section fallback and recovery timing. It saves that
history to a separate NVS namespace while audio is idle. The Module writes bounded,
rotating local logs on a low-priority background worker. Neither logger records
conversations, recordings, URLs, account information or credentials, or uploads logs.

This separates a Muse/server error from a delayed file, UART acknowledgement,
decoder/timing problem or local resource pressure. Successful recovery retains the
preceding evidence. See [diagnostic collection and event codes](docs/DIAGNOSTICS.md).

### Direct voice, recovery and word-following

**Muse app voice — direct** downloads and checks the whole message clip before
playback. It can therefore start later on long responses. **Aria** and **Helio**
buffer by section, which is the better fit when start latency matters.

Direct transfers rejoin the checked local cache after a lost acknowledgement and
replay only the exact missing packet. A changed stream prefix is rejected, with
one bounded clean retry; incomplete or corrupt audio is never admitted. Preparation
has a three-minute overall limit, with shorter no-progress timeouts. If Direct
cannot prepare a message, Piper reads that same message at the matched volume.
The next message can use Direct again, and a completed Muse task is not reposted.

Word-following now keeps usable acoustic anchors around numbers and estimates
only the gaps, instead of discarding the whole reply's timing when one word fails
alignment. Unaligned positions remain estimates; this does not promise perfect
word timing for every native voice or identifier.

### Optional automatic Muse wake

Open **Settings → Muse → Automatic wake** for the dedicated sign-in page.
Enter the sign-in address for your existing Muse account, tap **Send email code**, then use **Enter email code** to submit the emailed code directly
on the device, then tap **Verify** (the keyboard checkmark also submits). Choose your existing account if the picker appears. The page shows
each step and reports if a submission was rejected locally; verification codes
do not belong in the advanced SDK-token field.
**Email code and authenticator code are different stages.** Step 2 is labeled
**Email code** and uses the code sent by Muse email. If Meta requires two-factor
verification, step 3 shows **Two-factor**. Select **Authenticator app**, tap
**Use authenticator app**, then **Enter authenticator code**. The field is labeled
**App code** and says **From authenticator app**; enter the current code from your
Meta entry in that app. Do not put an authenticator code into the email-code field.
For a supported SMS method, the screen instead offers **Send SMS security code**
and **Enter SMS code**. The device supports these standard code methods; hardware
security keys and other security checkpoints require the official Meta/Muse flow.

The Core2 saves access only after the signed-in Muse VM matches its existing
pairing. **Automatic wake** can be switched off, and **Remove wake access** removes
this session without clearing Wi-Fi, pairing, narration settings, or saved chats.

The candidate connects directly over the Core2's Wi-Fi. It checks the session,
requests wake for the paired VM when needed, waits for the server to report
RUNNING, then still requires the normal encrypted Muse connection to succeed.
Session renewal runs in the background; no PC helper or open phone app is part
of this runtime path. The Module LLM still needs its own power.

This uses Muse's **unofficial web sign-in protocol**, including its official Meta
session-bootstrap step when returned by native sign-in, not a documented wake-only
API key. The credential goes only to Meta's fixed sign-in endpoint; redirected
requests carry separate per-origin cookies and are limited to Muse/Meta auth paths.
Meta can expire access or require another sign-in. Treat device flash
backups as private account data. Owner email/authenticator sign-in and saved-session reboot persistence have passed
on the reference device. A PC-off/phone-closed cold-wake test is still pending;
see [validation](docs/VALIDATION.md).

The sign-in screen stays awake for up to ten minutes while you enter the code. A nonsecret submission counter and stage distinguish a received code from an interrupted request.

Short-screen text entry now keeps the input field above the keyboard for account,
code, Wi-Fi, and other settings forms. Codes and passwords stay masked by default.
Automatic wake is separate from incoming reminders: this preview does not mirror
all Muse app notifications, and battery sleep can turn Wi-Fi off.
The wake settings distinguish device pairing from saved wake access. A private
last-wake record retains whether a wake was requested, the server state before it,
and whether RUNNING was confirmed, so an already-awake server is not counted as a
verified cold wake.

Native Muse narration is an optional online path using the existing Muse account allowance,
with Piper kept for offline narration. See [native voice setup and limits](docs/NATIVE-VOICE-DEVELOPMENT.md).

Prepared Helio/Aria narration now uses independently checked, sentence-aware sections.
The opening can play while later sections arrive; real word timings travel with each
section, and incorrect or repeating generated speech is retried before admission.
Pause, live volume, Stop and cached Restart stay available during narration and buffering.
The shared volume control attenuates Piper during local narration and when it fills a missing online section.
This path requires the matching Muse-side helpers described in the setup notes.
Fresh online replies still depend on Muse's response and audio-generation time;
a prior successful fresh-response check took about 50 seconds to first speech.
See the [measured checks and remaining limit](docs/VALIDATION.md#editions-040041-verified-sentence-narration).
The startup splash and reply reader show the current step, an estimated time,
and a progress bar. The device marks time estimates with `*` and learns from
successful preparation. Once a narration plan arrives, the bar shows the number
of verified sections and labels rechecks, reconnects, and Piper fallback.

Sound now also offers **Muse app voice – direct**: it retrieves the response's
native audio without asking Muse to create and deliver a separate file. It uses
the Muse app's selected voice and pace; Helio/Aria retain the device's speed presets.

## What this edition adds

| | Addition | The difference you notice |
|---|---|---|
| 🎙️ | **English Whisper Base** | Local recognition for hold-to-talk and Recorder. The model stays loaded between recordings. |
| 🔊 | **Piper narration** | The tested U.S. English Lessac-low voice, with Slow / Normal / Fast pacing and sentence-aware buffering. |
| 🎧 | **Offline Transcribe** | A full-screen local dictation workspace, automatic language detection, English translation, optional guarded AI cleanup, and highlighted Piper readback. Clear cues show when to speak. |
| 📖 | **A reader that follows** | Word highlighting and automatic scrolling follow playback. Switch between Card, Max, and two-line views; turn Follow off to read freely. Use × / Text to reveal the artwork and return to your place. |
| ⏯️ | **Centered playback controls** | Stop, Pause/Resume, and Restart remain available in the conversation and Settings. Restart reuses received text rather than requesting a new answer. |
| ✨ | **Readable formatting** | Prose wraps to the card width, with clean paragraph spacing and bold speaker labels and headings. Emphasis, lists, quotes, code, and links stay readable while word highlighting follows playback. |
| 🎚️ | **Settings that actually change** | Explicit spoken commands apply volume, mute, brightness, and speech speed, then confirm the stored value. Muting is visible in the header. |
| 🗂️ | **Local conversation library** | Automatic drafts, bookmarks, paging, resume, deletion, and regenerated titles. Bounded recent context and local recall support longer conversations. |
| 📝 | **Local Recorder** | Screen-off recording, text transcripts, optional compressed WAV chunks, and a separate conservative AI-reviewed copy. Original text is retained. |
| 💾 | **Removable exports** | Browse a Module LLM microSD card and copy recordings, transcripts, or conversation backups from **Settings → microSD**. [Card guide](docs/MICROSD.md) |
| 🌤️ | **Useful status at a glance** | Battery, Wi-Fi strength, selected volume/mute, optional five-day weather, and a Muse allowance estimate with accuracy tracking. |

The additions were developed and exercised on a real Core2 v1.1 + Module LLM stack.
This repository is a **source preview**, not a universal factory-to-finished installer.
See the [installation boundary](docs/INSTALL.md) before changing a working device.

## The hardware you need

| Required | Purpose |
|---|---|
| **M5Stack Core2 v1.1** | Display, touch controls, settings, Wi-Fi, and the paired Muse connection. |
| **M5Stack Module LLM — AX630C / M140** | Its own microphone, speaker, storage, and local speech processing. |
| **Stable power for the stack and Module** | The reference setup uses external power for Module LLM. Do not assume the Core2 battery powers it. |
| **USB data access during setup** | Core2 for firmware; Module LLM’s own USB-C port for ADB maintenance. |
| **Wi-Fi + a paired Muse account** | Needed for Muse-generated replies, not for the local speech engines. |

**LLM Mate is not required. A microSD card is not required for the tested configuration.**
Core2 v1.0 has a different power-management profile and is **not validated by this release**.
[Hardware and power notes →](docs/HARDWARE.md)

## What runs where

```text
                    Wi-Fi / your paired Muse account
                                  │
Your voice → Module LLM → recognized text → Muse’s reply
             Whisper Base                         │
                                                  ▼
             Core2 reader  ← word timing ← Module LLM
             touch + controls                  Piper voice
```

**Local and offline:** speech recognition, speech synthesis, explicit settings commands,
recording, saved transcripts, and the local conversation archive. AI transcript review
also uses the Module’s local model when available.

**Online:** Muse’s answers, weather, and fresh account-usage checks. Muse’s account
allowance and service terms still apply. This project does not make Muse itself offline,
increase its allowance, or add a paid speech API.

With the Module powered and the Core2 on Wi-Fi, ordinary Muse replies work away from
the PC. The device distinguishes a request Muse accepted from a lost connection and
checks for the same reply after reconnecting. If delivery is uncertain, check the Muse
app before repeating a request that can act on your behalf.

**Usage is an estimate between checks.** Tap **Check now** to ask the paired Muse for
its latest allowance over Wi-Fi. The device keeps the last confirmed reading if a check
fails. The popup shows a live countdown when Muse supplies the exact reset time.
It compares the estimate shown before a successful check with Muse’s
verified reading and shows the latest miss and recent average. The local accuracy report
compares consecutive groups of five checks as evidence builds. [Usage and accuracy guide →](docs/USAGE.md)

## Voice commands that actually control the device

**Device settings use a local command handler that bypasses Muse’s chat service.**
Muse’s online assistant does not directly control this hardware. After local Whisper
recognizes your speech, the Core2 checks for a supported command **before** sending
an ordinary question to Muse. A matching command changes the real setting and creates
its confirmation locally; it does not send a Muse answer-generation request.

```text
Hold to talk → local speech recognition → supported device command?
                                           ├─ Yes → apply setting + local confirmation
                                           └─ No  → normal Muse conversation
```

The same examples are available on the device in **Settings → Voice Commands**.
The guide scrolls through volume, mute, brightness, speech speed and supported alternatives.

### How to say a command

1. Keep the Core2 and Module LLM powered and ready.
2. Hold the middle talk control and wait for **LISTENING**.
3. Say **one command by itself**, using an example below. Finish speaking, then release.
4. Check the confirmation and the actual indicator or Settings value. When muted,
   use the on-screen confirmation because the speaker is off.

For the most reliable recognition, say **“Mute”** or **“Unmute”** as one word.
If recognition splits “unmute” into **“on mute”**, that exact command is also accepted as Unmute.
Use these commands on the physical device; typing them into the Muse website/app
does not invoke this local handler.

| Say | Actual device action |
|---|---|
| “Set your volume to thirty-five percent.” | Saves 35% speaker volume and updates the readout and Sound slider. |
| “Volume up” / “Volume down” | Changes volume by 10 percentage points within 0–100. |
| “Mute” / “Unmute” | Toggles the speaker while retaining the selected volume; the header shows **MUTED** when off. |
| “Set brightness to sixty percent.” | Saves brightness within 10–100%. |
| “Set speech speed to slow.” | Selects Slow. |
| “Set speech speed to normal.” | Selects Normal. |
| “Set speech speed to fast.” | Selects Fast. |
| “Speak slower” / “Speak faster” | Selects Slow / Fast directly. |

Volume accepts **0–100%** and brightness accepts **10–100%**, including spoken numbers
such as “thirty-five.” Setting or stepping volume also enables the speaker; **Unmute**
restores the retained volume. At 0%, the speaker remains silent until you raise it.

Supported alternatives include **“Set volume to 35 percent,” “Set my speaker volume
to forty-five percent,” “Turn the volume up,” “Turn volume down,” “Raise the volume,”
“Lower the volume,” “Mute the speaker,” “Unmute the speaker,”** and
**“Set screen brightness to sixty percent.”** You can prefix a command with
**“Muse, please”**, for example: “Muse, please set your volume to thirty-five percent.”

The handler recognizes a deliberately limited set of **explicit user commands**.
Keep a command separate from a question or story request. Other wording can fall through
to Muse, whose conversational response is not proof that a device setting changed.
Muse’s replies, quoted commands, and story text do not execute settings changes.
Recognized commands with invalid values leave the setting unchanged and show guidance.
Arbitrary settings/tool access from the Muse web app is not implemented.

Tap the top **MUTED** speaker readout to **unmute immediately**, retaining the selected
volume and staying on the current screen. When the speaker is enabled, the same
icon/readout opens **Settings → Sound**. The left/right front controls navigate
back/forward; the middle control remains hold-to-talk.

## Startup screen and version

**Settings → Startup** lets you disable **Show splash**, preview the welcome screen,
and see the edition version. Initialization runs alongside the splash. It stays visible
for at least two seconds and can show voice-loading progress for up to 30 seconds;
tap to skip at any time. Skipping does not bypass readiness checks. Whisper Base decodes
a fixed synthetic phrase and verifies live microphone frames before announcing Ready.
If loading takes longer, the normal screen continues to show Loading Voice. The same edition
version appears at the bottom of Settings. It is independent of the SDK’s OTA build tag.
[Release history](CHANGELOG.md) · [Versioning rules](docs/MAINTAINING.md#edition-versions)

## Getting started

1. Read the [hardware requirements](docs/HARDWARE.md) and [installation guide](docs/INSTALL.md).
2. Prepare the pinned firmware source in an isolated, ignored checkout:

   ```sh
   git clone https://github.com/Dread7us/Muse-Storyteller.git
   cd Muse-Storyteller
   python tools/prepare_firmware.py
   ```

3. Activate **ESP-IDF v6.0.1**, then build:

   ```sh
   python tools/build_firmware.py
   ```

   This resolves components, applies the checked renderer fix, and builds locally.
   **It does not flash hardware.** Pairing credentials are not included.

4. Follow [Module preparation](docs/MODULE.md) for the external runtime, model assets,
   service ownership, and backups. Models and binaries are downloaded separately under
   their own licenses; a fresh Module installation still requires manual review.
5. After reviewing your backups and target, use the upstream flashing instructions
   with this board’s layout. Do not erase NVS or substitute an old partition map.

Weather is disabled until you supply your own location in ignored local configuration.
No maintainer location, account state, recordings, or pairing data is shipped.

## Validation, honestly stated

| Check | Status |
|---|---|
| Reference firmware build and application readback | Passed on the maintainer’s Core2 v1.1 |
| Hold-to-talk + Recorder using Whisper Base | Exercised on the physical Module |
| Pause, Stop while paused, Restart, and word-position reset | Passed live control checks |
| Real settings changes and restoration | Volume, brightness, speed, mute/unmute verified |
| Reader formatting, library, weather, Recorder workflow | Owner-tested during development |
| Public source checks | See [CI](https://github.com/Dread7us/Muse-Storyteller/actions) |
| Fresh factory Module → complete installation | **Not automated or independently validated** |
| Every board, voice, room, accent, and long recording | **Not certified** |

The reference comparison favored Whisper Base over the original recognizer on the
same short recording; it is not a general accuracy guarantee.
[Full scope and limitations →](docs/VALIDATION.md)

## Project layout

```text
firmware/    Pinned upstream revision, reviewed source overlay, LVGL patch
module/      Local speech, Recorder, memory and usage runtime; asset manifest
tools/       Source preparation, build, asset preview and publication checks
tests/       Portable regression tests and explicit-command boundary checks
docs/        Setup, power, privacy, licensing and maintenance notes
private/     Your configuration — ignored, never included in this repository
.local/      Generated SDK checkout and build output — ignored
```

This is a focused **edition layer**, not a replacement copy of the entire SDK. Upstream
files are checked against pinned hashes before our overlay is applied. Updating upstream
requires review; the preparation tool refuses mismatched files instead of discarding changes.
[Contributing and PR workflow →](CONTRIBUTING.md) · [Maintainer workflow →](docs/MAINTAINING.md)

## Credits and licenses

- **Meta / Muse Gadget SDK contributors** — paired-device firmware, transport and UI foundation.
- **M5Stack / StackFlow contributors** — Core2 and Module hardware, vendor runtime and NPU integration.
- **OpenAI / Whisper contributors** — speech-recognition model architecture and original implementation.
- **Michael Hansen / Piper and voice contributors** — offline speech synthesis and the voice ecosystem.
- **LVGL and font contributors** — UI rendering and bundled font foundations.
- **Open-Meteo** — optional forecast data, under its own service/data terms.
- **Dread7us** — this edition’s integration, reader, controls, Recorder, and maintenance.

Project code is [Apache-2.0](LICENSE), except files with their own retained notices.
**Voice/model weights, vendor packages, and upstream artwork are separate assets with
separate terms.** In particular, the tested Lessac voice’s model card links to a
research-restricted dataset license; this repository does not grant model redistribution
or unrestricted commercial-use rights. [Licensing details →](docs/LICENSING.md)

Independent community work. No endorsement by Meta, M5Stack, OpenAI, Piper, or their contributors is implied.
