# Changelog

All notable changes to CuteApps are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/); CuteApps versions
itself, while the underlying engine keeps the version of the GNOME Software
release it is forked from.

## v1.1.0 — 2026-12-21

CuteApps now looks like it belongs to Cutefish OS rather than to GNOME. The
store's GNOME-Software shell — the top tab bar, the wide page headers, the
gradient category tiles and the blue accent — is replaced by the layout the
Cutefish applications use.

### Changed

- **Navigation moved into a sidebar.** `GsShell` now wraps its pages in an
  `AdwOverlaySplitView`: a 216–256px Library sidebar carries *Explore*,
  *Installed* and *Updates* as rounded rows, with the update count as a badge on
  the *Updates* row. The current row is filled with the desktop accent and
  white text, exactly like the "Cutefish" row in Disk Utility.
- **Pane titles are centred and bold**, and follow the page: the header title
  reads *Explore*, *Installed* or *Updates* instead of the generic *Software*.
- **Window controls are 26px circles** with their glyph, 6px apart at the
  window's start; the coloured style stays 14px dots and shows the glyph on
  hover.
- **Flat surfaces everywhere.** The category and application tiles lost their
  per-category gradients, the boxed lists lost their shadows, and the search
  field became a centred pill (`entry.cf-search`) that takes the accent as its
  focus ring.
- **Segmented switchers** — the header stack switcher and the bottom view
  switcher — are pills rather than underlined tabs.
- **The accent default is Fern Green** (`#35BF56`), and libadwaita's named
  colours (`accent_bg_color`, `window_bg_color`, `card_bg_color`, …) are
  overridden so no GNOME blue survives in the switcher, badges or selection.
- Below 700px the sidebar folds into the bottom switcher instead of squeezing
  the content, so a narrow window shows full-width cards with nothing clipped.

### Fixed

- An empty pill-shaped band under the header bar: the stylesheet padded the
  `banner` node itself, which painted an unrevealed update banner. Padding now
  applies to `infobar > revealer > box` only.
- A mid-grey content area when no compositor is running. `cf-chrome` adds the
  `cf-opaque` class when `gdk_display_is_composited()` is false, so the window
  draws its own background instead of showing through the translucent surface.

### Verified

Built and installed from `cuteapps_1.1.0-1_amd64.deb` on Debian 13 (GTK 4.18.6,
libadwaita 1.7.6):

- Headless launches report **zero** `WARNING` / `CRITICAL` / CSS parser messages
  on the overview, installed, updates and search pages, at 1440×960 and at
  600×900, in light and in dark mode.
- Sidebar row selection, header title and update badge track page switches made
  through the `com.cutefish.CuteApps set-mode` action.
- `docs/screenshots/` regenerated from the packaged build.

## v1.0.0 — 2026-12-21

First CuteApps release, forked from GNOME Software 48.3 (Debian 13 "Trixie").

### Added

- `src/cutefish/` — the Cutefish integration layer:
  - `cf-theme` generates the stylesheet from the Cutefish design tokens at
    runtime (14px window/card radii, 8/10/12px inner radii, 6/9/12px spacing,
    translucent light and dark surfaces, the seven accents) and loads it as an
    application-wide CSS provider.
  - `cf-appearance` watches `org.cutefish.Services.Appearance` over D-Bus and
    re-themes a running window live: `isDarkMode`, `accentColor`,
    `coloredWindowControls`, `reduceTransparency`, `continuousCorners`,
    `systemFont`.
  - `cf-chrome` draws the Cutefish window chrome — 22px control plates with 14px
    coloured dots (close `#EE5A6A`, minimise `#F4B63F`, maximise `#3CC68A`),
    centred in a flat headerbar — plus optional server-side decorations through
    `CUTEFISH_SOFTWARE_SSD=1`.
  - `cf-blur` requests background blur: the Wayland `cutefish-surface-blur-v1`
    global when a Cutefish compositor is running, otherwise the X11
    `_KDE_NET_WM_BLUR_BEHIND_REGION` hint with the window rectangle and its four
    14px corner radii.
- Glassy `com.cutefish.CuteApps` application icon.
- `packaging/build-deb.sh` builds `cuteapps_<version>-<revision>_amd64.deb` for
  Debian 13 with dependencies resolved through `dpkg-shlibdeps`.
- `packaging/smoke-test.sh` launches the installed binary under Xvfb and fails on
  any GTK, CSS or libadwaita diagnostic.
- `.github/workflows/build.yml` builds and tests on every push, and publishes a
  GitHub Release with the `.deb` attached for every `v*` tag.
- `README.md` and this changelog.

### Changed

- Rebranded from *Software* / *cutefish-software* to **CuteApps**: binary
  `cuteapps`, helper `cuteapps-restarter`, application id and D-Bus name
  `com.cutefish.CuteApps`, desktop entry `Name=CuteApps`, window title
  `CuteApps`, AppStream component, autostart entry, GNOME Shell search provider,
  man page `cuteapps.1` and Debian package `cuteapps`.
- AppStream metadata points at this repository, declares `Cutefish` as the
  desktop it is compulsory for, and keeps an `upstream` URL to GNOME Software.
- The GNOME ODRS review provider and the distribution-upgrade banner are
  compiled out under `ENABLE_CUTEFISH`.

### Kept on purpose

- The GSettings schema id `org.gnome.software`, the resource prefix
  `/org/gnome/Software`, the `$libdir/gnome-software` private library directory
  and the `plugins-22` plugin ABI, so existing settings, translations and every
  upstream plugin continue to work. The package therefore conflicts with and
  replaces `gnome-software` rather than coexisting with it, and provides both
  `gnome-software` and `cutefish-software` so dependent metapackages stay
  satisfied.

### Verified

Built and installed from the package on Debian 13 (GTK 4.18.6, libadwaita
1.7.6, PackageKit 1.3.1, Flatpak 1.16.6, fwupd 2.0.20):

- `ninja` completes with no warnings; `ldd` clean.
- Headless launch reports **zero** `WARNING` / `CRITICAL` / CSS parser messages.
- `_KDE_NET_WM_BLUR_BEHIND_REGION = 5, 5, 1190, 790, 14, 14, 14, 14` on a
  1200×800 window.
- `_NET_WM_NAME = "CuteApps"`.
- Dark mode and accent changes from a live `org.cutefish.Services.Appearance`
  service repaint the running window without a restart.

## 48.3 (base)

The upstream GNOME Software 48.3 release this fork starts from — see
[`NEWS`](NEWS).
