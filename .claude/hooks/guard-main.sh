#!/usr/bin/env bash
# PreToolUse hook for Bash. It blocks commits to main and pushes to main.
# Exiting with code 2 blocks the command, and the agent sees the message on stderr.
cd "${CLAUDE_PROJECT_DIR:-.}" || exit 0
input=$(cat)
# Use jq to get tool_input.command if it's installed. Windows Git Bash often doesn't have jq, so fall back
# to scanning the raw JSON. That can only cause an extra block, never a missed one.
if command -v jq >/dev/null 2>&1; then
  cmd=$(printf '%s' "$input" | jq -r '.tool_input.command // empty')
  cwd=$(printf '%s' "$input" | jq -r '.cwd // empty')
else
  cmd=$input
  cwd=$(printf '%s' "$input" | sed -nE 's/.*"cwd"[[:space:]]*:[[:space:]]*"([^"]*)".*/\1/p' | sed 's/\\\\/\\/g')
fi
[ -z "$cmd" ] && exit 0

block() { echo "Blocked by .claude/hooks/guard-main.sh: $1 Work on a branch and open a PR (CLAUDE.md section 2)." >&2; exit 2; }

# Check the branch of the folder the command runs in, not always the main checkout: agents working in a
# git worktree (e.g. .claude/worktrees/...) are on their own branch there. Order: the command's working
# folder, then a leading `cd <dir>`, then `git -C <dir>`. If any of those can't be entered we stay where
# we are (the main checkout), which is the old behaviour.
[ -n "$cwd" ] && cd "$cwd" 2>/dev/null
lead_cd=$(printf '%s' "$cmd" | sed -nE '1s/^[[:space:]]*cd[[:space:]]+"?([^"&;|[:space:]]+)"?.*/\1/p')
[ -n "$lead_cd" ] && cd "$lead_cd" 2>/dev/null
git_c=$(printf '%s' "$cmd" | sed -nE 's/.*git[[:space:]]+-C[[:space:]]+"?([^"[:space:]]+)"?[[:space:]]+(commit|push).*/\1/p' | head -1)
[ -n "$git_c" ] && cd "$git_c" 2>/dev/null
branch=$(git branch --show-current 2>/dev/null)

if printf '%s' "$cmd" | grep -Eq '(^|[;&|"[:space:]])git[[:space:]]+(-C[[:space:]]+[^[:space:]]+[[:space:]]+)?commit\b'; then
  [ "$branch" = "main" ] && block "you're on main."
fi
if printf '%s' "$cmd" | grep -Eq '(^|[;&|"[:space:]])git[[:space:]]+(-C[[:space:]]+[^[:space:]]+[[:space:]]+)?push\b'; then
  # Keep only the push command's own arguments, cut off at the next ; & | newline or quote
  # (e.g. in `git push && gh pr create --base main` the `--base main` isn't a push).
  push_part=$(printf '%s' "$cmd" | tr '\n' ';' | sed -E 's/\\n/;/g; s/.*git[[:space:]]+(-C[[:space:]]+[^[:space:]]+[[:space:]]+)?push//; s/[;&|"].*//')
  if printf '%s' "$push_part" | grep -Eq '(^|[[:space:]:+])main([[:space:]"]|$|;|&)'; then
    block "that pushes to main."
  fi
  # A bare `git push` while on main
  if [ "$branch" = "main" ] && ! printf '%s' "$push_part" | grep -Eq '[[:space:]][^-[:space:]]+[[:space:]]+[^-[:space:]]+'; then
    block "you're on main."
  fi
fi
exit 0
