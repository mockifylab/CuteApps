/* cf-blur.c
 *
 * Copyright (C) 2026 The CutefishOS Project
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "config.h"

#include <string.h>

#include "cf-blur.h"
#include "cf-gdk-compat.h"
#include "cf-theme.h"

#ifdef CF_HAVE_WAYLAND
#include <wayland-client.h>
#include <gdk/wayland/gdkwayland.h>
#include "cutefish-surface-blur-v1-client-protocol.h"
#endif

#ifdef CF_HAVE_X11
G_GNUC_BEGIN_IGNORE_DEPRECATIONS
#include <gdk/x11/gdkx.h>
/* gdkx.h is the umbrella header; backend sub-headers refuse direct inclusion. */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
G_GNUC_END_IGNORE_DEPRECATIONS
#endif

/* A window that asked for blur.  The rectangle is asked for again on every
 * resize, and once the compositor global turns up — which for a window mapped
 * before the registry was read is later than the first request. */
typedef struct {
	GtkWindow	*window;
	GdkSurface	*surface;
	gulong		 map_id;
	gulong		 layout_id;
	guint		 retry_id;
	int		 width;
	int		 height;
	int		 radius;
} CfBlurTarget;

static GList *targets;
static gboolean active;

#ifdef CF_HAVE_WAYLAND
static struct wl_registry *registry;
static struct cutefish_surface_blur_v1 *surface_blur;
static guint registry_poll_id;

static void
apply_one_wayland (CfBlurTarget *t, GdkSurface *surface, int x, int y,
		   int width, int height, int radius)
{
	struct wl_surface *wl_surface = CF_SURFACE_WL_SURFACE (surface);

	if (surface_blur == NULL || wl_surface == NULL)
		return;

	/* Surface-local logical pixels; the compositor picks sigma.  Pending
	 * surface state, so it lands with GTK's next commit. */
	cutefish_surface_blur_v1_set (surface_blur, wl_surface, x, y, width, height, radius);
	CF_SURFACE_FORCE_COMMIT (surface);
	active = TRUE;
}

static void
registry_reapply (void)
{
	for (GList *l = targets; l != NULL; l = l->next) {
		CfBlurTarget *t = l->data;

		/* Forget what was sent: the new proxy has received nothing. */
		t->width = t->height = t->radius = 0;
		cf_blur_apply (t->window);
	}
}

/* Nothing to wait on once the global is bound; this only keeps asking for the
 * few iterations it takes GDK to read the compositor's global list. */
static gboolean
poll_registry (gpointer user_data)
{
	static int attempts = 0;

	(void) user_data;

	registry_poll_id = 0;
	if (surface_blur != NULL)
		return G_SOURCE_REMOVE;
	if (++attempts > 50)
		return G_SOURCE_REMOVE;

	registry_poll_id = g_timeout_add (60, poll_registry, NULL);
	return G_SOURCE_REMOVE;
}

static void
registry_global (void *data, struct wl_registry *wl_registry,
		 uint32_t name, const char *interface, uint32_t version)
{
	uint32_t bind_version = version < 1 ? version : 1;

	(void) data;

	if (strcmp (interface, cutefish_surface_blur_v1_interface.name) != 0)
		return;

	surface_blur = wl_registry_bind (wl_registry, name,
					 &cutefish_surface_blur_v1_interface,
					 bind_version);
	/* The windows that asked first are waiting on this. */
	registry_reapply ();
}

static void
registry_global_remove (void *data, struct wl_registry *wl_registry, uint32_t name)
{
	(void) data;
	(void) wl_registry;
	(void) name;
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_global_remove,
};
#endif /* CF_HAVE_WAYLAND */

#ifdef CF_HAVE_X11
/* The KWin atom: four or eight CARD32s — x, y, width, height, then the corner
 * radii top-left clockwise.  Eight so a rounded window blurs rounded. */
