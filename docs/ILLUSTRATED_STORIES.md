# Illustrated stories

Ask for a story normally. Storybook adds a cover and scene illustrations alongside
the existing narrator and translucent reader. It does not shorten a story to fit
the number of pictures.

In **Settings → Storybook**, choose:

| Choice | What appears | Connection |
|---|---|---|
| Muse art + local graphics | Local cover first; generated Muse illustrations replace it when ready | Native Muse account over Wi-Fi |
| Local graphics only | Covers and scenes drawn from the story's setting | Fully local |
| Pictures off | Existing avatar and conversation reader | No artwork requests |

**View current illustrations** puts the home reader into its two-line size, leaving
more of the cover visible. Tap the Conversation title to return to Card or Max.
Tap an uncovered picture to browse scenes. Narration advances scenes using the
original text's byte positions; it does not insert image captions into the spoken
script or move the word-follow anchors.

## Read or watch

- Tap the small **×** to uncover the artwork, keeping a single-line spoken caption immediately above the playback row. The caption has no panel background; a thin text outline provides contrast on light and dark images.
- Tap the floating **Text** button to bring the panel back. Its size and Follow
  preference are retained; the current word is refreshed, including while paused.
- **Stop**, **Pause/Resume** and **Restart** remain available while the panel is
  hidden. Narration and scene progression continue.
- The artwork fits above the playback row. The extra illustration title is hidden while the single-line spoken caption follows actual playback position, including when paused.

The panel opens normally after reboot. Offline Transcribe, Live conversation and
the Library keep their essential text panels visible.
See the [cropped device captures](SCREENSHOTS.md).

## Narration comes first

Artwork runs independently from speech. The native helper launches one four-panel
image job in the background and makes small baseline JPEGs for Core2. The device
uses its existing paired, encrypted file connection, checks the source and image
hashes, and preserves its audio-memory reserve. Capture and opening voice buffers
take priority. Missing, late or unsupported artwork leaves the local illustrations
in place; it cannot cancel a story or switch its voice.

If the background worker cannot start within its network/DMA memory reserve,
local frames can still be drawn in PSRAM at scene changes. The plan is cached;
unchanged frames do no redraw work. This local path makes no network request and
does not lower the network worker's memory guard. Native artwork admission is retried as resources recover, and its input buffer is allocated before the worker starts.

Native Muse generation uses the tools already included in the signed-in account.
It may count toward that account's allowance. This feature adds no new provider,
API key, subscription or PC dependency. Image generation is not instantaneous;
local graphics remain available while it runs.

## Fully offline

Local AI chat keeps its Qwen model, Piper narration, saved chats and local storage.
Story requests also get local covers and scene graphics with Wi-Fi disabled. The
renderer recognizes forest, river, mountain, sea, space, castle, city, laboratory,
room and desert settings, plus night scenes and lanterns. Saved text can recreate
these graphics without downloading models.
The local reader's **Scene** button browses pictures and brings the selected
illustration into view. Its title and illustration number stay on the picture.

These are deterministic illustrations, **not an offline diffusion model**. A full
image generator compatible with this particular Module LLM/NPU has not been
validated. The existing local model's context and response limits still apply;
four pictures introduce no additional paragraph limit. Recorder, dictation,
transcript review, SD exports and local notes remain available offline.

## Maintainers

Install the reviewed `tools/muse_vm_story_art.py` in the paired Muse VM's
`~/muse-storyteller/tools/` directory using the same hash-pinned delivery method as
the narration helper. Its native dependencies are the already installed
`/opt/hatch/bin/media-generation` and `ffmpeg`; it does not install a provider.
The image CLI accepts `--conversation-json '[{"text":"..."}]'` and the native
`--media-subagent-output-type image` selector.

Each fresh 24-hex job owns `~/muse-storyteller/replies/<job>/source.md` and its own
`art/` directory. An exclusive claim prevents duplicate generation. Only fixed
JPEG names with bounded byte sizes are fetched; provider output and account
credentials never enter device captions or public diagnostics. Online artwork is
not currently archived to SD with a saved chat. Offline graphics can be rebuilt
from its text.

Story detection recognizes spoken variants such as “creepy pasta” as well as
“creepypasta,” plus explicit requests for background art or illustrations. Completed
reply text reaches the artwork path before audio verification inserts the reader
message, so local covers need not wait for narration preparation. Oversized input
retains a bounded, UTF-8-safe local illustration prefix; native image verification
still requires the exact supported source and matching hashes.
