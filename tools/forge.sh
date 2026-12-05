#!/usr/bin/env bash
# Forge (git.tacops.io) git + API calls for a forge code wave. The token is in
# $FORGE_TOKEN (set by .gitea/workflows/code-wave-forge.yml; a write:repository
# token). Pushes go to the forge by URL, never to any GitHub remote. The token is
# never printed: it travels in an http.extraHeader / Authorization header only.
#
#   tools/forge.sh push [--force] <refspec>...            git push <forge url> <refspec>... (cwd = repo)
#   tools/forge.sh branch-exists <branch>                 prints yes|no; exit 0 either way
#   tools/forge.sh pr --title <t> --body-file <f> --head <branch> [--base main]
#                                                         opens a PR (draft = 'WIP: ' title prefix,
#                                                         Gitea's draft form); prints PR_URL=<url>
#   tools/forge.sh decide "<text>"                        Graham has to decide something: posts
#                                                         "[<repo>] Decide: <text>" on the lane issue,
#                                                         labels it needs-graham, then sends the same
#                                                         line to Discord. Comment first, label second.
# Env: FORGE (default https://git.tacops.io), FORGE_REPO (default: from the
# `forge` remote's URL), FORGE_TOKEN (required).
# decide only: LANE_ISSUE (default: .gitea/forge-lane.env, then 1); the webhook in
# DISCORD_WEBHOOK or HOOK (a wave has HOOK; never printed); the issue calls use
# FORGE_ISSUE_TOKEN, else the run's ACTIONS_RUNTIME_TOKEN, else FORGE_TOKEN (a
# wave's FORGE_TOKEN is write:repository only: 403 on issues; the run token can).
set -euo pipefail
FORGE="${FORGE:-https://git.tacops.io}"; FORGE="${FORGE%/}"
if [ -z "${FORGE_REPO:-}" ]; then
  u=$(git remote get-url forge 2>/dev/null || git remote get-url origin 2>/dev/null || true)
  FORGE_REPO=$(printf '%s' "$u" | sed -E 's#^.*/([^/]+/[^/]+?)(\.git)?$#\1#')
