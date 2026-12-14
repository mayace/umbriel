#!/usr/bin/env bash
set -euo pipefail
source "$(dirname -- "$0")/common.sh"

pacman -Qq umbriel >/dev/null || fail 'Install the official Arch umbriel package first.'
systemctl --user show-environment >/dev/null
if [[ -f $config/umbriel/config.toml ]]; then
    /usr/bin/umbriel config validate -c "$config/umbriel/config.toml" ||
        fail 'Move Deck-only settings into deck.toml before installing.'
fi
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
meson setup --reconfigure build-deck --prefix="$prefix" --buildtype=release -Dinit=systemd
meson compile -C build-deck
meson install -C build-deck --no-rebuild --destdir "$stage"
image=$stage$prefix

# Keep all personal settings outside the installation. Seed only a missing file.
deck=$config/umbriel/deck.toml
if [[ ! -e $deck && ! -L $deck ]]; then
    mkdir -p -- "${deck%/*}"
    {
        if [[ -f $config/umbriel/config.toml ]]; then
            printf '[include]\nfiles = ["config.toml"]\n\n'
        fi
        printf '[layout]\nmode = "deck"\n'
    } > "$stage/deck.toml"
    install -m600 "$stage/deck.toml" "$deck"
fi
"$image/bin/umbriel" config validate -c "$deck"

# Do not deploy Meson's stock launcher, session entry or systemd units.
printf '%s\n' "$UID" > "$stage/owner"
sudo install -Dm644 "$stage/owner" "$marker"
sudo install -Dm755 -t "$prefix/bin" "$image/bin/umbriel" tools/deck/{umbriel-selector,start-umbriel-deck}
sudo install -d "$prefix/share/umbriel"
sudo cp -R -- "$image/share/umbriel/." "$prefix/share/umbriel/"
install -Dm644 tools/deck/override.conf "$dropin"
systemctl --user daemon-reload
sudo install -Dm644 tools/deck/umbriel-deck.desktop "$entry"
echo 'Installed. Select Umbriel Deck at your next login.'
