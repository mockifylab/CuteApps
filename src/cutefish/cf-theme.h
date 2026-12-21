/* cf-theme.h
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The Cutefish design tokens, taken from cutefish-toolkit's ui/theme.h and
 * ui/toolkit_colors.cpp, and the stylesheet built from them.  Everything the
 * toolkit decides with a number or a colour is a constant here, so that a
 * GTK4 window reads as part of the same desktop as a Qt one.
 */

#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* ui/theme.h: small 8, medium 10, big 12, huge 14, window 14. */
#define CF_RADIUS_SMALL   8
#define CF_RADIUS_MEDIUM  10
#define CF_RADIUS_BIG     12
#define CF_RADIUS_HUGE    14
#define CF_RADIUS_WINDOW  14

/* ui/theme.h: small 6, medium 9, large 12. */
#define CF_SPACING_SMALL   6
#define CF_SPACING_MEDIUM  9
#define CF_SPACING_LARGE   12

/* ui/window_controls.h and .cpp: the controls at a window's start. */
#define CF_CONTROL_SIZE     22
#define CF_CONTROL_SPACING   6
#define CF_CONTROL_DOT_SIZE 14

/* ui/theme.h: accent::blue, the toolkit's own default. */
#define CF_ACCENT_BLUE_HEX   "#1A76FF"
/* accent::green — the colour Cutefish OS ships its apps with, and therefore the
 * fallback when no appearance service is around to say otherwise. */
#define CF_ACCENT_GREEN_HEX  "#35BF56"

typedef struct {
	gboolean  dark;

	/* The appearance's colours, as cutefish::ui::Theme holds them. */
	GdkRGBA   background;             /* light #F5F6FA, dark #1C1C1D */
	GdkRGBA   second_background;      /* light #FFFFFF, dark #2C2C2D */
	GdkRGBA   alternate_background;   /* light #F2F4F5, dark #3C3C3D */
	GdkRGBA   text;                   /* light #323238, dark #FFFFFF */
	GdkRGBA   disabled_text;          /* light #64646E, dark #888888 */
	GdkRGBA   highlight;              /* the accent, blue by default */
	GdkRGBA   highlighted_text;       /* #FFFFFF */

	/* Mixed by toolkit_colors.cpp's recipes. */
	GdkRGBA   separator;
	GdkRGBA   header_separator;
	GdkRGBA   item_pressed;
	GdkRGBA   window_translucent;
	GdkRGBA   button_background;
	GdkRGBA   button_hovered;
	GdkRGBA   button_pressed;
	GdkRGBA   focus_ring;
	GdkRGBA   destructive;
	GdkRGBA   card_background;
	GdkRGBA   card_border;
	GdkRGBA   shadow;

	gboolean  continuous_corners;
	gboolean  reduce_transparency;
	gboolean  colored_window_controls;
} CfTheme;

/* The accents, in the order org.cutefish.Services.Appearance indexes them. */
extern const char * const cf_theme_accent_names[];
extern const char * const cf_theme_accent_colors[];
#define CF_ACCENT_COUNT 7

void       cf_theme_light   (CfTheme *theme);
void       cf_theme_dark    (CfTheme *theme);
/* Re-runs the toolkit's colour mixing after a flag such as
 * reduce_transparency changed; theme.h's values themselves are untouched. */
void       cf_theme_remix   (CfTheme *theme);
/* Applies the accent at `index` in the table above, or leaves it untouched. */
void       cf_theme_set_accent (CfTheme *theme, gint index);
/* Mixes a colour the way ColorMixer's lighter() and darker() do. */
void       cf_theme_scale   (const GdkRGBA *in, double factor, gboolean lighter, GdkRGBA *out);

/* Installs `theme`'s stylesheet on `display`; the same provider is replaced
 * on every call, so a live accent or mode change needs no restart. */
void       cf_theme_apply   (GdkDisplay *display, const CfTheme *theme);
/* The CSS text, for tests and for --dump-css. */
char      *cf_theme_build_css (const CfTheme *theme);
/* The structural stylesheet shipped in the resource. */
const char *cf_theme_base_css (void);

G_END_DECLS