fi
[ -n "${FORGE_TOKEN:-}" ] || { echo "FORGE_TOKEN is not set (only a forge code-wave run has it)" >&2; exit 2; }
API="$FORGE/api/v1/repos/$FORGE_REPO"
ITOKEN="${FORGE_ISSUE_TOKEN:-${ACTIONS_RUNTIME_TOKEN:-$FORGE_TOKEN}}"
hide() { sed -e "s#${FORGE_TOKEN}#***#g" -e "s#${ITOKEN}#***#g"; }
op="${1:-}"; shift || true
case "$op" in
  push)
    [ $# -gt 0 ] || { echo "push: no refspec" >&2; exit 2; }
    force=""; if [ "${1:-}" = "--force" ]; then force="--force"; shift; fi
    auth=$(printf 'x-access-token:%s' "$FORGE_TOKEN" | base64 -w0)
    export GIT_TERMINAL_PROMPT=0
    unset GIT_TRACE GIT_TRACE2 GIT_TRACE2_EVENT GIT_TRACE2_PERF GIT_TRACE_CURL GIT_TRACE_PACKET GIT_CURL_VERBOSE
    set +e
    out=$(git -c credential.helper= -c "http.extraHeader=Authorization: basic $auth" push -q $force "$FORGE/$FORGE_REPO.git" "$@" 2>&1); rc=$?
    set -e
    printf '%s\n' "$out" | sed -e "s#${auth}#***#g" | hide
    [ $rc -eq 0 ] || { echo "forge push failed (rc $rc): $*" >&2; exit $rc; }
    echo "forge: pushed $*"
    ;;
  branch-exists)
    [ $# -eq 1 ] || { echo "branch-exists: one branch name" >&2; exit 2; }
    b=$(python3 -c 'import sys,urllib.parse;print(urllib.parse.quote(sys.argv[1],safe=""))' "$1")
    code=$(curl -sS -o /dev/null -w '%{http_code}' -H "Authorization: token $FORGE_TOKEN" "$API/branches/$b")
    case "$code" in 200) echo yes ;; 404) echo no ;; *) echo "forge GET branch failed (HTTP $code)" >&2; exit 1 ;; esac
    ;;
  pr)
    title=""; body=""; head=""; base="main"
    while [ $# -gt 0 ]; do
      case "$1" in
        --title) title="$2"; shift 2 ;; --body-file) body="$2"; shift 2 ;;
        --head) head="$2"; shift 2 ;; --base) base="$2"; shift 2 ;;
        *) echo "pr: unknown arg $1" >&2; exit 2 ;;
      esac
    done
    [ -n "$title" ] && [ -n "$body" ] && [ -n "$head" ] || { echo "pr: --title, --body-file and --head are required" >&2; exit 2; }
    [ -f "$body" ] || { echo "pr: body file not found: $body" >&2; exit 2; }
    case "$title" in WIP:*|"[WIP]"*) ;; *) title="WIP: $title" ;; esac
    resp=$(python3 -c 'import sys,json;print(json.dumps({"title":sys.argv[1],"body":open(sys.argv[2]).read(),"head":sys.argv[3],"base":sys.argv[4]}))' "$title" "$body" "$head" "$base" \
      | curl -sS -w '\n%{http_code}' -X POST -H "Authorization: token $FORGE_TOKEN" -H 'Content-Type: application/json' -d @- "$API/pulls")
    code=$(printf '%s' "$resp" | tail -n1); json=$(printf '%s' "$resp" | sed '$d')
    [ "$code" = 201 ] || { echo "forge PR create failed (HTTP $code; stop-and-ask: no personal token substituted): $(printf '%s' "$json" | head -c 300 | hide)" >&2; exit 1; }
    url=$(printf '%s' "$json" | python3 -c 'import sys,json;print(json.load(sys.stdin)["html_url"])')
    echo "PR_URL=$url"
    ;;
  decide)
    text=$(printf '%s' "$*" | tr '\r\n' '  ' | cut -c1-1800)
    [ -n "$(printf '%s' "$text" | tr -d '[:space:]')" ] || { echo 'decide: no text (forge.sh decide "<what Graham has to decide>")' >&2; exit 2; }
    issue="${LANE_ISSUE:-}"
    [ -n "$issue" ] || issue=$(sed -n -E 's/^LANE_ISSUE=([0-9]+).*/\1/p' .gitea/forge-lane.env 2>/dev/null | tail -n1 || true)
    case "$issue" in ''|*[!0-9]*) issue=1 ;; esac
    line="[${FORGE_REPO#*/}] Decide: $text"
    js() { python3 -c 'import sys,json;print(json.dumps(json.loads(sys.argv[1]) if sys.argv[1][:1] in "{[" else {sys.argv[1]:sys.argv[2]}))' "$@"; }
    # $1 method, $2 path under the repo API, stdin = JSON body; prints the response, fails on non-2xx
    icall() {
      local resp code
      resp=$(curl -sS -w '\n%{http_code}' -X "$1" -H "Authorization: token $ITOKEN" -H 'Content-Type: application/json' -d @- "$API/$2")
      code=$(printf '%s' "$resp" | tail -n1)
      case "$code" in 2*) printf '%s' "$resp" | sed '$d' ;; *) echo "decide: forge $1 $2 failed (HTTP $code): $(printf '%s' "$resp" | sed '$d' | head -c 200 | hide)" >&2; return 1 ;; esac
    }
    js body "$line" | icall POST "issues/$issue/comments" > /dev/null || exit 1
    echo "forge: Decide line on #$issue"
    # the label by id (created if the repo has none: forge repos are born without it)
    lid=$(curl -sS -H "Authorization: token $ITOKEN" "$API/labels?limit=100" | python3 -c 'import sys,json
try: print(next((l["id"] for l in json.load(sys.stdin) if l.get("name") == "needs-graham"), ""))
except Exception: print("")')
    [ -n "$lid" ] || lid=$(js '{"name":"needs-graham","color":"#b60205","description":"Waiting on Graham"}' | icall POST labels | python3 -c 'import sys,json;print(json.load(sys.stdin)["id"])') || lid=""
    lab=0
    if [ -n "$lid" ] && js "{\"labels\":[$lid]}" | icall POST "issues/$issue/labels" > /dev/null; then echo "forge: #$issue labelled needs-graham"; else echo "decide: needs-graham not set on #$issue" >&2; lab=1; fi
    hook="${DISCORD_WEBHOOK:-${HOOK:-}}"
    [ -n "$hook" ] || { echo "decide: no DISCORD_WEBHOOK/HOOK in the environment; Discord not told (the issue has the line)" >&2; exit 3; }
    code=$(python3 -c 'import sys,json;print(json.dumps({"content":sys.argv[1]+"\n"+sys.argv[2],"allowed_mentions":{"parse":[]}}))' "→ $line" "$FORGE/$FORGE_REPO/issues/$issue" \
      | curl -sS -o /dev/null -w '%{http_code}' -H 'Content-Type: application/json' -d @- "$hook" 2> /dev/null) || code=000
    case "$code" in 2*) echo "discord: Decide line sent" ;; *) echo "decide: discord post failed (HTTP $code)" >&2; exit 3 ;; esac
    [ "$lab" = 0 ] || exit 1
    ;;
  *) echo "usage: forge.sh push|branch-exists|pr|decide ..." >&2; exit 2 ;;
esac
