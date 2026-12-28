# Play time

The Game tab of the F1 menu shows how long you have spent in the game, over all runs, with the time of the current
run underneath. The game itself keeps no play time a player can see, so the port counts it.

## How it counts

One host thread wakes every second and adds the time since its last wake when the window has the focus and the game
presented at least one frame meanwhile. So the shader prewarm before the first frame, a window left in the
background and a hung game do not count; loading screens and the game's own menus do, as they present frames. One
wake adds at most two seconds, so a machine that slept with the game open adds two seconds, not the night.

A driven start, `--seconds`, an input script or a test key, is not play: it shows the total but adds nothing.

## Where it lives

The total is kept in `playtime.txt` in the profile folder, next to `account.uid` and the saves, so it stays with
them when the install is updated or moved. It is plain text, `total_seconds <n>`, written atomically every 30 s
while it grows and once more when the game exits. A crash loses at most 30 s. A file that does not read as that is
kept as `playtime.txt.bad` and the count starts again from zero; if the copy cannot be kept, counting stays off for
that run so a later write cannot replace the unread total. Files larger than 64 KiB are left untouched and
counting stays off for that run.

The Game tab row is read only: it shows the total and the current run, and hides itself while the counter is off
(no profile directory, or an unreadable counter whose backup failed).
