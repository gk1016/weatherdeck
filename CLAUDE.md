# edworld — repo rules

edworld: our fork of arturbac/edworld, an Elite Dangerous d3d11.dll proxy plugin (volumetric clouds and
more), two builds `edworld` and `edworld_eht`. Build host: EVO-X2 Windows native (forge runner
x2-win-compile); toolchain in `doc/fork-notes.md`, Toolchain (Windows).

## Standing workflow

1. `ISSUES.md` at the repo root is the permanent ledger. Every session touching the
   app starts with it: search it for the areas the work touches; no need to read
   closed items. Append new findings; never re-file. Closed items stay
   closed, with their evidence screenshot name.
2. End-to-end passes are two-phase. Survey: build with `cmake --preset edworld-release && cmake --build build/edworld-release`
   (MSVC_ROOT=C:\winsysroot, C:\tools\llvm\bin on PATH), run the verify pass with
   `bash tools/test.sh build/edworld-release <scratch>` (Git Bash, wine stand-in on PATH: fork-notes), exercise every screen, record findings, fix
   nothing. Then fix: by severity, smallest change, rebuild, reproduce the
   original steps, screenshot the fixed state, one commit per fix. Never fix
   during survey.
3. Evidence screenshots: `_shots\uipass\`, named `fixed-<issue-id>.jpg`.
4. After a fix pass: full test suite (`bash tools/test.sh build/edworld-release <scratch>`; never where the game is installed: ISSUES W0-1), push main. Never leave
   commits unpushed on this machine.
5. Releases only on explicit instruction. Path: none yet.
6. EVO-X2 is the sole build host for Windows and Linux; studio.local builds iOS
   only. devmachine02 is the game machine only, never builds.
7. Scope. The plan is the scope; without a plan, the request is. Change every file
   the work needs, tests included. There is no file-count limit. In the report, list
   any file you changed outside the plan's Likely files, and why. Split new code by
   responsibility.
   Stop and ask only when the work would go beyond what was asked, can't be undone
   (deleting or rewriting stored user data, production, a release), or hits a stop
   condition in the plan.
   If you can't verify a behaviour on screen or by test, build it, mark it
   "not verified" and name the check Graham needs to do. Never report it as met.
8. Production engine data is changed only through the engine's API endpoints.
   No direct SQL against the prod database without an explicit instruction
   naming the statement.

## Execution role

When told "Execute claude/plans/<file>":

1. Read the plan, CLAUDE.md, ISSUES.md, and the latest claude/reports/ entry.
2. Enter Plan mode: read every source file the plan names, then write your execution
   plan — what you'll change, in what order, how each acceptance criterion gets
   verified. If anything in the plan contradicts the code as it actually is, say so
   here, before touching anything.
3. Execute. Fix the root cause, not the symptom, and don't refactor code the criterion
   doesn't need. Build, run, reproduce, verify on screen or
   by test. One commit per criterion, message referencing the plan filename.
4. If the Scope rule says stop, stop that criterion only. Finish every criterion that
   doesn't depend on the answer, then put the question under `## Stopped` in the report
   and PR.
5. On completion: run the full suite, push the repo, then write
   claude/reports/<same filename as the plan>.md with: criteria met (with evidence
   screenshot names), criteria not met and why, deviations from the plan and why, new
   issues found (also appended to ISSUES.md), what's left. Commit and push the report.

Never fix during a survey pass. Never leave commits unpushed. Never release without an
explicit instruction.

## Running as the GitHub Action

When you run as claude-code-action (`.github/workflows/claude.yml`, triggered by
`@claude` on an issue comment), there is nobody at the keyboard:

1. Take the plan path from the triggering comment (`Execute claude/plans/<file>`)
   and follow that plan file under the Execution role above, without the
   interactive Plan-mode approval: state any contradiction with the code in the PR
   body instead.
2. Work only on the Action's `claude/` branch. Never push main.
3. After the last criterion commit, write the report to
   `claude/reports/<plan filename>` as usual and commit it on the branch. Then
   the Codex check, before the PR: run
   `codex exec --sandbox read-only --ephemeral -o .git/codex-check.md "Follow
   claude/review/codex-adversarial.md. The change is git diff main...HEAD."` as
   one command (no pipes, no `$(...)`), then Read `.git/codex-check.md`. Judge
   each finding against the code; fix the ones that hold up with the smallest
   change, one commit each. The PR body carries a `## Codex check` section:
   findings fixed (with commit), findings not fixed and why, and on its last
   line `<!-- codex-check <head-sha> -->`. If `codex` fails or times out, the
   section says so with the error line and the PR still opens.
4. Open a DRAFT PR (`gh pr create --draft --base main`) titled from the plan's
   first heading, with `Closes #<issue>` in the body.
5. The runner is EVO-X2 Windows native: no game on it, so nothing that needs the game
   runs there; it has a GPU (render_test draws on it), but test_app writes Saved Games (ISSUES W0-1). The stack's build workflow checks
   the PR and its verify workflow runs the screen pass and marks it ready; list
   only click-driven checks as needs-Graham. That alone is not a block.
6. Blocked otherwise (a stop-and-ask condition, an ambiguous criterion): finish the
   criteria that don't depend on the answer, then comment the question on the issue, add label `needs-graham` (`gh issue edit <n>
   --add-label needs-graham`), then stop. The comment goes first and the label
   second: notify-graham sends Discord the labeler's newest comment.
7. No release, no prod, no engine data. Never print a secret.
8. If this run dies after criterion commits (turn cap, timeout), the branch
   stays; Cowork opens the PR from it and runs the Codex check. Nothing is lost.
