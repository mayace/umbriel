#!/usr/bin/env bash
set -euo pipefail
source "$(dirname -- "$0")/common.sh"

[[ -f $marker ]] || fail 'No managed Deck installation found.'
state=$(systemctl --user show umbriel.service -p ActiveState --value)
[[ $state == inactive || $state == failed ]] || fail 'Log out of Umbriel before uninstalling.'

sudo rm -f -- "$entry"
rm -f -- "$dropin"
systemctl --user daemon-reload
systemctl --user unset-environment UMBRIEL_DECK_LOGIN
sudo rm -f -- "$prefix/bin/"{umbriel,start-umbriel-deck,umbriel-selector}
sudo rm -rf -- "$prefix/share/umbriel"
sudo rm -f -- "$marker"
sudo rmdir --ignore-fail-on-non-empty -- "$prefix/bin" "$prefix/share" "$prefix"
echo 'Removed Deck integration. Both configuration files were left untouched.'
