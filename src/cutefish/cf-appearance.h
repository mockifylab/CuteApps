/* cf-appearance.h
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * A client for org.cutefish.Services.Appearance, the session service that
 * owns dark mode, the accent colour, the fonts and the window controls.
 * Modelled on cutefish-framework's clients/appearance: the values are read
 * with GetAll when the service appears and re-read when any of its
 * *Changed signals arrives, so this window and the rest of the session turn
 * to dark or to a new accent together.
 */

#pragma once

#include <gtk/gtk.h>

#include "cf-theme.h"

G_BEGIN_DECLS

typedef struct _CfAppearance CfAppearance;

/* Called on the main context after any property changed. */
typedef void (*CfAppearanceChanged) (CfAppearance *appearance, gpointer user_data);

CfAppearance    *cf_appearance_new        (void);
void             cf_appearance_unref      (CfAppearance *appearance);

/* Whether org.cutefish.Services owns the session's look right now. */
gboolean         cf_appearance_is_live    (CfAppearance *appearance);

/* Fills `theme`: from the service when it answers, otherwise the toolkit's
 * light palette with the desktop's own dark preference applied. */
void             cf_appearance_fill_theme (CfAppearance *appearance, CfTheme *theme);

gboolean         cf_appearance_get_dark            (CfAppearance *appearance);
gint             cf_appearance_get_accent_index    (CfAppearance *appearance);
gboolean         cf_appearance_get_colored_controls(CfAppearance *appearance);
gboolean         cf_appearance_get_reduce_transparency (CfAppearance *appearance);
gboolean         cf_appearance_get_continuous_corners  (CfAppearance *appearance);
const char      *cf_appearance_get_font_family     (CfAppearance *appearance);
double           cf_appearance_get_font_point_size (CfAppearance *appearance);
const char      *cf_appearance_get_icon_theme      (CfAppearance *appearance);

void             cf_appearance_add_changed (CfAppearance *appearance,
					    CfAppearanceChanged callback,
					    gpointer user_data);

G_END_DECLS
