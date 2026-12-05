# Talk with Muse, hands free

Tap the compact **Live chat** pill on the home screen. It stays off other pages,
Library and popups. The Settings shortcut also opens
the home conversation. Wait for **LISTENING**, then speak naturally. A short pause sends your
turn automatically; Muse's streamed reply plays without preparing an Aria MP3.
When the reply finishes, listening resumes for your next question.

While listening, **Send turn**, or the middle front button, finishes your question
immediately. Muse normally detects the end automatically. During a reply,
**Interrupt** or the middle front button stops it and opens your next turn.
**End call** closes the microphone. The avatar and
translucent reader stay visible. Tap the Conversation title for Card, Max or
two lines; drag to read older text and tap Following to resume following.
The small call controls stay on home; the dedicated Settings → Live conversation
page also has call controls. Sound can be adjusted during a call without ending it. Calls never start at boot and
never restart the microphone automatically after an error. Tap Start to retry.
Following can be toggled independently of the saved narration setting. If Muse
explicitly declines an input as side speech, the call returns to listening so
you can repeat it. Recognition and reply timing still depend on the connection
and native service; this mode does not guarantee an immediate transcript or reply.

This uses the native Muse live-call voice from your existing account. It does
not select Aria or change your narration preferences. Ordinary storytelling
still uses the chosen Aria/Piper route, word-following, and its playback controls.
Selecting Piper for narration does not turn this native cloud call into an
offline call. **Offline tools → Local AI** uses the local model and Piper;
local dictation uses the installed on-device recognizer. Local processing still
takes time, but these paths do not wait for cloud voice generation.
Full recognized sentences and Muse's reply text appear in the scrollable reader.
Provider partial transcriptions update a draft in place when supplied; final
recognized text replaces that draft after the service completes recognition.
This does not promise word-by-word input text from a service that only supplies
final sentences. Final turns queue for the existing local conversation draft;
the archive sync runs after you tap **End call**, when the audio link is free.
Let that sync finish before powering off. Partial text stays in memory until
finalized or the call ends. Live text follows
incoming transcripts, rather than claiming narration's exact word timing.

The Module's microphone is gated while its speaker plays. This hardware has no
verified acoustic echo cancellation, so use the Interrupt button to talk over
a reply. Automatic full-duplex interruption is not claimed. Volume follows the
device's existing setting, including mute.

While listening, actual microphone frames stream to the native service; a local
amplitude threshold no longer drops quiet beginnings or waits indefinitely for a
quiet room before allowing playback. Readiness requires a complete capture frame.
Native end/accepted-turn signals apply only to the current microphone press.

Live calls require Wi-Fi and Muse availability and may use the existing Muse
allowance. No additional subscription, paid speech API, phone relay or PC relay
is introduced. Offline dictation, local AI chat, Piper and locally drawn story
illustrations remain available under **Settings → Offline tools**.

Implementation uses the upstream Muse Gadget SDK's native call protocol and
bounded reply/cancellation gate (reviewed source commit
`270e653066ed9d49fefca112054843f214775262`), adapted to the Core2/Module UART.
Checked 160 ms blocks retain 16 kHz speech. Output uses compact IMA ADPCM, with
the complete predictor/index in each packet so retries and interruption cannot
introduce decoder drift. Microphone replies retain mu-law. A bounded two-packet
output window avoids waiting for every acknowledgement; microphone requests
remain serialized so their captured frames cannot be skipped or consumed twice. Quiet audio is retained, a
bounded 640 ms prefill absorbs short gaps, and silence keeps the speaker clocked
between replies instead of repeatedly starving its hardware buffer;
the Core flow target plus two in-flight packets remains below one second of audio;
complete-packet checks bind the microphone gate, volume, flush flag and sample
count to the audio, with bounded idempotent retries for damaged packets;
the account's call receives PCM16 audio through the existing encrypted session.
The Module uses its installed TinyALSA library with one persistent playback
handle. Queue limits, sequence checks and missing-peer timeouts end a failed
call rather than indefinitely replaying or recording audio. Live audio is not
saved as recordings or exported to SD by this mode.
Microphone capture owns a separate IPC socket/thread, so even a blocking vendor
speaker write cannot slow incoming capture. Native output passes through a
continuous anti-alias filter before rate reduction, without resetting that filter
at packet boundaries. Once Muse accepts the current turn, captured input and its
partial append finish, then redundant quiet uploads stop so they cannot compete
with receiving the reply. A new microphone press resumes normal input.
