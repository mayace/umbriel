#!/usr/bin/env bash
# harness: outputs=2
# A dashboard can move a background window without first taking focus away from another client.
set -euo pipefail

msg() { "$UMBRIEL" msg "$@" > /dev/null; }
windows() { "$UMBRIEL" windows --json; }
workspaces() { "$UMBRIEL" workspaces --json; }
workspace_id() { workspaces | jq -er --arg name "$1" '.[] | select(.name == $name) | .id'; }
spawn() {
  foot --title="$1" sleep 120 > /dev/null 2>&1 &
  for _ in $(seq 60); do
    if windows | jq -er --arg title "$1" '.[] | select(.title == $title) | .id'; then return; fi
    sleep 0.05
  done
  echo "window $1 did not map" >&2; return 1
}

# Window .active is seat focus; workspace .focused tracks the pointer's output.
expect_state() {
  "$UMBRIEL" settle
  if ! windows | jq -e --arg source "$source" --arg anchor "$anchor" --arg left "$left" \
      --arg target "$1" --arg active "$2" '
      any(.[]; .id == $anchor and .workspace == $left) and
      any(.[]; .id == $source and .workspace == $target) and
      ([.[] | select(.active) | .id] == (if $active == "" then [] else [$active] end))' > /dev/null ||
      ! workspaces | jq -e --arg pointer "$3" '
      any(.[]; .focused and .id == $pointer) and
      ([.[] | select(.active) | .name] | sort == ["LEFT", "RIGHT"])' > /dev/null; then
    echo "unexpected state after move to $1 (seat=$2 pointer=$3): $(windows) $(workspaces)"; exit 1
  fi
}

cat >> "$UMBRIEL_CONFIG" <<'CONFIG'
[animation]
enabled = false
[output.HEADLESS-1]
workspaces = ["LEFT", "PARK"]
[output.HEADLESS-2]
workspaces = ["RIGHT"]
[input.cursor]
follows_focus = true
CONFIG
msg config-reload
msg workspace-switch LEFT
left=$(workspace_id LEFT)
park=$(workspace_id PARK)
right=$(workspace_id RIGHT)
source=$(spawn source)
anchor=$(spawn anchor)
msg window-focus "$anchor"
expect_state "$left" "$anchor" "$left"

msg window-move-to-workspace-silent --index 2 --output HEADLESS-1 --window "$source"
expect_state "$park" "$anchor" "$left"
# Even a following move must not activate an unchanged destination.
msg window-move-to-workspace PARK --window "$source"
expect_state "$park" "$anchor" "$left"

# Pull from an inactive workspace into the current empty dashboard, then send back across outputs.
msg workspace-switch RIGHT
msg window-move-to-workspace-silent --index 1 --output HEADLESS-2 --window "$source"
expect_state "$right" "" "$right"
msg window-focus "$anchor"
msg window-move-to-workspace-silent LEFT --window "$source"
expect_state "$left" "$anchor" "$left"
msg window-move-to-workspace --window "$source" RIGHT
expect_state "$right" "$source" "$right"

# Pinned windows cannot leave their output's active workspace.
msg window-toggle-floating
msg window-toggle-pinned
if msg window-move-to-workspace LEFT --window "$source" 2>/dev/null; then
  echo 'accepted pinned window ID'; exit 1
fi
expect_state "$right" "$source" "$right"

# A closed ID must neither fall back to the anchor nor create a workspace.
msg window-close "$source"
for _ in $(seq 60); do
  [[ $(windows | jq length) == 1 ]] && break
  sleep 0.05
done
msg window-focus "$anchor"
if error=$(msg window-move-to-workspace-silent NEW --create --window "$source" 2>&1) || [[ $error != *"unknown window"* ]]; then
  echo "expected stale window rejection, got: $error"; exit 1
fi
workspaces | jq -e 'all(.[]; .name != "NEW")' > /dev/null
windows | jq -e --arg id "$anchor" --arg left "$left" 'length == 1 and .[0].id == $id and .[0].active and .[0].workspace == $left' > /dev/null
