# Updates and reminders

Edition 0.14.0 adds an inbox and background reception to Core2 v1.1 + Module LLM.
It uses the authenticated SDK connection already paired to Muse. No PC relay,
browser extension, extra provider or paid API is added.

## On the device

Open **Updates** on home, or **Settings → Muse updates**. Messages appear first; tap the cog for alert options.

| Control | Behavior |
| --- | --- |
| Receive updates | Enabled initially; retains the main-chat subscription while idle and during display sleep. Wi-Fi stays associated, using more battery. |
| Speak new updates | Enabled initially; reads a new update with local Piper at the existing matched level and master volume. |
| Speak synced updates | Off initially; avoids reading a reconnect burst aloud. It does not force the server to replay missed events. |
| Listen / Stop | Reads the selected saved update, or cancels its speech. Normal Pause/Resume remain available. |
| Mark read / Delete | Changes only the selected inbox item. Deletion retains replay suppression. |
| Clear read updates | Removes read items from this inbox and their matching Module records. |

Spoken updates queue behind stories, calls and Recorder. Automatic speech waits
while settings are open. Mute is respected and no alert opens the microphone.
Stories retain their selected narration source, speed and volume; updates use
Piper to avoid starting another cloud generation request for a reminder.

Offline tools pause background reception. Return to Muse restores the connection
policy. Both boards need power; a green Module light alone does not establish
that the Core2 has Wi-Fi or that Muse's cloud session is awake.

## Ask for a reminder

For an explicit test, ask Muse:

> In one minute, remind me that the blue lantern test is complete. When it is due,
> deliver it to my Muse Storyteller using its notification.show command, with a
> unique reminder ID and the complete reminder text. Only create this one test.

Muse must actually support scheduling and invoking this paired device in the
account. The firmware cannot turn an acknowledgement into proof of a scheduled
task. Check that the update arrives at the due time while the device is idle.

The registered SDK command is `notification.show` with string parameters `id`
(1–96 bytes) and `text` (1–8192 UTF-8 bytes). Repeating the same ID and text is
idempotent; changed final text is a revision. Its acknowledgement means received
and queued, not that the owner heard it. A disabled inbox rejects delivery.

## Storage and limits

Core2 keeps eight recent previews, each up to 2048 UTF-8 bytes, in a separate NVS
namespace without erasing pairing, Wi-Fi or settings. It replaces the oldest read
item first. If all eight are unread, the oldest is replaced and the UI reports
the overflow count. A 32-entry identity/content ledger suppresses recent replay.

Full messages (up to 8192 bytes) transfer through the existing voice-prioritized
archive channel into a separate `notifications` table in the Module's conversation
database. They do not enter conversation context or alter usage calculations.
The Module retains its latest 256 records. Database backup includes that table;
plain conversation exports do not include notifications. A shortened preview is
labeled; the UI does not pretend it is the complete text.

Writes occur in the existing internal-stack background worker while audio is
idle. Keep power connected until storage has synced. A power loss before a
message's first save can lose that new message or its unsynced full body; a
flash or storage failure is reported rather than formatting or clearing data.

## What is supported

The implementation consumes final unsolicited assistant messages and assembled
text deltas on [`/chat/subscribe`](https://github.com/facebookincubator/muse-gadget-sdk/blob/main/linux/src/musegadget/link_client.py),
and exposes the authenticated device command described above. The public SDK does
not document a complete phone-notification feed or a power-off replay cursor.
Phone-only push categories and guaranteed delivery while the stack has no power
are therefore outside this feature. Use the Muse app to inspect complete account
history.

Background retries use the existing exponential connection backoff, capped at
two minutes, and never repost a question to recover a connection. Invalid or
expired automatic-wake sign-in must be repaired in **Settings → Muse** using the
email and authenticator steps there. Pairing and automatic wake are separate.

`updates.status` in snapshot-enabled development builds reports numeric inbox,
storage and connection counters without message text or credentials.
