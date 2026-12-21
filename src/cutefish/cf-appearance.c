/* cf-appearance.c
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "config.h"

#include <string.h>

#include <gio/gio.h>

#include "cf-appearance.h"

/* cutefish-framework/clients/appearance/appearance.cpp */
#define APPEARANCE_BUS_NAME	"org.cutefish.Services"
#define APPEARANCE_OBJECT_PATH	"/org/cutefish/Services/Appearance"
#define APPEARANCE_INTERFACE	"org.cutefish.Services.Appearance"

typedef struct {
	CfAppearanceChanged callback;
	gpointer user_data;
} CfAppearanceCallback;

struct _CfAppearance {
	GDBusConnection *connection;
	GHashTable *props;			/* utf8 -> GVariant* (floating sunk) */
	gboolean live;
	guint watch_id;
	guint signal_ids[3];
	guint reload_id;
	GList *callbacks;
};

static gboolean cf_appearance_reload (gpointer user_data);

static const char * const changed_signals[] = {
	"darkModeChanged",
	"darkModeScheduleChanged",
	"continuousCornersChanged",
	"reduceTransparencyChanged",
	"coloredWindowControlsChanged",
	"accentColorChanged",
	"backgroundTypeChanged",
	"backgroundColorChanged",
	"cursorThemeChanged",
	"cursorSizeChanged",
	"iconThemeChanged",
	"systemFontPointSizeChanged",
	"systemFontChanged",
	NULL
};

static void
notify_changed (CfAppearance *self)
{
	for (GList *l = self->callbacks; l != NULL; l = l->next) {
		CfAppearanceCallback *cb = l->data;
		cb->callback (self, cb->user_data);
	}
}

static void
value_set (CfAppearance *self, const char *name, GVariant *value)
{
	g_hash_table_replace (self->props, g_strdup (name), g_variant_ref_sink (value));
}

static GVariant *
value_get (CfAppearance *self, const char *name)
{
	return g_hash_table_lookup (self->props, name);
}

static gboolean
value_bool (CfAppearance *self, const char *name, gboolean fallback)
{
	GVariant *v = value_get (self, name);
	if (v == NULL || !g_variant_is_of_type (v, G_VARIANT_TYPE_BOOLEAN))
		return fallback;
	return g_variant_get_boolean (v);
}

static gint
value_int (CfAppearance *self, const char *name, gint fallback)
{
	GVariant *v = value_get (self, name);
	if (v == NULL || !g_variant_is_of_type (v, G_VARIANT_TYPE_INT32))
		return fallback;
	return g_variant_get_int32 (v);
}

static double
value_double (CfAppearance *self, const char *name, double fallback)
{
	GVariant *v = value_get (self, name);
	if (v == NULL || !g_variant_is_of_type (v, G_VARIANT_TYPE_DOUBLE))
		return fallback;
	return g_variant_get_double (v);
}

static const char *
value_string (CfAppearance *self, const char *name, const char *fallback)
{
	GVariant *v = value_get (self, name);
	if (v == NULL || !g_variant_is_of_type (v, G_VARIANT_TYPE_STRING))
		return fallback;
	return g_variant_get_string (v, NULL);
}

/* a{sv}, as org.freedesktop.DBus.Properties.GetAll returns. */
static void
store_getall (CfAppearance *self, GVariant *reply)
{
	GVariantIter iter;
	const char *key;
	GVariant *value;

	g_variant_iter_init (&iter, reply);
	while (g_variant_iter_loop (&iter, "{sv}", &key, &value))
		value_set (self, key, value);
}

