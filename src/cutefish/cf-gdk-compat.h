/* cf-gdk-compat.h
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * GdkSurface is the newer name for GDK's window, and GTK renamed the accessors
 * along with it.  Meson probes the symbols this build actually exports and
 * defines the CF_HAVE_* macros, so the same source covers a Trixie GTK4 and a
 * newer one.
 */

#pragma once

#include <gtk/gtk.h>

#if CF_HAVE_GTK_NATIVE_GET_SURFACE
#define CF_WIDGET_SURFACE(widget) gtk_native_get_surface (GTK_NATIVE (widget))
#else
#define CF_WIDGET_SURFACE(widget) gtk_widget_get_window (GTK_WIDGET (widget))
#endif

#if CF_HAVE_WAYLAND_SURFACE_GET_WL_SURFACE
#define CF_SURFACE_WL_SURFACE(surface) gdk_wayland_surface_get_wl_surface (surface)
#else
#define CF_SURFACE_WL_SURFACE(surface) gdk_wayland_window_get_wl_surface (surface)
#endif

#if CF_HAVE_X11_SURFACE_GET_XID
#define CF_SURFACE_XID(surface) gdk_x11_surface_get_xid (surface)
#else
#define CF_SURFACE_XID(surface) gdk_x11_window_get_xid (surface)
#endif

#if CF_HAVE_FORCE_NEXT_COMMIT
#if CF_HAVE_WAYLAND_SURFACE_GET_WL_SURFACE
#define CF_SURFACE_FORCE_COMMIT(surface) gdk_wayland_surface_force_next_commit (surface)
#else
#define CF_SURFACE_FORCE_COMMIT(surface) gdk_wayland_window_force_next_commit (surface)
#endif
#else
#define CF_SURFACE_FORCE_COMMIT(surface) G_STMT_START { } G_STMT_END
#endif
