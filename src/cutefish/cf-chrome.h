/* cf-chrome.h
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The window integration: the Cutefish stylesheet, the controls at a window's
 * start, the compositor blur, and the live link to org.cutefish.Services.
 */

#pragma once

#include <gtk/gtk.h>

#include "cf-appearance.h"

G_BEGIN_DECLS

/* Reads the session appearance once, installs the stylesheet, and starts
 * following the appearance service.  Call after the display is open. */
void             cf_chrome_startup     (void);

/* Brings one window into the Cutefish look.  Call before it is presented. */
void             cf_chrome_window      (GtkWindow *window);

/* The shared appearance client, created on first use. */
CfAppearance    *cf_chrome_appearance  (void);

/* Whether to let the window manager draw the frame instead of the app. */
gboolean         cf_chrome_ssd         (void);

G_END_DECLS