static void
getall_done (GObject *source, GAsyncResult *result, gpointer user_data)
{
	CfAppearance *self = user_data;
	GVariant *reply;
	GError *error = NULL;

	reply = g_dbus_connection_call_finish (G_DBUS_CONNECTION (source), result, &error);
	if (reply == NULL) {
		if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
			g_debug ("Cutefish appearance GetAll failed: %s", error->message);
		g_clear_error (&error);
		return;
	}

	/* Keep what the service no longer reports out of the way: start clean. */
	g_hash_table_remove_all (self->props);
	{
		GVariant *props = g_variant_get_child_value (reply, 0);
		store_getall (self, props);
		g_variant_unref (props);
	}
	g_variant_unref (reply);

	self->live = TRUE;
	notify_changed (self);
}

/* Coalesce the burst of signals a single Settings change causes. */
static gboolean
cf_appearance_reload (gpointer user_data)
{
	CfAppearance *self = user_data;

	self->reload_id = 0;
	if (self->connection == NULL)
		return G_SOURCE_REMOVE;

	g_dbus_connection_call (self->connection,
			       APPEARANCE_BUS_NAME,
			       APPEARANCE_OBJECT_PATH,
			       "org.freedesktop.DBus.Properties",
			       "GetAll",
			       g_variant_new ("(s)", APPEARANCE_INTERFACE),
			       NULL,
			       G_DBUS_CALL_FLAGS_NONE,
			       2000,
			       NULL,
			       getall_done,
			       self);
	return G_SOURCE_REMOVE;
}

static void
schedule_reload (CfAppearance *self)
{
	if (self->reload_id != 0)
		return;
	self->reload_id = g_timeout_add (50, cf_appearance_reload, self);
}

static void
on_appearance_signal (GDBusConnection *connection,
		      const char *sender,
		      const char *object_path,
		      const char *interface_name,
		      const char *member,
		      GVariant *parameters,
		      gpointer user_data)
{
	CfAppearance *self = user_data;

	schedule_reload (self);
}

static void
on_name_appeared (GDBusConnection *connection,
		  const char *name,
		  const char *name_owner,
		  gpointer user_data)
{
	CfAppearance *self = user_data;

	g_set_object (&self->connection, connection);
	self->live = TRUE;
	schedule_reload (self);
}

static void
on_name_vanished (GDBusConnection *connection,
		  const char *name,
		  gpointer user_data)
{
	CfAppearance *self = user_data;

	if (!self->live)
		return;

	self->live = FALSE;
	g_hash_table_remove_all (self->props);
	notify_changed (self);
}

CfAppearance *
cf_appearance_new (void)
{
	CfAppearance *self = g_new0 (CfAppearance, 1);
	GError *error = NULL;

	self->props = g_hash_table_new_full (g_str_hash, g_str_equal,
					     g_free, (GDestroyNotify) g_variant_unref);

	self->connection = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, &error);
	if (self->connection == NULL) {
		g_debug ("No session bus for the Cutefish appearance: %s", error->message);
		g_clear_error (&error);
		return self;
	}

	/* One subscription for the whole interface: the service announces every
	 * property with its own signal, and PropertiesChanged besides. */
	self->signal_ids[0] = g_dbus_connection_signal_subscribe (self->connection,
								  NULL,
								  APPEARANCE_INTERFACE,
								  NULL,
								  APPEARANCE_OBJECT_PATH,
								  NULL,
								  G_DBUS_SIGNAL_FLAGS_NONE,
								  on_appearance_signal,
								  self,
								  NULL);
	self->signal_ids[1] = g_dbus_connection_signal_subscribe (self->connection,
								  NULL,
								  "org.freedesktop.DBus.Properties",
								  "PropertiesChanged",
								  APPEARANCE_OBJECT_PATH,
								  NULL,
								  G_DBUS_SIGNAL_FLAGS_NONE,
								  on_appearance_signal,
								  self,
								  NULL);
	self->watch_id = g_bus_watch_name_on_connection (self->connection,
							 APPEARANCE_BUS_NAME,
							 G_BUS_NAME_WATCHER_FLAGS_NONE,
							 on_name_appeared,
							 on_name_vanished,
							 self,
							 NULL);
	return self;
}

