# Deploy Umbriel system-wide on Arch Linux

Run these commands from the repository root to make your checkout available to all users in GDM. Build as your regular user and use `sudo` only for installation or removal. See [build prerequisites](docs/user/building.md).

Choose **debug** for troubleshooting or **release** for daily use. Both install to the same paths under `/usr`, so the last build installed replaces the previous one. These manual installs aren't tracked by pacman. Don't install over a distribution package.

## Debug

For an existing `build-debug` directory, set the system-wide prefix once:

```sh
meson configure build-debug --prefix=/usr -Dinit=systemd
```

If `build-debug` doesn't exist, use this instead:

```sh
meson setup build-debug --buildtype=debug --prefix=/usr -Dinit=systemd
```

Build and deploy, repeating these two commands after source changes:

```sh
meson compile -C build-debug
sudo meson install -C build-debug --no-rebuild
```

## Release

Configure once:

```sh
meson setup build-release --buildtype=release --prefix=/usr -Dinit=systemd
```

If `build-release` already exists, use `meson configure build-release --prefix=/usr -Dinit=systemd` instead.

Build and deploy, repeating these two commands after source changes:

```sh
meson compile -C build-release
sudo meson install -C build-release --no-rebuild
```

## Start the session

Meson installs `/usr/share/wayland-sessions/umbriel.desktop` for GDM and `/usr/bin/start-umbriel` to launch the session. No manual registration is needed.

Log out, select your account in GDM, open the gear menu, choose **Umbriel**, and sign in. After an update, log out and back in to run the new build. Each user can customize `~/.config/umbriel/config.toml` independently.

## Uninstall

Sign out of Umbriel first. Keep the build directory until removal and use **only** the command for the last build installed:

```sh
sudo ninja -C build-debug uninstall  # Debug
just uninstall                       # Release only
```

## Proposed `just` shortcuts

The current `justfile` already provides `just uninstall` for release builds. The other shortcuts below are proposals, not yet implemented:

| Command | Intended behavior |
| --- | --- |
| `just deploy` | Build and install release system-wide (default). |
| `just deploy release` | Same as `just deploy`. |
| `just deploy debug` | Build and install debug system-wide. |
| `just uninstall` | Remove the release installation (existing recipe). |
| `just uninstall debug` | Remove the debug installation. |

## Proposed Arch Linux package (`PKGBUILD`)

For ongoing deployments, consider adding a local `PKGBUILD` for this fork. It would build the selected debug or release variant and stage the same files, including the GDM session entry, in an Arch package. Pacman could then track installed files, handle upgrades and removal, and install the package on other compatible Arch machines.

Once the `PKGBUILD` exists, uninstall any manual deployment above before switching to package management. Run `makepkg -si` as your regular user to build and install the package. For subsequent updates, bump the package version or `pkgrel` and rerun `makepkg -si`. Use `sudo pacman -R <package-name>` to uninstall it instead of `just uninstall`.
