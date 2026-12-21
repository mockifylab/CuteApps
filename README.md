# CuteApps

**The native application store for Cutefish OS.**

![Build](https://github.com/mockifylab/CuteApps/actions/workflows/build.yml/badge.svg)
[![Release](https://img.shields.io/github/v/release/mockifylab/CuteApps?label=release)](https://github.com/mockifylab/CuteApps/releases/latest)
[![License](https://img.shields.io/badge/license-GPL--2.0--or--later-blue.svg)](COPYING)

CuteApps is a fork of [GNOME Software](https://gitlab.gnome.org/GNOME/gnome-software)
48.3 — the version Debian 13 (Trixie) ships — restyled and rebranded so that it
belongs in a Cutefish desktop. The whole catalogue engine is upstream's: APT
packages through PackageKit, Flatpak apps from Flathub, firmware through fwupd,
offline updates, categories and search. The GNOME review provider and the
distribution-upgrade banner are dropped. What is different is the shell around
it:

| | |
|---|---|
| **Identity** | `cuteapps` binary, `com.cutefish.CuteApps` application id, `Name=CuteApps` desktop entry and window title |
| **Look** | Cutefish design tokens: 14px window and card radii, 8/10/12px inner radii, 6/9/12px spacing, pill buttons, translucent glass surfaces |
| **Shell** | a Library sidebar on the left — the current page filled with the desktop accent — a centred bold pane title, a pill search field and flat rounded cards, the way Files, Calendar and Disk Utility lay themselves out |
| **Window controls** | 26px circular controls with their glyph (close `✕`, minimise `−`, maximise `▢`) at the window's start, 6px apart; with coloured controls enabled they become 14px dots (`#EE5A6A`, `#F4B63F`, `#3CC68A`) and the glyph returns under the pointer |
| **Live theming** | dark mode, accent colour, coloured window controls and transparency followed over D-Bus from `org.cutefish.Services.Appearance` — no restart |
| **Blur** | `cutefish-surface-blur-v1` on Wayland, `_KDE_NET_WM_BLUR_BEHIND_REGION` with rounded corners on X11 |
| **Package** | `cuteapps_1.1.0-1_amd64.deb` for Debian 13 / Cutefish OS, replacing `gnome-software` |

## Screenshots

Light and dark, both captured from the packaged build. The second frame is the
same running window after `org.cutefish.Services.Appearance` switched to dark
mode with the Fern Green accent — no restart.

| Light | Dark (live switch) |
|---|---|
| ![CuteApps in light mode](docs/screenshots/cuteapps-light.png) | ![CuteApps in dark mode](docs/screenshots/cuteapps-dark.png) |

Under 700px the sidebar folds into a bottom switcher, so the store stays usable
in a narrow window or on a small screen.

| Updates | Narrow window |
|---|---|
| ![CuteApps updates page](docs/screenshots/cuteapps-updates.png) | ![CuteApps in a narrow window](docs/screenshots/cuteapps-narrow.png) |

## Contents

- [Install](#install)
- [Enable Flathub](#enable-flathub)
- [Building from source](#building-from-source)
- [Packaging](#packaging)
- [Testing](#testing)
- [How the Cutefish integration works](#how-the-cutefish-integration-works)
- [What is renamed and what is not](#what-is-renamed-and-what-is-not)
- [Repository layout](#repository-layout)
- [Continuous integration and releases](#continuous-integration-and-releases)
- [Upstream and license](#upstream-and-license)

## Install

Grab `cuteapps_1.1.0-1_amd64.deb` from the
[latest release](https://github.com/mockifylab/CuteApps/releases) and install it
with apt, which resolves the dependencies for you:

```bash
sudo apt install ./cuteapps_1.1.0-1_amd64.deb
```

The package `Conflicts`/`Replaces`/`Breaks` `gnome-software` and the earlier
`cutefish-software`, and `Provides` both, so it drops in as a replacement and
keeps metapackages that depend on the store satisfied. Launch it from the
Cutefish launcher, or:

```bash
cuteapps
```

Requirements: Debian 13 (Trixie) or a derivative, GTK 4.18 / libadwaita 1.7 or
newer. Updates and installs need `packagekit`; firmware updates need the
`fwupd` daemon; both are pulled in automatically.

## Enable Flathub

The Flatpak backend is compiled in. Add the remote once and the store shows
Flathub apps alongside system packages:

```bash
flatpak remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
```

## Building from source

On Debian 13 (Trixie) or Cutefish OS:

```bash
sudo apt update
sudo apt install build-essential meson ninja-build pkg-config gettext dpkg-dev \
  gtk-doc-tools docbook-xml docbook-xsl xsltproc itstool libxml2-utils \
  desktop-file-utils shared-mime-info iso-codes appstream \
  libgtk-4-dev libadwaita-1-dev libglib2.0-dev libxmlb-dev libappstream-dev \
  libjson-glib-dev libsoup-3.0-dev libpackagekit-glib2-dev libflatpak-dev \
  libfwupd-dev libjcat-dev libpolkit-gobject-1-dev libpolkit-agent-1-dev \
  libostree-dev libmalcontent-0-dev libgudev-1.0-dev libgdk-pixbuf-2.0-dev \
  libsecret-1-dev libwayland-dev wayland-protocols libx11-dev \
  libxkbcommon-dev gsettings-desktop-schemas-dev uuid-dev
```

Then configure, compile and run from the build directory:

```bash
meson setup -Dpackagekit=true -Dflatpak=true -Dfwupd=true -Dtests=false _build
ninja -C _build
sudo ninja -C _build install     # installs /usr/bin/cuteapps with prefix=/usr
```

Useful options: `-Dsnap=true`, `-Dostree=true`, `-Dman=true`. The Cutefish
integration itself is always on (`ENABLE_CUTEFISH`); it degrades gracefully on
a machine without the Cutefish compositor or appearance service.

## Packaging

`packaging/build-deb.sh` produces the installable Debian package — it configures
with `prefix=/usr`, installs into a temporary staging directory, resolves the
shared-library dependencies with `dpkg-shlibdeps`, and builds the `.deb` with
`dpkg-deb`:

```bash
./packaging/build-deb.sh -o artifacts          # artifacts/cuteapps_1.1.0-1_amd64.deb
./packaging/build-deb.sh -o artifacts -r 2     # custom Debian revision
```

The package metadata lives in `packaging/deb/` (`control.in`, `postinst`,
`postrm`). The maintainer scripts refresh the GSettings schema, icon and desktop
databases.

## Testing

`packaging/smoke-test.sh` starts Xvfb, a session bus and (if possible) a system
bus, launches the installed binary, captures every diagnostic, and reports the
blur region and window name it set on the X11 window:

```bash
sudo apt install xvfb xauth x11-utils imagemagick dbus
./packaging/smoke-test.sh cuteapps screenshot.png
```

It exits non-zero if the app emits a single `WARNING`, `CRITICAL`,
`parser error`, `Gtk-Message` or `ERROR` line, which is how CI keeps the CSS and
the widget tree clean. Expected output on a passing run:

```
window 0x200004: _KDE_NET_WM_BLUR_BEHIND_REGION = 5, 5, 1190, 790, 14, 14, 14, 14
window 0x200004: _NET_WM_NAME = "CuteApps"
== 0 diagnostic line(s) ==
```

## How the Cutefish integration works

Everything store-specific lives in `src/cutefish/`, four small units:

**`cf-theme`** builds the stylesheet at runtime from the design tokens and loads
it as an application-wide `GtkCssProvider`. Colours are derived with `mix()` and
`rgba()` rather than `alpha()` because GTK 4.18 rejects the latter, and paddings
are physical (`padding-left`) for the same reason.

**`cf-appearance`** owns a `GDBusProxy` on:

```
service      org.cutefish.Services
path         /org/cutefish/Services/Appearance
interface    org.cutefish.Services.Appearance
properties   isDarkMode, darkModeSchedule, accentColor (index), continuousCorners,
             reduceTransparency, coloredWindowControls, systemFont,
             systemFontPointSize, systemFixedFont, iconTheme
```

The properties are read once at startup and then followed through
`g-properties-changed`, so switching to dark mode or picking a new accent in
Cutefish settings repaints an open CuteApps window immediately. The seven
Cutefish accents are `#1A76FF #FF5C6D #35BF56 #8266FF #CA64AC #FEA042 #4F596B`.
When the service is absent the built-in light theme and blue accent are used.

**`cf-chrome`** applies the Cutefish window chrome: the headerbar styling, the
26px circular window controls (14px dots when coloured controls are on), and — if you prefer the window
manager to draw the decorations — server-side decorations via
`CUTEFISH_SOFTWARE_SSD=1`.

**`cf-blur`** asks the compositor to blur behind the window. On Wayland it binds
the `cutefish-surface-blur-v1` global and sends the window rectangle with its
corner radii as surface state. On X11 it writes
`_KDE_NET_WM_BLUR_BEHIND_REGION` (the KWin hint) as eight CARD32s — x, y, width,
height and the four corner radii. GTK 4 has no resize signal on `GtkWindow`, so
the rectangle is recomputed from `GdkSurface::layout` and retried until the
window has an allocation.

GNOME-only noise that makes no sense on Cutefish OS is compiled out under
`ENABLE_CUTEFISH`: the ODRS review provider and the distribution-upgrade banner.

## What is renamed and what is not

Renamed: application id, D-Bus name, desktop entry, autostart entry, search
provider, AppStream component, icon, binary, restarter helper, man page and
Debian package.

Deliberately **not** renamed:

- the GSettings schema `org.gnome.software`, so existing settings survive;
- the resource prefix `/org/gnome/Software`, so the compiled gresource and every
  plugin keep working;
- the private library directory `$libdir/gnome-software` and the plugin API
  (`plugins-22`), because the plugin ABI is upstream's;
- the `gnome-software-cmd` developer helper.

That is why the package conflicts with and replaces `gnome-software` instead of
coexisting with it.

## Repository layout

```
src/cutefish/            the Cutefish layer (cf-theme, cf-appearance, cf-chrome, cf-blur)
src/cutefish/cutefish.css  base stylesheet merged with the generated tokens
protocols/               cutefish-surface-blur-v1.xml (Wayland blur protocol)
data/                    desktop entry, autostart, icons, AppStream metainfo
packaging/               build-deb.sh, smoke-test.sh, deb control templates
lib/, plugins/           upstream GNOME Software engine (PackageKit, Flatpak, fwupd, …)
```

## Continuous integration and releases

[`.github/workflows/build.yml`](.github/workflows/build.yml) runs in a
`debian:13` container on every push, pull request and manual dispatch: install
dependencies → `packaging/build-deb.sh` → install the resulting `.deb` →
`packaging/smoke-test.sh` → upload the package as a workflow artifact.

Pushing a `v*` tag additionally runs the `release` job, which opens (or reuses)
the GitHub Release for that tag and attaches `cuteapps_<version>_amd64.deb` as a
downloadable asset:

```bash
git tag -a v1.1.0 -m "CuteApps 1.1.0"
git push origin v1.1.0
```

## Upstream and license

CuteApps is a derivative of **GNOME Software 48.3**
(<https://gitlab.gnome.org/GNOME/gnome-software>), licensed under the
**GPL-2.0-or-later** — see [`COPYING`](COPYING). Upstream's description still
explains the engine this store runs on:

> [Software](https://apps.gnome.org/Software) allows users to easily find,
> discover and install apps. It also keeps their OS, apps and devices up to date
> without them having to think about it, and gives them confidence that their
> system is up to date.

Design tokens, the appearance D-Bus interface and the compositor blur protocol
come from the [Cutefish OS](https://cutefishos.com) projects
(`cutefish-toolkit`, `cutefish-compositor`, `cutefish-icons`).

The upstream `NEWS`, `doc/` and `help/` trees are kept as they arrived, so the
history of the underlying application stays available.
