#!/bin/bash
# Headless launch test for an installed cutefish-software.
#
# Fails if the app emits a single GTK / CSS / libadwaita diagnostic, and reports
# what it asked the compositor to blur.  Meant for a session-less machine: it
# starts its own Xvfb, its own session bus and (if possible) a system bus, which
# PackageKit needs.
#
#   packaging/smoke-test.sh [binary] [screenshot.png]
set -u

bin="${1:-cutefish-software}"
shot="${2:-}"
wait_s="${SMOKE_WAIT:-14}"
log="$(mktemp)"
home="$(mktemp -d)"
trap 'rm -f "$log"; rm -rf "$home"' EXIT

mkdir -p /run/dbus
if [ ! -S /run/dbus/system_bus_socket ]; then
	dbus-daemon --system --fork 2>/dev/null || echo "note: no system bus"
fi

export HOME="$home"
export LANG=C.UTF-8
export LC_ALL=C.UTF-8
export GTK_A11Y=none
export NO_AT_BRIDGE=1
export GDK_BACKEND="${GDK_BACKEND:-x11}"
export G_MESSAGES_DEBUG=all
export XDG_DATA_DIRS="${XDG_DATA_DIRS:-/usr/share}"
export PATH="/usr/bin:/usr/local/bin:$PATH"

xvfb-run -a -s "-screen 0 1440x960x24" dbus-run-session -- bash -c '
	"$1" --verbose >/dev/null 2>"$2" &
	app=$!
	sleep "$3"
	if [ -n "$4" ]; then import -silent -window root "$4"; fi
	for id in $(xwininfo -root -children | grep -oE "0x[0-9a-f]+"); do
		if xprop -id "$id" WM_CLASS 2>/dev/null | grep -q cutefish-software; then
			echo "window $id: $(xprop -id "$id" -notype _KDE_NET_WM_BLUR_BEHIND_REGION 2>&1)"
			echo "window $id: $(xprop -id "$id" -notype _NET_WM_NAME 2>&1)"
		fi
	done
	kill "$app" 2>/dev/null
	wait "$app" 2>/dev/null
' _ "$bin" "$log" "$wait_s" "$shot"

echo "== diagnostics in $log =="
cat "$log"
bad="$(grep -cE 'WARNING|CRITICAL|parser error|Gtk-Message|ERROR' "$log")"
echo "== $bad diagnostic line(s) =="
[ "$bad" -eq 0 ]