static void
apply_one_x11 (CfBlurTarget *t, GdkSurface *surface, int x, int y,
	       int width, int height, int radius)
{
	GdkDisplay *display = gdk_display_get_default ();
	Display *xdpy;
	Atom atom;
	Window xid;
	/* Xlib takes format 32 as an array of C longs, not uint32_t: on LP64 it
	 * strides eight bytes per item, so a guint32 array writes every other
	 * value followed by stack garbage. */
	long data[8];

	if (!GDK_IS_X11_DISPLAY (display))
		return;

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	xid = CF_SURFACE_XID (surface);
	xdpy = gdk_x11_display_get_xdisplay (GDK_X11_DISPLAY (display));
	G_GNUC_END_IGNORE_DEPRECATIONS

	if (xid == None || xdpy == NULL)
		return;

	atom = XInternAtom (xdpy, "_KDE_NET_WM_BLUR_BEHIND_REGION", False);

	data[0] = x;
	data[1] = y;
	data[2] = width;
	data[3] = height;
	data[4] = data[5] = data[6] = data[7] = radius;

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	XChangeProperty (xdpy, xid, atom, XA_CARDINAL, 32, PropModeReplace,
			 (unsigned char *) data, G_N_ELEMENTS (data));
	XFlush (xdpy);
	G_GNUC_END_IGNORE_DEPRECATIONS

	active = TRUE;
}

static void
clear_x11 (GtkWindow *window)
{
	GdkDisplay *display = gdk_display_get_default ();
	GdkSurface *surface;

	if (!GDK_IS_X11_DISPLAY (display))
		return;

	surface = CF_WIDGET_SURFACE (window);
	if (surface == NULL)
		return;

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	{
		Display *xdpy = gdk_x11_display_get_xdisplay (GDK_X11_DISPLAY (display));
		Window xid = CF_SURFACE_XID (surface);
		Atom atom;

		if (xdpy == NULL || xid == None)
			return;
		atom = XInternAtom (xdpy, "_KDE_NET_WM_BLUR_BEHIND_REGION", False);
		XDeleteProperty (xdpy, xid, atom);
		XFlush (xdpy);
	}
	G_GNUC_END_IGNORE_DEPRECATIONS
}
#endif /* CF_HAVE_X11 */

int
cf_blur_window_radius (GtkWindow *window)
{
	/* A maximized window has no visible corners. */
	if (gtk_window_is_maximized (window))
		return 0;
	return CF_RADIUS_WINDOW;
}

static CfBlurTarget *
target_find (GtkWindow *window)
{
	for (GList *l = targets; l != NULL; l = l->next) {
		CfBlurTarget *t = l->data;

		if (t->window == window)
			return t;
	}
	return NULL;
}

static void
target_free (CfBlurTarget *t)
{
	if (t->retry_id != 0)
		g_source_remove (t->retry_id);
	if (t->map_id != 0)
		g_signal_handler_disconnect (t->window, t->map_id);
	if (t->layout_id != 0 && t->surface != NULL)
		g_signal_handler_disconnect (t->surface, t->layout_id);
	g_clear_object (&t->surface);
	g_free (t);
}

/* Sends the current rectangle, if the window has one yet. */
static gboolean
target_push (CfBlurTarget *t)
{
	GtkWidget *widget = GTK_WIDGET (t->window);
	GdkSurface *surface;
	gdouble ox = 0.0, oy = 0.0;
	int width, height, radius;

	surface = CF_WIDGET_SURFACE (t->window);
	if (surface == NULL) {
		g_debug ("Cutefish blur: the window has no surface yet");
		return FALSE;
	}

	width = gtk_widget_get_width (widget);
	height = gtk_widget_get_height (widget);
	if (width <= 0 || height <= 0) {
		g_debug ("Cutefish blur: the window is not allocated yet (%d x %d)",
			 width, height);
		return FALSE;
	}

	/* The theme gives a Cutefish window no client-side shadow, so the widget
	 * fills its surface and the transform is the zero offset; read it anyway
	 * so the rectangle stays right if that ever changes. */
	gtk_native_get_surface_transform (GTK_NATIVE (widget), &ox, &oy);
	radius = cf_blur_window_radius (t->window);

	if (width == t->width && height == t->height && radius == t->radius)
		return TRUE;

	t->width = width;
	t->height = height;
	t->radius = radius;

	g_debug ("Cutefish blur: %dx%d at (%d, %d) radius %d",
		 width, height, (int) ox, (int) oy, radius);

#ifdef CF_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ())) {
		apply_one_wayland (t, surface, (int) ox, (int) oy, width, height, radius);
		return TRUE;
	}
