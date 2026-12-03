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
# Env: FORGE (default https://git.tacops.io), FORGE_REPO (default: from the
# `forge` remote's URL), FORGE_TOKEN (required).
set -euo pipefail
FORGE="${FORGE:-https://git.tacops.io}"; FORGE="${FORGE%/}"
if [ -z "${FORGE_REPO:-}" ]; then
  u=$(git remote get-url forge 2>/dev/null || git remote get-url origin 2>/dev/null || true)
  FORGE_REPO=$(printf '%s' "$u" | sed -E 's#^.*/([^/]+/[^/]+?)(\.git)?$#\1#')
fi
[ -n "${FORGE_TOKEN:-}" ] || { echo "FORGE_TOKEN is not set (only a forge code-wave run has it)" >&2; exit 2; }
API="$FORGE/api/v1/repos/$FORGE_REPO"
hide() { sed -e "s#${FORGE_TOKEN}#***#g"; }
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
  *) echo "usage: forge.sh push|branch-exists|pr ..." >&2; exit 2 ;;
esac
