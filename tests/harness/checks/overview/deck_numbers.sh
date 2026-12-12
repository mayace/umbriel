#!/usr/bin/env bash
# Deck numbers activate positions immediately, including after reordering. Neither hidden badges nor global
# overview shortcut preferences should change the Deck key map.
set -euo pipefail
source "$UMBRIEL_HARNESS_LIB"

"$UMBRIEL" config set animation.enabled false > /dev/null
"$UMBRIEL" config set overview.shortcuts false > /dev/null
"$UMBRIEL" msg workspace-set-layout deck > /dev/null

add_tile() {
  "$UMBRIEL_UNMAP_CLIENT" "tile-$1" 1200 700 > /dev/null 2>&1 &
  await_window "tile-$1"
}

pick() {
  local expected=$1
  shift
  "$UMBRIEL" settle
  "$UMBRIEL" msg overview-open deck > /dev/null
  "$UMBRIEL_POINTER_CLIENT" 1280 720 keyboard-only "$@"
  "$UMBRIEL" settle
  if ! window_by_title "tile-$expected" | jq -e '.focused and .active' > /dev/null; then
    echo "expected tile-$expected after $*: $("$UMBRIEL" windows --json)"
    exit 1
  fi
}

add_tile 1
add_tile 2
pick 1 tap 11 tap 2 # 0 has no match yet; 1 confirms without Enter.
pick 2 tap 3
for i in {3..11}; do
  add_tile "$i"
done
pick 10 tap 11 # 0 selects the tenth tile.
pick 11 tap 106 tap 28 # Right, Enter still reaches the unnumbered eleventh tile.
"$UMBRIEL" msg window-move-left > /dev/null
pick 1 tap 2
"$UMBRIEL" config set overview.deck.show_numbers false > /dev/null
pick 11 tap 11 # The eleventh tile moved into the tenth position.
"$UMBRIEL" config set overview.deck.numbered_shortcuts false > /dev/null
pick 10 tap 2 tap 106 tap 28 # 1 is ignored, so Right moves from position ten to eleven.

echo "Deck shortcuts followed column order, respected both switches and left later tiles reachable"
