#!/usr/bin/env bash
# PreToolUse hook for Bash: asks for approval before a shell command that looks
# like it changes files in tests/ (the Edit(tests/**) permission rule only
# covers Claude's file tools, not sed, python, mv and the like).
# Reads the tool call as JSON on stdin; prints an "ask" decision or nothing.

command=$(jq -r '.tool_input.command // ""')

# Only commands that mention tests/ ...
grep -q 'tests/' <<<"$command" || exit 0

# ... and do something that can write: in-place edits, scripts, redirection
# into a file (not 2> or &>), moving, copying, deleting, or git restoring.
writes='sed[[:space:]]+-i|perl[[:space:]]+-[a-z]*i|python|(^|[^0-9&])>[^&]|\btee\b|\bmv\b|\bcp\b|\brm\b|\btouch\b|git[[:space:]]+(rm|mv|checkout|restore)'
grep -Eq "$writes" <<<"$command" || exit 0

cat <<'EOF'
{"hookSpecificOutput": {"hookEventName": "PreToolUse", "permissionDecision": "ask", "permissionDecisionReason": "This command may change files in tests/. Test changes need your approval."}}
EOF
