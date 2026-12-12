#!/usr/bin/env bash
# Nonadjacent windows share a selector slot, never a workspace column.
set -euo pipefail
source "$UMBRIEL_HARNESS_LIB"

"$UMBRIEL" config set animation.enabled false > /dev/null
"$UMBRIEL" msg workspace-set-layout deck > /dev/null

add_tile() {
  APP_ID="$2" "$UMBRIEL_UNMAP_CLIENT" "$1" 1200 700 > /dev/null 2>&1 &
  await_window "$1"
}

pick() {
  local expected=$1
  shift
  "$UMBRIEL" settle
  "$UMBRIEL" msg overview-open deck > /dev/null
  "$UMBRIEL_POINTER_CLIENT" 1280 720 keyboard-only "$@"
  "$UMBRIEL" settle
  if ! window_by_title "$expected" | jq -e '.focused and .active' > /dev/null; then
    echo "expected $expected after $*: $("$UMBRIEL" windows --json)"
    exit 1
  fi
}

add_tile Alpha org.Editor
add_tile Mail org.Inbox
add_tile Beta org.Editor
add_tile Notes org.Pad
add_tile Gamma org.Editor
pick Beta tap 4 # Flat by default, despite the shared app ID.
"$UMBRIEL" config set overview.deck.group_by_app true > /dev/null
pick Gamma tap 111 tap 28 tap 15 tap 28 # Delete ignores the group; Enter opens at Beta, Tab reaches Gamma.
pick Notes tap 4 # The first editor reserves slot 1 even when Gamma is focused.
pick Beta tap 2 tap 3 # Group 1, member 2.
pick Mail tap 28 tap 14 tap 106 tap 28 # Backspace returns to the editor slot, Right reaches Mail.
pick Mail tap 2 tap 15 tap 1 # Escape cancels inside a group.
pick Gamma tap 53 tap 34 tap 30 tap 28 # /ga searches individual windows, including hidden members.
pick Mail tap 2 tap 53 tap 50 tap 30 tap 23 tap 28 # /mai can reach another app from an expanded group.
"$UMBRIEL" config set overview.deck.numbered_shortcuts false > /dev/null
pick Alpha tap 105 tap 28 tap 28 # Left, Enter expands, Enter activates the first editor.
"$UMBRIEL" config set overview.deck.group_by_app false > /dev/null
pick Beta tap 106 tap 106 tap 28 # Flat sequence remains Alpha, Mail, Beta.
add_tile Unknown1 ""
add_tile Unknown2 ""
"$UMBRIEL" config set overview.deck.group_by_app true > /dev/null
pick Unknown1 tap 105 tap 28 # Missing app IDs must not merge unrelated windows.

echo "Deck grouped apps by first occurrence, retained member order and kept search and cancellation local"
