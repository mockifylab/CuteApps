/* cf-chrome.c
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "config.h"

#include <stdlib.h>
#include <string.h>

#include <adwaita.h>

#include "cf-blur.h"
#include "cf-chrome.h"
#include "cf-theme.h"

static CfAppearance *appearance;
static GPtrArray *windows;

static gboolean
use_ssd_from_environment (void)
{
	const char *value = g_getenv ("CUTEFISH_SOFTWARE_SSD");

	return value != NULL && strcmp (value, "0") != 0 && strcmp (value, "false") != 0;
}

static gboolean ssd;

gboolean
cf_chrome_ssd (void)
{
	return ssd;
}

CfAppearance *
cf_chrome_appearance (void)
{
	if (appearance == NULL)
		appearance = cf_appearance_new ();
	return appearance;
}

/* A GtkBox hands its children the full height, which would stretch a 22 px window
 * control into a plate as tall as the headerbar; the toolkit draws fixed squares.
 * The controls live inside the header bar's internals, so walk down to them. */
static void
center_window_controls (GtkWidget *widget)
{
	const char *name = gtk_widget_class_get_css_name (GTK_WIDGET_GET_CLASS (widget));

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS

	if (g_strcmp0 (name, "windowcontrols") == 0) {
		for (GtkWidget *child = gtk_widget_get_first_child (widget);
		     child != NULL;
		     child = gtk_widget_get_next_sibling (child)) {
			if (GTK_IS_BUTTON (child))
				gtk_widget_set_valign (child, GTK_ALIGN_CENTER);
		}
		return;
	}

	for (GtkWidget *child = gtk_widget_get_first_child (widget);
	     child != NULL;
	     child = gtk_widget_get_next_sibling (child))
		center_window_controls (child);

	G_GNUC_END_IGNORE_DEPRECATIONS
}

static void
apply_font (void)
{
	const char *family;
	double point;
	g_autofree char *font = NULL;

	family = cf_appearance_get_font_family (appearance);
	point = cf_appearance_get_font_point_size (appearance);
	if (family == NULL || point <= 0.0)
		return;

	/* Theme::fontPointSize is in points, which is what gtk-font-name wants. */
	font = g_strdup_printf ("%s %g", family, point);
	g_object_set (gtk_settings_get_default (), "gtk-font-name", font, NULL);
}

static void
apply_chrome (void)
{
	CfTheme theme;
	GdkDisplay *display = gdk_display_get_default ();

	if (display == NULL)
		return;

	cf_appearance_fill_theme (appearance, &theme);

	if (cf_appearance_is_live (appearance)) {
		adw_style_manager_set_color_scheme (adw_style_manager_get_default (),
						    theme.dark ? ADW_COLOR_SCHEME_FORCE_DARK
							       : ADW_COLOR_SCHEME_FORCE_LIGHT);
	} else {
		/* Off the Cutefish session: let the desktop decide. */
		adw_style_manager_set_color_scheme (adw_style_manager_get_default (),
						    ADW_COLOR_SCHEME_DEFAULT);
	}

	cf_theme_apply (display, &theme);
	apply_font ();

	/* The toolkit draws its controls at a window's start; the layout string
	 * with nothing after the colon asks GTK for the same side. */
	g_object_set (gtk_settings_get_default (),
		      "gtk-decoration-layout",
		      ssd ? "" : "close,minimize,maximize:",
		      NULL);

	if (windows == NULL)
		return;

	for (guint i = 0; i < windows->len; i++) {
		GtkWindow *window = g_ptr_array_index (windows, i);

		if (theme.colored_window_controls)
			gtk_widget_add_css_class (GTK_WIDGET (window), "cf-colored-controls");
		else
			gtk_widget_remove_css_class (GTK_WIDGET (window), "cf-colored-controls");
		if (theme.continuous_corners)
			gtk_widget_add_css_class (GTK_WIDGET (window), "cf-continuous-corners");
		else
			gtk_widget_remove_css_class (GTK_WIDGET (window), "cf-continuous-corners");

		/* Translucency needs a compositor: without one the alpha fill would
		 * smear whatever the window manager left behind, so the window keeps
		 * the same opaque colour the toolkit falls back to for
		 * reduce-transparency. */
		if (gdk_display_is_composited (display))
			gtk_widget_remove_css_class (GTK_WIDGET (window), "cf-opaque");
		else
			gtk_widget_add_css_class (GTK_WIDGET (window), "cf-opaque");

		center_window_controls (GTK_WIDGET (window));
		cf_blur_apply (window);
	}
}

static void
on_appearance_changed (CfAppearance *changed, gpointer user_data)
{
	(void) changed;
	(void) user_data;

	apply_chrome ();
}

static void
on_window_map (GtkWindow *window, gpointer user_data)
{
	(void) user_data;

	/* The header bar builds its controls lazily, so this is the first point at
	 * which they exist to be sized. */
	center_window_controls (GTK_WIDGET (window));
	cf_blur_apply (window);
}

static void
on_window_maximized (GObject *object, GParamSpec *pspec, gpointer user_data)
{
	(void) pspec;
	(void) user_data;

	cf_blur_apply (GTK_WINDOW (object));
}

static void
on_window_destroy (GtkWindow *window, gpointer user_data)
{
	guint index = 0;

	(void) user_data;

	cf_blur_clear (window);
	if (windows != NULL && g_ptr_array_find (windows, window, &index))
		g_ptr_array_remove_index (windows, index);
}

void
cf_chrome_startup (void)
{
	ssd = use_ssd_from_environment ();

	cf_chrome_appearance ();
	cf_blur_setup (gdk_display_get_default ());
	cf_appearance_add_changed (appearance, on_appearance_changed, NULL);
	apply_chrome ();
}

void
cf_chrome_window (GtkWindow *window)
{
	g_return_if_fail (GTK_IS_WINDOW (window));

	if (windows == NULL)
		windows = g_ptr_array_new ();

	/* Managed already: the caller ran twice, which is normal when an app
	 * both creates the window and lets GtkApplication adopt it. */
	if (g_ptr_array_find (windows, window, NULL))
		return;

	g_ptr_array_add (windows, window);

	gtk_widget_add_css_class (GTK_WIDGET (window), "cutefish");
	if (ssd) {
		/* The session's window manager frames the window; the app keeps
		 * its headerbar but draws no controls of its own. */
		gtk_window_set_decorated (window, TRUE);
		gtk_widget_add_css_class (GTK_WIDGET (window), "cf-ssd");
	}

	g_signal_connect (window, "map", G_CALLBACK (on_window_map), NULL);
	g_signal_connect (window, "destroy", G_CALLBACK (on_window_destroy), NULL);
	g_signal_connect (window, "notify::is-maximized", G_CALLBACK (on_window_maximized), NULL);

	apply_chrome ();
}
