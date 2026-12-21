/* cf-theme.c
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include "cf-theme.h"

/* The entry point gnome.compile_resources() generates for c_name 'cf', which
 * holds cutefish.css. */
extern GResource *cf_get_resource (void);

/* cutefish-toolkit/src/ui/theme.cpp: Theme::light() and Theme::dark(). */
static void
set_rgba (GdkRGBA *rgba, guint32 hex, double alpha)
{
	rgba->red   = ((hex >> 16) & 0xff) / 255.0;
	rgba->green = ((hex >> 8) & 0xff) / 255.0;
	rgba->blue  = (hex & 0xff) / 255.0;
	rgba->alpha = alpha;
}

/* The accents, in the order of the setting's index — theme.h's accent
 * namespace, as ui/appearance.cpp's kAccents lists them. */
const char * const cf_theme_accent_names[] = {
	"Nixie Blue", "Sunset Red", "Fern Green", "Iris Purple",
	"Blossom Pink", "Amber Orange", "Slate Grey",
};

const char * const cf_theme_accent_colors[] = {
	"#1A76FF", "#FF5C6D", "#35BF56", "#8266FF",
	"#CA64AC", "#FEA042", "#4F596B",
};

static void
mix_derived (CfTheme *t)
{
	gboolean dark = t->dark;

	/* toolkit_colors.cpp */
	t->separator = t->disabled_text;
	t->separator.alpha = dark ? 0.3 : 0.1;

	t->header_separator = t->text;
	t->header_separator.alpha = dark ? 0.12 : 0.08;

	t->item_pressed = t->text;
	t->item_pressed.alpha = dark ? 0.05 : 0.10;

	/* Inactive windows keep the blur and halve the see-through instead of
	 * going opaque; the active value is what the CSS uses. */
	t->window_translucent = t->background;
	t->window_translucent.alpha = dark ? 0.85 : 0.80;
	if (t->reduce_transparency)
		t->window_translucent.alpha = 1.0;

	t->button_background = t->alternate_background;
	/* mixer[ButtonBackgroundHovered] = dark ? lighter (…, 1.2) : darker (…, 1.1)
	 * mixer[ButtonBackgroundPressed] = dark ? lighter (…, 1.1) : darker (…, 1.2) */
	if (dark) {
		cf_theme_scale (&t->alternate_background, 1.2, TRUE, &t->button_hovered);
		cf_theme_scale (&t->alternate_background, 1.1, TRUE, &t->button_pressed);
	} else {
		cf_theme_scale (&t->alternate_background, 1.1, FALSE, &t->button_hovered);
		cf_theme_scale (&t->alternate_background, 1.2, FALSE, &t->button_pressed);
	}

	t->focus_ring = t->highlight;
	t->focus_ring.alpha = 0.5;

	set_rgba (&t->destructive, dark ? 0xFF453A : 0xD92D20, 1.0);

	/* Cards sit on the window background as the toolkit's second layer. */
	t->card_background = t->second_background;
	t->card_border = t->separator;
	t->card_border.alpha = dark ? 0.5 : 0.6;

	set_rgba (&t->shadow, 0x000000, dark ? 0.45 : 0.12);
}

void
cf_theme_remix (CfTheme *t)
{
	mix_derived (t);
}

void
cf_theme_light (CfTheme *t)
{
	memset (t, 0, sizeof (*t));
	t->dark = FALSE;
	set_rgba (&t->background, 0xF5F6FA, 1.0);
	set_rgba (&t->second_background, 0xFFFFFF, 1.0);
	set_rgba (&t->alternate_background, 0xF2F4F5, 1.0);
	set_rgba (&t->text, 0x323238, 1.0);
	set_rgba (&t->disabled_text, 0x64646E, 1.0);
	set_rgba (&t->highlight, 0x35BF56, 1.0);
	set_rgba (&t->highlighted_text, 0xFFFFFF, 1.0);
	t->continuous_corners = TRUE;
	t->reduce_transparency = FALSE;
	t->colored_window_controls = FALSE;
	mix_derived (t);
}