#endif
#ifdef CF_HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
		apply_one_x11 (t, surface, (int) ox, (int) oy, width, height, radius);
		return TRUE;
	}
#endif
	return FALSE;
}

/* A window is measured only after the first layout, which can be after map. */
static gboolean
target_retry (gpointer user_data)
{
	CfBlurTarget *t = user_data;

	t->retry_id = 0;
	if (target_push (t))
		return G_SOURCE_REMOVE;

	t->retry_id = g_timeout_add (60, target_retry, t);
	return G_SOURCE_REMOVE;
}

/* GdkSurface::layout fires once the surface has its new size, which is the point
 * at which the blur rectangle has to be recomputed.  GtkWindow has no resize
 * signal in GTK 4, so this is the hook. */
static void
on_surface_layout (GdkSurface *surface, int width, int height, gpointer user_data)
{
	CfBlurTarget *t = user_data;

	(void) surface;
	(void) width;
	(void) height;

	target_push (t);
}

static void
hook_surface (CfBlurTarget *t)
{
	GdkSurface *surface = CF_WIDGET_SURFACE (t->window);

	if (surface == NULL || surface == t->surface)
		return;

	if (t->layout_id != 0 && t->surface != NULL)
		g_signal_handler_disconnect (t->surface, t->layout_id);
	g_clear_object (&t->surface);

	t->surface = g_object_ref (surface);
	t->layout_id = g_signal_connect (surface, "layout", G_CALLBACK (on_surface_layout), t);
}

static void
on_window_mapped (GtkWindow *window, gpointer user_data)
{
	CfBlurTarget *t = user_data;

	(void) window;

	hook_surface (t);
	if (target_push (t) || t->retry_id != 0)
		return;
	t->retry_id = g_timeout_add (60, target_retry, t);
}

void
cf_blur_setup (GdkDisplay *display)
{
#ifdef CF_HAVE_WAYLAND
	if (display != NULL && GDK_IS_WAYLAND_DISPLAY (display)) {
		struct wl_display *wl_dpy = gdk_wayland_display_get_wl_display (display);

		if (wl_dpy == NULL)
			return;
		/* A registry of our own on GDK's connection: binding a global
		 * here yields a proxy that may address GDK's surfaces, which is
		 * what the blur requests need. */
		registry = wl_display_get_registry (wl_dpy);
		wl_registry_add_listener (registry, &registry_listener, NULL);
		registry_poll_id = g_timeout_add (60, poll_registry, NULL);
	}
#endif
	(void) display;
}

void
cf_blur_apply (GtkWindow *window)
{
	CfBlurTarget *t;

	g_return_if_fail (GTK_IS_WINDOW (window));

	t = target_find (window);
	if (t == NULL) {
		t = g_new0 (CfBlurTarget, 1);
		t->window = window;
		targets = g_list_prepend (targets, t);
	}

	/* The surface's layout signal covers drag-resizes and maximizing; map
	 * catches the first frame, when the window finally has a size. */
	if (t->map_id == 0)
		t->map_id = g_signal_connect_after (window, "map",
						    G_CALLBACK (on_window_mapped), t);
	hook_surface (t);

	if (target_push (t) || t->retry_id != 0)
		return;
	t->retry_id = g_timeout_add (60, target_retry, t);
}

void
cf_blur_clear (GtkWindow *window)
{
	for (GList *l = targets; l != NULL; l = l->next) {
		CfBlurTarget *t = l->data;

		if (t->window != window)
			continue;

#ifdef CF_HAVE_WAYLAND
		if (surface_blur != NULL) {
			GdkSurface *surface = CF_WIDGET_SURFACE (window);

			if (surface != NULL) {
				struct wl_surface *wl_surface = CF_SURFACE_WL_SURFACE (surface);

				if (wl_surface != NULL) {
					cutefish_surface_blur_v1_unset (surface_blur, wl_surface);
					CF_SURFACE_FORCE_COMMIT (surface);
				}
			}
		}
#endif
#ifdef CF_HAVE_X11
		clear_x11 (window);
#endif
		targets = g_list_delete_link (targets, l);
		target_free (t);
		return;
	}
}

gboolean
cf_blur_is_active (void)
{
	return active;
}
