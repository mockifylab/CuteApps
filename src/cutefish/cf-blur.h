/* cf-blur.h
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Compositor background blur for this app's windows.  Wayland windows ask the
 * Cutefish compositor for a rounded blur behind their surface with
 * cutefish-surface-blur-v1, the protocol cutefish-toolkit binds; X11 windows
 * set the _KDE_NET_WM_BLUR_BEHIND_REGION root-of-window property that KWin and
 * the X11 blur helpers read.
 */

#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* Binds the compositor's blur global, if there is one.  Call once, after the
 * display is open. */
void     cf_blur_setup            (GdkDisplay *display);

/* Requests the blur behind `window`, sized to its body and rounded at the
 * Cutefish window radius.  Safe to call on every map or configure. */
void     cf_blur_apply            (GtkWindow *window);

/* Stops blurring `window`. */
void     cf_blur_clear            (GtkWindow *window);

/* Whether anything asked for blur yet: false off the Cutefish session, so the
 * stylesheet can keep an opaque background where blur would only cost. */
gboolean cf_blur_is_active        (void);

/* The rounded corner radius in use, so the CSS and the compositor agree. */
int      cf_blur_window_radius    (GtkWindow *window);

G_END_DECLS