void
cf_theme_dark (CfTheme *t)
{
	memset (t, 0, sizeof (*t));
	t->dark = TRUE;
	set_rgba (&t->background, 0x1C1C1D, 1.0);
	set_rgba (&t->second_background, 0x2C2C2D, 1.0);
	set_rgba (&t->alternate_background, 0x3C3C3D, 1.0);
	set_rgba (&t->text, 0xFFFFFF, 1.0);
	set_rgba (&t->disabled_text, 0x888888, 1.0);
	set_rgba (&t->highlight, 0x35BF56, 1.0);
	set_rgba (&t->highlighted_text, 0xFFFFFF, 1.0);
	t->continuous_corners = TRUE;
	t->reduce_transparency = FALSE;
	t->colored_window_controls = FALSE;
	mix_derived (t);
}

void
cf_theme_set_accent (CfTheme *t, gint index)
{
	if (index < 0 || index >= CF_ACCENT_COUNT)
		return;
	gdk_rgba_parse (&t->highlight, cf_theme_accent_colors[index]);
	t->focus_ring = t->highlight;
	t->focus_ring.alpha = 0.5;
}

/* ColorMixer's lighter() and darker() work on the colour's lightness; the
 * factor is how far it moves. */
static double
hue_channel (double p, double q, double t)
{
	if (t < 0.0)
		t += 1.0;
	if (t > 1.0)
		t -= 1.0;
	if (t < 1.0 / 6.0)
		return p + (q - p) * 6.0 * t;
	if (t < 1.0 / 2.0)
		return q;
	if (t < 2.0 / 3.0)
		return p + (q - p) * 6.0 * (2.0 / 3.0 - t);
	return p;
}

void
cf_theme_scale (const GdkRGBA *in, double factor, gboolean lighter, GdkRGBA *out)
{
	double min = fmin (fmin (in->red, in->green), in->blue);
	double max = fmax (fmax (in->red, in->green), in->blue);
	double delta = max - min;
	double l = (min + max) / 2.0;
	double s, h, q, p;

	*out = *in;
	if (delta < 1e-6)
		return;

	s = l > 0.5 ? delta / (2.0 - max - min) : delta / (max + min);
	if (max == in->red)
		h = (in->green - in->blue) / delta + (in->green < in->blue ? 6.0 : 0.0);
	else if (max == in->green)
		h = (in->blue - in->red) / delta + 2.0;
	else
		h = (in->red - in->green) / delta + 4.0;
	h /= 6.0;

	l = fmin (fmax (lighter ? l * factor : l / factor, 0.0), 1.0);

	q = l < 0.5 ? l * (1.0 + s) : l + s - l * s;
	p = 2.0 * l - q;

	out->red   = hue_channel (p, q, h + 1.0 / 3.0);
	out->green = hue_channel (p, q, h);
	out->blue  = hue_channel (p, q, h - 1.0 / 3.0);
	out->alpha = in->alpha;
}

static void
append_color_a (GString *s, const char *name, const GdkRGBA *c, double alpha)
{
	g_string_append_printf (s,
				"@define-color %s rgba(%d, %d, %d, %.3f);\n",
				name,
				(int) round (c->red * 255.0),
				(int) round (c->green * 255.0),
				(int) round (c->blue * 255.0),
				alpha);
}

static void
append_color (GString *s, const char *name, const GdkRGBA *c)
{
	append_color_a (s, name, c, c->alpha);
}

