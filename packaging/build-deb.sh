#!/bin/bash
# Build a ready-to-install cutefish-software .deb for Debian 13 (Trixie).
#
# Run this inside a Trixie chroot or container (see .github/workflows/build.yml);
# it installs nothing on the host — everything goes into a staging directory.
#
#   packaging/build-deb.sh [-o output-dir] [-r debian-revision]
#
# Options:
#   -o DIR   where to write the .deb (default: the source directory)
#   -r REV   Debian revision appended to the upstream version (default: 1cutefish1)
#   -b DIR   existing meson build directory to reuse (default: _debbuild)
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
out="$root"
revision="1cutefish1"
builddir="_debbuild"
jobs="$(nproc 2>/dev/null || echo 2)"

while getopts "o:r:b:h" opt; do
	case "$opt" in
		o) out="$OPTARG" ;;
		r) revision="$OPTARG" ;;
		b) builddir="$OPTARG" ;;
		h) sed -n '2,14p' "$0"; exit 0 ;;
		*) exit 2 ;;
	esac
done

version="$(sed -n "s/^  version : '\([^']*\)',\$/\1/p" "$root/meson.build" | head -1)"
[ -n "$version" ] || { echo "could not read the project version" >&2; exit 1; }
pkg_version="$version-$revision"
arch="$(dpkg --print-architecture)"
# The library directory is the multiarch tuple (x86_64-linux-gnu), which is not
# the same string as the Debian architecture (amd64).
multiarch="$(dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null || true)"
[ -n "$multiarch" ] || multiarch="$(uname -m)-linux-gnu"
privlib_dir="usr/lib/$multiarch/gnome-software"
stage="$(mktemp -d "${TMPDIR:-/tmp}/cfdeb.XXXXXX")"
trap 'rm -rf "$stage"' EXIT

echo "== configuring $root/$builddir (prefix=/usr)"
meson_options=(--prefix=/usr --bindir=/usr/bin --sbindir=/usr/sbin
	--libexecdir=/usr/libexec --sysconfdir=/etc --localstatedir=/var
	-Dpackagekit=true -Dflatpak=true -Dfwupd=true -Dtests=false)
if [ -f "$root/$builddir/build.ninja" ]; then
	# Reuse the tree, but never silently: force the options this package needs.
	meson configure "$root/$builddir" "${meson_options[@]}"
else
	meson setup "${meson_options[@]}" "$root/$builddir" "$root"
fi
ninja -C "$root/$builddir" -j "$jobs"

echo "== installing into $stage"
DESTDIR="$stage" ninja -C "$root/$builddir" -j "$jobs" install

# The static libraries, development symlink and headers belong to a -dev
# package, which this image does not ship.
rm -rf "$stage/usr/include" "$stage/usr/share/gtk-doc"
find "$stage" -name '*.a' -delete
rm -f "$stage/$privlib_dir/libgnomesoftware.so"
# Meson's gtk-doc helper leaves an empty directory when docs are disabled.
find "$stage" -type d -empty -delete

echo "== resolving shared library dependencies"
command -v dpkg-shlibdeps >/dev/null || {
	echo "dpkg-shlibdeps not found; install dpkg-dev" >&2
	exit 1
}
meta="$(mktemp -d)"
trap 'rm -rf "$stage" "$meta"' EXIT
mkdir -p "$meta/debian"
printf 'Source: cutefish-software\nBinary: cutefish-software\n' > "$meta/debian/control"
binaries="$(find "$stage/usr/bin" "$stage/usr/libexec" "$stage/usr/lib" \
	-type f -perm -u+x ! -name 'libgnomesoftware.so')"
# libgnomesoftware is private to this package, hence --ignore-missing-info.
# Note the attached -l and -T: dpkg-shlibdeps does not take separated values.
shlib_deps="$(cd "$meta" && dpkg-shlibdeps --ignore-missing-info \
	-l"$stage/$privlib_dir" \
	-T"$meta/debian/substvars" $binaries >/dev/null && \
	sed -n 's/^shlibs:Depends=//p' "$meta/debian/substvars")"
[ -n "$shlib_deps" ] || { echo "dpkg-shlibdeps produced no dependency list" >&2; exit 1; }

sed -e "s/@@ARCH@@/$arch/" \
    -e "s/@@VERSION@@/$pkg_version/" \
    -e "s/@@INSTALLED_SIZE@@/$(du -sk --exclude=DEBIAN "$stage" | cut -f1)/" \
    -e "s|\${shlibs:Depends}|$shlib_deps|" \
    -e "s|, \${misc:Depends}||" \
    -e '/^\${/d' \
	"$root/packaging/deb/control.in" > "$root/packaging/deb/control.gen"
control="$root/packaging/deb/control.gen"

mkdir -p "$stage/DEBIAN"
install -m 0644 "$control" "$stage/DEBIAN/control"
install -m 0755 "$root/packaging/deb/postinst" "$stage/DEBIAN/postinst"
install -m 0755 "$root/packaging/deb/postrm" "$stage/DEBIAN/postrm"
printf 'cutefish-software (%s) trixie; urgency=medium\n\n  * Packaged from the upstream tree.\n\n -- Cutefish OS Developers <devel@cutefishos.com>  %s\n' \
	"$pkg_version" "$(date -R)" > "$stage/DEBIAN/changelog"

( cd "$stage" && find . -path ./DEBIAN -prune -o -type f -print0 | \
  xargs -0 md5sum | sed 's|  \./|  |' > DEBIAN/md5sums )

mkdir -p "$out"
deb="$out/cutefish-software_${pkg_version}_${arch}.deb"
dpkg-deb --root-owner-group --build "$stage" "$deb"
rm -f "$control"

echo
echo "== built $deb"
dpkg-deb --info "$deb" | sed -n '1,40p'
