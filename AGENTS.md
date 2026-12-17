# Umbriel — custom branch

Read [Custom maintenance](docs/design/custom-maintenance.md) before changing custom features or syncing upstream. Update its ownership notes and regression checks when adding a feature. Keep prototype proposals separate from implemented behavior.

## Before changing Deck

- Read [Deck maintenance](docs/design/deck-maintenance.md) for code ownership, upstream synchronization and regression checks. See [the user guide](docs/user/layout-deck.md) for current behavior and configuration.
- Before starting a phase, review the [Deck layout plan](docs/design/deck-layout-plan.md). Follow the user's requested scope; don't implement later phases automatically.

## Keep upstream changes easy to integrate

- Work on `deck-layout`, not `main`. Ask before switching branches or integrating upstream changes.
- Keep tile geometry in `src/layout/deck.h`, selector behavior in `src/overview/deck.cpp`, icon resolution in `src/overview/deck_icons.cpp`, and switching animations in `src/workspace/deck_motion.cpp`.
- Keep changes to shared files small. Reuse scrolling's ordered columns, spread's live previews and the compositor's animation lifecycle. Don't copy upstream implementations or refactor unrelated code.
- Preserve other layouts and global overviews. Focus, search and grouping must never reorder Deck tiles. Only explicit reordering actions should change the relative order of existing tiles.

## Keep development documentation isolated

- Preserve existing documentation changes. During development, keep new notes brief and developer-oriented. Record phase progress and configuration changes in the Deck plan, and ownership decisions and regression checks in the Deck maintenance note.
- Avoid expanding user guides, shared READMEs, reference pages or example configurations unless technically necessary or explicitly requested. Defer the project-wide documentation review to Phase 6, when Deck is approved for release.

## Verify changes

- After Deck code changes or upstream integration, run the [regression checks](docs/design/deck-maintenance.md#regression-checks). Report any checks you couldn't run. A clean Git merge alone does not establish compatibility.
