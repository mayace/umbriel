# Run Deck alongside Arch's Umbriel package

These scripts add **Umbriel Deck** to the login screen without replacing the official **Umbriel** session or editing package-owned files. Both sessions use the same systemd user service, so run only one at a time. The login entry is visible system-wide, but only the installing user has the Deck override.

## Install or update

Requirements: the official Arch `umbriel` package, a running systemd user manager, `sudo`, and the [build dependencies](../../docs/user/building.md). Keep a fallback session or TTY available for the first login.

From the repository root, run as your regular login user, **not** with `sudo`:

```sh
./tools/deck/install.sh
```

The script builds a release in `build-deck/`, stages the Meson installation, then uses `sudo` to deploy the binary, data and launchers under `/opt/umbriel-deck/` and the login entry under `/usr/share/wayland-sessions/`. It installs a per-user service override and reloads systemd without restarting your session. Run the same command after changing Deck, then log out and select **Umbriel Deck**.

## Configuration

Both files live in `${XDG_CONFIG_HOME:-$HOME/.config}/umbriel/`:

| Login entry | Executable | Configuration |
| --- | --- | --- |
| Umbriel | `/usr/bin/umbriel` | `config.toml` |
| Umbriel Deck | `/opt/umbriel-deck/bin/umbriel` | `deck.toml` |

If your current `config.toml` uses Deck, preserve it as `deck.toml` first, then remove unsupported settings from `config.toml`. The installer validates both configurations and leaves existing files and symlinks intact. It does not create backups.

If `deck.toml` is missing, the installer creates it with `mode = "deck"` under `[layout]` and includes `config.toml` if present. An existing standalone `deck.toml` stays independent.

## Verify the session

The user drop-in `systemd/user/umbriel.service.d/90-umbriel-deck.conf` routes startup through `umbriel-selector`. Only a live Deck launcher selects the custom binary. Otherwise the selector starts the official binary.

After login, check the running executable and arguments:

```sh
pid=$(systemctl --user show umbriel.service -p MainPID --value)
ps -p "$pid" -o args=
```

Deck should show `/opt/umbriel-deck/bin/umbriel -c …/umbriel/deck.toml`. Log out and select **Umbriel** to verify it returns to `/usr/bin/umbriel`.

If startup fails, inspect `systemctl --user cat umbriel.service` and `journalctl --user -b -u umbriel.service` from another session. After Arch upgrades, check that the packaged launcher still imports the login environment before starting the service.

## Uninstall

Log out of both Umbriel sessions. From another desktop or TTY, run as the installing user from the repository root:

```sh
./tools/deck/uninstall.sh
```

This removes the Deck login entry, service override and deployed Deck files. It keeps both configurations, the local build directory and the official Arch package.
