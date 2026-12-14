# Shared paths and preflight checks for install.sh and uninstall.sh.
fail() { echo "$*" >&2; exit 1; }

(( EUID != 0 )) || fail 'Run as your login user, not with sudo.'
cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.."
prefix=/opt/umbriel-deck
config=${XDG_CONFIG_HOME:-$HOME/.config}
dropin=$config/systemd/user/umbriel.service.d/90-umbriel-deck.conf
entry=/usr/share/wayland-sessions/umbriel-deck.desktop
marker=$prefix/.umbriel-deck-owner

# A single installation serves one user. Never adopt an existing /opt tree.
if [[ -e $prefix || -L $prefix ]]; then
    [[ ! -L $prefix && -f $marker && $(< "$marker") == "$UID" ]] ||
        fail "Not your Deck installation: $prefix"
fi
check_file() {
    local target=$1 source=$2
    if [[ -e $target || -L $target ]]; then
        [[ -f $marker && ! -L $target ]] && cmp -s "$target" "$source" ||
            fail "Refusing to replace or remove unrelated or modified file: $target"
    fi
}
check_file "$entry" tools/deck/umbriel-deck.desktop
check_file "$dropin" tools/deck/override.conf