char *
cf_theme_build_css (const CfTheme *t)
{
	GString *s = g_string_new (NULL);
	GdkRGBA amber;

	/* The warning banner is the toolkit's Amber over the window colour. */
	set_rgba (&amber, 0xF4B63F, 0.18);

	/* The palette.  The structural rules in cutefish.css name only these. */
	append_color (s, "cf_window",        &t->window_translucent);
	append_color (s, "cf_background",    &t->background);
	append_color (s, "cf_surface",       &t->second_background);
	append_color (s, "cf_card",          &t->card_background);
	append_color (s, "cf_card_border",   &t->card_border);
	append_color (s, "cf_control",       &t->button_background);
	append_color (s, "cf_control_hover", &t->button_hovered);
	append_color (s, "cf_control_press", &t->button_pressed);
	append_color (s, "cf_alt",           &t->alternate_background);
	append_color (s, "cf_text",          &t->text);
	append_color (s, "cf_text_dim",      &t->disabled_text);
	append_color (s, "cf_accent",        &t->highlight);
	append_color (s, "cf_on_accent",     &t->highlighted_text);
	append_color (s, "cf_separator",     &t->separator);
	append_color (s, "cf_focus",         &t->focus_ring);
	append_color (s, "cf_destructive",   &t->destructive);
	append_color (s, "cf_shadow",        &t->shadow);

	/* Translucent tints.  GTK 4 dropped the alpha() CSS function, so every
	 * see-through variant of a palette colour is spelled out here instead of
	 * in the stylesheet, and follows dark mode and the accent for free. */
	append_color_a (s, "cf_accent_hover",  &t->highlight, 0.85);
	append_color_a (s, "cf_accent_press",  &t->highlight, 0.75);
	append_color_a (s, "cf_accent_select", &t->highlight, 0.14);
	append_color_a (s, "cf_row_active",    &t->text,      0.10);
	append_color_a (s, "cf_warning_bg",    &amber,        0.18);
	append_color_a (s, "cf_error_bg",      &t->destructive, 0.16);

	/* libadwaita paints the parts of a window this stylesheet does not reach —
	 * the view switcher's indicator and its counter, a selected row, a link —
	 * from its own named colours.  Handing it the Cutefish palette under those
	 * names is what keeps them from staying GNOME blue. */
	append_color (s, "accent_bg_color",    &t->highlight);
	append_color (s, "accent_fg_color",    &t->highlighted_text);
	append_color (s, "accent_color",       &t->highlight);
	append_color (s, "window_bg_color",    &t->background);
	append_color (s, "window_fg_color",    &t->text);
	append_color (s, "view_bg_color",      &t->background);
	append_color (s, "view_fg_color",      &t->text);
	append_color (s, "headerbar_bg_color", &t->background);
	append_color (s, "headerbar_fg_color", &t->text);
	append_color (s, "card_bg_color",      &t->second_background);
	append_color (s, "card_fg_color",      &t->text);
	append_color (s, "dialog_bg_color",    &t->second_background);
	append_color (s, "popover_bg_color",   &t->second_background);
	g_string_append (s, "\n");

	g_string_append (s, cf_theme_base_css ());

	return g_string_free (s, FALSE);
}

static GtkCssProvider *provider = NULL;
static gboolean added = FALSE;

void
cf_theme_apply (GdkDisplay *display, const CfTheme *t)
{
	g_autofree char *css = cf_theme_build_css (t);

	if (provider == NULL)
		provider = gtk_css_provider_new ();

	gtk_css_provider_load_from_string (provider, css);

	if (!added) {
		/* USER, not APPLICATION: GTK 4 resolves two providers at the same
		 * priority by registration order rather than by specificity, and
		 * the widgets this fork inherits install their own stylesheet at
		 * APPLICATION priority once a window exists.  The Cutefish tokens
		 * have to win over that, and over nothing else — per-app colours
		 * from AppStream still reach the widgets that set them. */
		gtk_style_context_add_provider_for_display (display,
							    GTK_STYLE_PROVIDER (provider),
							    GTK_STYLE_PROVIDER_PRIORITY_USER);
		added = TRUE;
	}

	/* The dark mode itself is libadwaita's business: AdwStyleManager is told
	 * in cf_appearance(), and writing GtkSettings:gtk-application-prefer-dark-theme
	 * is explicitly rejected by libadwaita. */
}

const char *
cf_theme_base_css (void)
{
	static char *cached = NULL;
	GError *error = NULL;
	GBytes *bytes;

	if (cached != NULL)
		return cached;

	bytes = g_resource_lookup_data (cf_get_resource (),
					"/com/cutefish/Software/cutefish.css",
					G_RESOURCE_LOOKUP_FLAGS_NONE,
					&error);
	if (bytes != NULL) {
		cached = g_strndup (g_bytes_get_data (bytes, NULL), g_bytes_get_size (bytes));
		g_bytes_unref (bytes);
	} else {
		g_warning ("Could not load the Cutefish stylesheet: %s", error->message);
		g_error_free (error);
		cached = g_strdup ("");
	}
	return cached;
}
