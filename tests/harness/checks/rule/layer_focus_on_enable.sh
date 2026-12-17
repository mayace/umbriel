#!/usr/bin/env bash
# Only an opted-in none -> on-demand transition may claim a free seat without remapping.
set -euo pipefail
source "$UMBRIEL_HARNESS_LIB"
readonly LOG="$UMBRIEL_RUNTIME_DIR/launcher.log"
mkfifo "$UMBRIEL_RUNTIME_DIR/control"
exec 7<> "$UMBRIEL_RUNTIME_DIR/control"
LAYER_CONTROL=1 "$UMBRIEL_LAYER_CLIENT" HEADLESS-1 0 bottom-layer <&7 > "$LOG" 2>&1 &
await_events "$LOG" ready 1 launcher

# Wait for each commit before querying the compositor, including negative assertions.
keyboard() {
  echo "keyboard $1 $2" >&7
  await_lines "$LOG" "done $1" 1
}
launcher() {
  "$UMBRIEL" layers --json | jq -e ".[] | select(.layer == \"bottom\" and .mapped) | $1" > /dev/null
}

keyboard default on-demand
launcher '(.focus_on_enable | not) and (.focused | not) and .keyboard_interactivity == "on_demand"'
cat >> "$UMBRIEL_CONFIG" <<'CONFIG'
[[layer_rule]]
match.namespace = "^umbriel-output-restore-regression$"
match.layer = "bottom"
focus_on_enable = true
CONFIG
"$UMBRIEL" msg config-reload > /dev/null
keyboard repeated on-demand
launcher '.focus_on_enable and (.focused | not)'
keyboard disable none
keyboard enable on-demand
launcher '.focused'
keyboard release none
launcher '(.focused | not) and .keyboard_interactivity == "none"'

# A regular on-demand panel, not just an exclusive layer, must keep its focus.
"$UMBRIEL_LAYER_CLIENT" HEADLESS-1 40 keyboard=on-demand > "$UMBRIEL_RUNTIME_DIR/panel.log" 2>&1 &
await_events "$UMBRIEL_RUNTIME_DIR/panel.log" ready 1 panel
keyboard occupied on-demand
launcher '.focused | not'
"$UMBRIEL" layers --json | jq -e 'any(.[]; .layer == "top" and .focused)' > /dev/null
