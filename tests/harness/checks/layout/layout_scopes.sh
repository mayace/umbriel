#!/usr/bin/env bash
# harness: outputs=2
# Scoped actions synchronize the existing workspaces without changing the unflagged target.
set -euo pipefail

cat >> "$UMBRIEL_CONFIG" <<'EOF'
[output.HEADLESS-1]
workspaces = 2
[output.HEADLESS-2]
workspaces = 2
EOF
"$UMBRIEL" msg config-reload > /dev/null

layout() { "$UMBRIEL" msg workspace-set-layout "$@" > /dev/null; }
workspaces() { "$UMBRIEL" workspaces --json; }

layout deck
workspaces | jq -e 'length == 4 and ([.[] | select(.layout == "deck")] | length == 1)' > /dev/null
output=$(workspaces | jq -r '.[] | select(.layout == "deck") | .output')
# The active workspace is already Deck; its neighbor still needs changing.
layout deck --output
workspaces | jq -e --arg output "$output" 'all(.[]; .layout == (if .output == $output then "deck" else "scrolling" end))' > /dev/null
layout toggle --output
workspaces | jq -e 'all(.[]; .layout == "scrolling")' > /dev/null
layout master
layout toggle master deck --global
workspaces | jq -e 'all(.[]; .layout == "deck")' > /dev/null
layout toggle --global
workspaces | jq -e 'all(.[]; .layout == "scrolling")' > /dev/null

echo 'workspace, output and global layout scopes verified on four workspaces'
