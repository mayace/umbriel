#!/usr/bin/env bash
# Search edits must never activate positional shortcuts or change the underlying column order.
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

add_tile Help2 org.Editor
add_tile Mail org.Inbox
add_tile Help1 org.Editor
add_tile Notes org.Pad

pick Help1 mod control tap 31 mod none tap 35 tap 18 tap 38 tap 25 tap 2 tap 28 # Ctrl+S help1 Enter
pick Help2 tap 53 tap 18 tap 32 tap 15 tap 28 # /ed Tab wraps in the two Editor matches.
pick Help1 tap 53 tap 35 mod control tap 31 mod none tap 28 # /h Ctrl+S cycles past Mail.
pick Help1 tap 53 tap 50 tap 1 # Escape cancels /m without focusing Mail.
pick Mail tap 53 tap 50 tap 45 tap 28 tap 14 tap 28 # /mx has no matches; Enter, Backspace, Enter.
pick Notes tap 53 tap 35 mod control tap 34 mod none tap 5 # Ctrl+G restores positional shortcuts.
pick Mail tap 3 # Reopening starts unfiltered, in original order.

echo "Deck search filtered titles and app IDs, cycled matches, cancelled and preserved tile order"
