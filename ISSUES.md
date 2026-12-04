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

**W1-1 (OBS)** The weather menu's keys reach the game too (by design: `GetAsyncKeyState`, no WndProc/Present hook;
doc/fork-notes.md, Weather menu input). While the menu is open, Up/Down/Left/Right, Enter and Backspace also do what
the game binds them to, and the default `menu_key = F10` is, as far as known here, the game's screenshot key. Found
2026-12-03 in the W1 wave by reading, not seen in game. To check on the game box; `menu_key` moves it.

**W1-2 (OBS)** A fault in the weather menu logs two lines, not the plan's one: edplugin_common's guard_t says the
fault (`menu: ... (1 of 1)`) and then `menu: off for this session (the limit of faults, 1 fault(s))`. The menu is off
after it and the game draws on, as asked. Library behaviour, the same for every guard (build_info's too).

**W1.1-1 (OBS)** The weather menu's frame count (W1.1 criterion 3, `build_info_after`) has no Present to key on: a
frame begins at the first draw to the back buffer after a draw to another target (or 4 ms after the last). A game frame
that draws to another target between two draws to the back buffer counts as two, so the keys are read twice in it
(harmless for the edge detector, which compares with the last read). Only a Present hook closes it; the plan forbids
one. Found 2026-12-03 in the W1.1 wave by reading.

**W1.1-2 (OBS)** When the menu's save finds the player's own change of the key (W1.1 criterion 1), the log has the
menu's `menu: <key> <value>` line for the value it then does not write, followed by `settings: <key> changed in ...:
its value there kept, the menu's not written` and the `settings: read again` line with the file's value. Correct, but
the first line alone reads as saved. Found 2026-12-03 in weather_test's log.

### CLOSED

**W1-3 (MED)** tools/test.sh has no way to leave test_app out, so in a lane that forbids writes outside the checkout
the whole suite cannot run as written (W0-1: test_app writes `Saved Games\...\Status.json`). The W1 wave ran it once
by mistake (a copy meant to skip test_app did not, CRLF); the folder it made held only that file and was removed.
Fix: an option or variable in test.sh to skip run_variant, or W0-1's redirect.
  CLOSED 2026-12-03 by W1.1 criterion 9 (commit `4963d93`): `EDWORLD_SKIP_TEST_APP=1` in tools/test.sh, `tools/*.sh`
  LF by `.gitattributes`. Evidence: the W1.1 suite run (`--- test_app: not run (EDWORLD_SKIP_TEST_APP=1)`,
  `=== overall: PASSED`, Saved Games untouched); no screenshot, nothing on screen.
