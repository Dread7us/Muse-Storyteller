# Muse allowance: estimate versus sync

The Module anchors the estimate to the last verified Muse percentage. It counts outgoing
and incoming characters and outgoing turns from locally saved Muse exchanges. The estimator
stores only counts and calibration readings. It uses up to 28 recent calibration intervals,
gives more weight to recent evidence, and keeps learned rates across weekly resets. Small
unchanged readings can accumulate before they affect the fit, and readings at 100% do not
train it. Upgraded installations start with their previous combined rate and build new
directional history from subsequent exchanges.

Repeated increases during periods with zero device traffic can support a bounded estimate
of account activity outside those exchanges. This allowance estimate uses at most one day
of that projected activity per reading. Muse’s own reading is the source for spending and
limit decisions. Browser and phone activity, tool work, and provider billing weights can
still move the verified meter differently from the estimate.

## Is the estimate improving?

Starting in 0.6.1, each device check takes a snapshot of the displayed percentage before
the request goes out. When a verified reading arrives, the Module saves both numbers and
the signed error in percentage points. A negative error means the estimate was low. The
popup shows the latest comparable result and the mean absolute error of up to five checks.
The full report compares the most recent five with the preceding five once ten comparable
checks are available. Lower mean absolute error means smaller misses in that sample.

The report retains up to 120 verified checks locally. The first check without an estimate,
checks that cross a reset, and older clients that supply only a pre-apply estimate are
excluded from the trend. Repeated deliveries of the same reading count once. The separate
desktop alert monitor does not feed these device accuracy records.

On the Module, run `python3 -B /opt/muse-core2-bridge/muse_usage.py --accuracy` to read
the report. It contains percentages and timestamps. Keep your report private.

The popup shows estimated remaining allowance, the last confirmed Muse percentage,
reset date, and last successful sync. A failed check retains the last good observation.

Starting in 0.7.0, a successful check also captures the exact reset timestamp if Muse's
subscription-status tool supplies it. The popup counts down in days, hours, minutes and
seconds. The reset date is labeled UTC. Missing exact timestamps stay unknown instead
of assuming midnight. A confirmed timestamp can survive a later date-only reading for
the same period. A new period clears the old timestamp.

The countdown uses elapsed time so a clock adjustment does not make it jump. After a
reboot, the Module needs either a valid clock or another successful check to restore
the countdown. At zero the popup asks for a check and keeps the previous allowance
visible until Muse confirms the reset.

## Check from the device

Tap **Check now** in Muse account usage. The Core2 asks the paired Muse to use
its own subscription-status tool in a separate chat and fetches that request’s
small private result over the existing paired connection. The Module rejects
stale or invalid results and confirms the applied reading. The device also
checks when online and idle if its last successful reading is a day old.

The device uses the consumer Muse account already paired to it. Each check is
a short Muse request that may count toward the account’s allowance. A failed or
exhausted Muse session leaves the local estimate available with its last sync date.
The Gadget SDK does not document a direct consumer allowance endpoint.

## Retired PC/browser checking

The Chrome extension, native messaging host, PC check queue and USB calibration
commands are retired. Current firmware uses the paired Wi-Fi check above.
Remove the old Muse Device Usage Check extension if it remains installed; leave
unrelated browser extensions and USB/display software alone. Historical backups
are recovery material, not installation instructions.

An optional desktop alert monitor can read the last confirmed device observation
while the Module is connected. It must use the confirmed percentage, not the
estimate, and must leave its last good reading intact while disconnected. It does
not perform the device's check, and desktop monitoring cannot run with the PC off.
The device's independent Wi-Fi refresh continues while it is online and idle.

The UI disables repeated requests while checking, uses a generous timeout, and offers
Retry when confirmation does not arrive. “Synced successfully” follows a verified applied
reading; the date is the last successful transfer, not the time the popup was opened.
