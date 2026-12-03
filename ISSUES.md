# edworld — issue ledger

Permanent ledger for the app. Every session touching it starts here.
Append new findings; never re-file. Closed items stay closed, with their
evidence screenshot name. Evidence lives in `_shots\uipass\`.

Severity: HIGH (core loop broken) · MED (wrong but has a workaround) ·
LOW (cosmetic / polish) · OBS (observation, not confirmed a defect).

---

### OPEN

**W0-1 (MED)** test_app.exe run natively writes a made-up `Status.json` into the real
`%USERPROFILE%\Saved Games\Frontier Developments\Elite Dangerous\` (`test/test_app.cc:2101-2113`); under
wine that path is the throwaway prefix. On a machine with the game it would overwrite the live file. Found
2026-12-03 in the W0 wave on the EVO-X2 (no game there; the folders the test made were removed). Workaround:
never run test_app where the game is installed. Fix needs edworld's state path redirectable for the test
(it uses `SHGetKnownFolderPath(FOLDERID_SavedGames)`, `src/game_state.cc:639`, not USERPROFILE).

**W0-2 (OBS)** test_app's "the game's draws reached the runtime's re-pointed entries" fails natively in
both builds: the test patches a second bare device's context table, which Windows' d3d11 does not share
with the game's context (private table per context; shared under wine). Test premise, not an edworld
defect. doc/fork-notes.md, Toolchain (Windows).

**W0-3 (OBS)** tools/test.sh under Git Bash: Git for Windows' grep 3.0 strips `\r` before matching, so
the ini check "made when there is none, all comments" fails; doc.sh's settings.md check fails on CRLF
from `core.autocrlf=true`. Harness artifacts; the files are right.

### CLOSED

(none)