void
cf_appearance_unref (CfAppearance *self)
{
	if (self == NULL)
		return;

	for (guint i = 0; i < G_N_ELEMENTS (self->signal_ids); i++) {
		if (self->signal_ids[i] != 0 && self->connection != NULL)
			g_dbus_connection_signal_unsubscribe (self->connection, self->signal_ids[i]);
	}
	if (self->watch_id != 0)
		g_bus_unwatch_name (self->watch_id);
	if (self->reload_id != 0)
		g_source_remove (self->reload_id);

	g_list_free_full (self->callbacks, g_free);
	g_hash_table_unref (self->props);
	g_clear_object (&self->connection);
	g_free (self);
}

gboolean
cf_appearance_is_live (CfAppearance *self)
{
	return self != NULL && self->live;
}

gint
cf_appearance_get_accent_index (CfAppearance *self)
{
	if (self == NULL || !self->live)
		return -1;
	return value_int (self, "accentColor", 0);
}

gboolean
cf_appearance_get_dark (CfAppearance *self)
{
	if (self == NULL || !self->live)
		return FALSE;
	return value_bool (self, "isDarkMode", FALSE);
}

gboolean
cf_appearance_get_colored_controls (CfAppearance *self)
{
	if (self == NULL || !self->live)
		return FALSE;
	return value_bool (self, "coloredWindowControls", FALSE);
}

gboolean
cf_appearance_get_reduce_transparency (CfAppearance *self)
{
	if (self == NULL || !self->live)
		return FALSE;
	return value_bool (self, "reduceTransparency", FALSE);
}

gboolean
cf_appearance_get_continuous_corners (CfAppearance *self)
{
	if (self == NULL || !self->live)
		return TRUE;
	return value_bool (self, "continuousCorners", TRUE);
}

const char *
cf_appearance_get_font_family (CfAppearance *self)
{
	if (self == NULL || !self->live)
		return NULL;
	return value_string (self, "systemFont", NULL);
}

double
cf_appearance_get_font_point_size (CfAppearance *self)
{
	if (self == NULL || !self->live)
		return 0.0;
	return value_double (self, "systemFontPointSize", 0.0);
}

const char *
cf_appearance_get_icon_theme (CfAppearance *self)
{
	if (self == NULL || !self->live)
		return NULL;
	return value_string (self, "iconTheme", NULL);
}

void
cf_appearance_fill_theme (CfAppearance *self, CfTheme *theme)
{
	gboolean dark;

	if (self != NULL && self->live) {
		dark = value_bool (self, "isDarkMode", FALSE);
	} else {
		/* Off the Cutefish session: the desktop's own preference. */
		g_object_get (gtk_settings_get_default (),
			      "gtk-application-prefer-dark-theme", &dark,
			      NULL);
	}

	if (dark)
		cf_theme_dark (theme);
	else
		cf_theme_light (theme);

	if (self != NULL && self->live) {
		cf_theme_set_accent (theme, value_int (self, "accentColor", 0));
		theme->continuous_corners = value_bool (self, "continuousCorners", TRUE);
		theme->reduce_transparency = value_bool (self, "reduceTransparency", FALSE);
		theme->colored_window_controls = value_bool (self, "coloredWindowControls", FALSE);
		cf_theme_remix (theme);
	}
}

void
cf_appearance_add_changed (CfAppearance *self,
			   CfAppearanceChanged callback,
			   gpointer user_data)
{
	CfAppearanceCallback *cb = g_new0 (CfAppearanceCallback, 1);

	cb->callback = callback;
	cb->user_data = user_data;
	self->callbacks = g_list_append (self->callbacks, cb);

}

/* The table above is the service's own list of change signals; it is only
 * documentation now that one subscription covers the whole interface, and it
 * keeps the names next to the client that reacts to them. */
G_STATIC_ASSERT (G_N_ELEMENTS (changed_signals) == 14);
