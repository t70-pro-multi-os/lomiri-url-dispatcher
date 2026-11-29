/**
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU Lesser General Public License version 3, as published by
 * the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranties of MERCHANTABILITY,
 * SATISFACTORY QUALITY, or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <string.h>
#include <glib/gstdio.h>
#include <lomiri-app-launch.h>
#include "default-apps.h"

#define DEFAULTS_GROUP "Default Applications"
#define SNAP_DESKTOP_DIR "/var/lib/snapd/desktop/applications/"

static const gchar * const routed_schemes[] = {
	"http",
	"https",
	"mailto",
	"tel",
	"sms",
	"geo",
	"settings",
	"appid",
	"application",
	"message",
	NULL
};

const gchar * const *
default_apps_routed_schemes (void)
{
	return routed_schemes;
}

gboolean
default_apps_valid_scheme (const gchar * scheme)
{
	if (scheme == NULL || !g_ascii_islower(scheme[0])) {
		return FALSE;
	}

	for (const gchar * c = scheme + 1; *c != '\0'; c++) {
		if (!g_ascii_islower(*c) && !g_ascii_isdigit(*c) && *c != '+' && *c != '-' && *c != '.') {
			return FALSE;
		}
	}

	return TRUE;
}

/* $XDG_CONFIG_HOME/@name, read from the environment each time (GLib keeps
   the first value it saw) */
static gchar *
config_path (const gchar * name)
{
	const gchar * dir = g_getenv("XDG_CONFIG_HOME");

	if (dir != NULL && dir[0] == '/') {
		return g_build_filename(dir, name, NULL);
	}

	return g_build_filename(g_get_home_dir(), ".config", name, NULL);
}

/* Programs that open a URL with the desktop's default app: an entry that
   runs one of them would loop back to the dispatcher */
static gboolean
opens_with_default (gchar ** argv)
{
	int i = 0;
	gchar * program = NULL;

	/* env [-i] [-u NAME] [NAME=VALUE]... program */
	if (argv[0] != NULL) {
		program = g_path_get_basename(argv[0]);
		if (g_strcmp0(program, "env") == 0) {
			for (i = 1; argv[i] != NULL; i++) {
				if (g_strcmp0(argv[i], "-u") == 0 && argv[i + 1] != NULL) {
					i++;
				} else if (argv[i][0] != '-' && strchr(argv[i], '=') == NULL) {
					break;
				}
			}
			g_free(program);
			program = argv[i] != NULL ? g_path_get_basename(argv[i]) : NULL;
		}
	}

	if (program == NULL) {
		return FALSE;
	}

	const gchar * next = argv[i] != NULL ? argv[i + 1] : NULL;
	gboolean loops =
		g_strcmp0(program, "lomiri-url-dispatcher") == 0 ||
		g_strcmp0(program, "xdg-open") == 0 ||
		g_strcmp0(program, "gvfs-open") == 0 ||
		g_strcmp0(program, "gnome-open") == 0 ||
		g_strcmp0(program, "exo-open") == 0 ||
		g_strcmp0(program, "kde-open") == 0 ||
		g_strcmp0(program, "kde-open5") == 0 ||
		g_strcmp0(program, "mimeopen") == 0 ||
		(g_strcmp0(program, "gio") == 0 && g_strcmp0(next, "open") == 0);

	g_free(program);
	return loops;
}

gboolean
default_apps_is_dispatcher (GAppInfo * info)
{
	if (info == NULL) {
		return FALSE;
	}

	if (g_strcmp0(g_app_info_get_id(info), DEFAULT_APPS_DISPATCHER_ID) == 0) {
		return TRUE;
	}

	const gchar * commandline = g_app_info_get_commandline(info);
	gchar ** argv = NULL;
	if (commandline == NULL || !g_shell_parse_argv(commandline, NULL, &argv, NULL)) {
		return FALSE;
	}

	gboolean loops = opens_with_default(argv);
	g_strfreev(argv);
	return loops;
}

/* The snap package and app an entry runs (/snap/bin/<package>[.<app>]) */
static gboolean
snap_command (GDesktopAppInfo * info, gchar ** package, gchar ** app)
{
	const gchar * commandline = g_app_info_get_commandline(G_APP_INFO(info));
	gchar ** argv = NULL;
	gboolean found = FALSE;

	if (commandline == NULL || !g_shell_parse_argv(commandline, NULL, &argv, NULL)) {
		return FALSE;
	}

	for (int i = 0; argv[i] != NULL && !found; i++) {
		if (g_str_has_prefix(argv[i], "/snap/bin/") && argv[i][strlen("/snap/bin/")] != '\0') {
			const gchar * name = argv[i] + strlen("/snap/bin/");
			const gchar * dot = strchr(name, '.');
			if (dot != NULL) {
				*package = g_strndup(name, dot - name);
				*app = g_strdup(dot + 1);
			} else {
				*package = g_strdup(name);
				*app = g_strdup(name);
			}
			found = TRUE;
		}
	}

	g_strfreev(argv);
	return found;
}

static gboolean
is_snap_entry (GDesktopAppInfo * info)
{
	const gchar * filename = g_desktop_app_info_get_filename(info);

	return (filename != NULL && g_str_has_prefix(filename, SNAP_DESKTOP_DIR)) ||
		g_desktop_app_info_has_key(info, "X-SnapInstanceName");
}

gchar *
default_apps_appid_for_desktop_id (const gchar * desktop_id)
{
	if (desktop_id == NULL || !g_str_has_suffix(desktop_id, ".desktop")) {
		return NULL;
	}

	GDesktopAppInfo * info = g_desktop_app_info_new(desktop_id);
	if (info == NULL) {
		return NULL;
	}

	gchar * appid = NULL;

	if (default_apps_is_dispatcher(G_APP_INFO(info))) {
		goto out;
	}

	/* Click apps: the desktop hook names the entry after the app id and
	   records it */
	appid = g_desktop_app_info_get_string(info, "X-Lomiri-Application-ID");
	if (appid != NULL && appid[0] != '\0') {
		goto out;
	}
	g_clear_pointer(&appid, g_free);

	/* Snaps: lomiri-app-launch knows them by package, app and revision; it
	   starts them the snap way */
	if (is_snap_entry(info)) {
		gchar * package = NULL;
		gchar * app = NULL;

		if (snap_command(info, &package, &app)) {
			appid = lomiri_app_launch_triplet_to_app_id(package, app, NULL);
		}

		g_free(package);
		g_free(app);

		if (appid != NULL) {
			goto out;
		}
	}

	/* Legacy apps, AppImages included: lomiri-app-launch looks for
	   <appname>.desktop right in an applications directory, so an entry in
	   a subdirectory can not be started that way */
	const gchar * filename = g_desktop_app_info_get_filename(info);
	gchar * basename = filename != NULL ? g_path_get_basename(filename) : NULL;
	if (g_strcmp0(basename, desktop_id) == 0) {
		appid = g_strndup(desktop_id, strlen(desktop_id) - strlen(".desktop"));
	}
	g_free(basename);

out:
	g_object_unref(info);
	return appid;
}

gchar *
default_apps_desktop_id_for_appid (const gchar * appid)
{
	if (appid == NULL || appid[0] == '\0') {
		return NULL;
	}

	/* Legacy apps, and click apps (the desktop hook names the entry
	   <appid>.desktop) */
	gchar * desktop_id = g_strdup_printf("%s.desktop", appid);
	GDesktopAppInfo * info = g_desktop_app_info_new(desktop_id);
	if (info != NULL) {
		g_object_unref(info);
		return desktop_id;
	}
	g_clear_pointer(&desktop_id, g_free);

	/* Snaps: <package>_<app>_<revision>, the entry that runs that app */
	gchar * package = NULL;
	gchar * app = NULL;
	if (lomiri_app_launch_app_id_parse(appid, &package, &app, NULL)) {
		GList * all = g_app_info_get_all();
		for (GList * l = all; l != NULL && desktop_id == NULL; l = l->next) {
			if (!G_IS_DESKTOP_APP_INFO(l->data) || !is_snap_entry(G_DESKTOP_APP_INFO(l->data))) {
				continue;
			}

			gchar * epackage = NULL;
			gchar * eapp = NULL;
			if (snap_command(G_DESKTOP_APP_INFO(l->data), &epackage, &eapp) &&
					g_strcmp0(epackage, package) == 0 && g_strcmp0(eapp, app) == 0) {
				desktop_id = g_strdup(g_app_info_get_id(G_APP_INFO(l->data)));
			}
			g_free(epackage);
			g_free(eapp);
		}
		g_list_free_full(all, g_object_unref);
	}
	g_free(package);
	g_free(app);

	return desktop_id;
}

static gint
compare_ids (gconstpointer a, gconstpointer b)
{
	return g_strcmp0(g_app_info_get_id(G_APP_INFO(a)), g_app_info_get_id(G_APP_INFO(b)));
}

GList *
default_apps_candidates (const gchar * scheme, gboolean shown_only)
{
	if (!default_apps_valid_scheme(scheme)) {
		return NULL;
	}

	/* The MimeType keys themselves: GIO's lookup by type only sees entries
	   in a directory's mimeinfo.cache, which nothing updates for
	   ~/.local/share/applications (AppImage entries, click apps) */
	gchar * type = g_strdup_printf("x-scheme-handler/%s", scheme);
	GList * all = g_app_info_get_all();

	GList * candidates = NULL;
	for (GList * l = all; l != NULL; l = l->next) {
		GAppInfo * info = G_APP_INFO(l->data);

		if (!G_IS_DESKTOP_APP_INFO(info) || default_apps_is_dispatcher(info)) {
			continue;
		}

		const char ** types = g_app_info_get_supported_types(info);
		if (types == NULL || !g_strv_contains(types, type)) {
			continue;
		}
		if (shown_only && !g_app_info_should_show(info)) {
			continue;
		}

		gchar * appid = default_apps_appid_for_desktop_id(g_app_info_get_id(info));
		if (appid == NULL) {
			continue;
		}
		g_free(appid);

		candidates = g_list_prepend(candidates, g_object_ref(info));
	}
	g_list_free_full(all, g_object_unref);
	g_free(type);

	return g_list_sort(candidates, compare_ids);
}

gchar *
default_apps_first_candidate_appid (const gchar * scheme)
{
	gchar * appid = NULL;

	/* Entries shown in the app list first, then hidden handlers (like
	   snapd's snap-handle-link) */
	for (int pass = 0; pass < 2 && appid == NULL; pass++) {
		GList * candidates = default_apps_candidates(scheme, pass == 0);
		for (GList * l = candidates; l != NULL && appid == NULL; l = l->next) {
			appid = default_apps_appid_for_desktop_id(g_app_info_get_id(G_APP_INFO(l->data)));
		}
		g_list_free_full(candidates, g_object_unref);
	}

	return appid;
}

gchar *
default_apps_get_user_default (const gchar * scheme)
{
	if (!default_apps_valid_scheme(scheme)) {
		return NULL;
	}

	gchar * path = config_path("mimeapps.list");
	GKeyFile * keyfile = g_key_file_new();
	gchar * result = NULL;

	if (g_key_file_load_from_file(keyfile, path, G_KEY_FILE_NONE, NULL)) {
		gchar * key = g_strdup_printf("x-scheme-handler/%s", scheme);
		gchar ** ids = g_key_file_get_string_list(keyfile, DEFAULTS_GROUP, key, NULL, NULL);

		/* The first entry that exists and can be started (the list may
		   name the dispatcher itself, or an app that is gone) */
		for (int i = 0; ids != NULL && ids[i] != NULL && result == NULL; i++) {
			gchar * appid = default_apps_appid_for_desktop_id(ids[i]);
			if (appid != NULL) {
				result = g_strdup(ids[i]);
				g_free(appid);
			}
		}

		g_strfreev(ids);
		g_free(key);
	}

	g_key_file_unref(keyfile);
	g_free(path);
	return result;
}

/* Load a mimeapps.list, keeping what other programs wrote in it; a missing
   file is an empty one */
static gboolean
load_list (GKeyFile * keyfile, const gchar * path, GError ** error)
{
	GError * local = NULL;

	if (!g_key_file_load_from_file(keyfile, path, G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS, &local)) {
		if (g_error_matches(local, G_FILE_ERROR, G_FILE_ERROR_NOENT)) {
			g_error_free(local);
			return TRUE;
		}
		g_propagate_error(error, local);
		return FALSE;
	}

	return TRUE;
}

static gboolean
save_list (GKeyFile * keyfile, const gchar * path, GError ** error)
{
	gchar * dir = g_path_get_dirname(path);
	g_mkdir_with_parents(dir, 0700);
	g_free(dir);

	return g_key_file_save_to_file(keyfile, path, error);
}

gboolean
default_apps_set_user_default (const gchar * scheme, const gchar * desktop_id, GError ** error)
{
	if (!default_apps_valid_scheme(scheme)) {
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "'%s' is not a URL scheme", scheme);
		return FALSE;
	}

	gboolean clear = desktop_id == NULL || desktop_id[0] == '\0';
	if (!clear) {
		gchar * appid = default_apps_appid_for_desktop_id(desktop_id);
		if (appid == NULL) {
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "'%s' is not an app that can be started for URLs", desktop_id);
			return FALSE;
		}
		g_free(appid);
	}

	gchar * path = config_path("mimeapps.list");
	gchar * key = g_strdup_printf("x-scheme-handler/%s", scheme);
	GKeyFile * keyfile = g_key_file_new();
	gboolean ok = load_list(keyfile, path, error);

	if (ok) {
		if (clear) {
			g_key_file_remove_key(keyfile, DEFAULTS_GROUP, key, NULL);
		} else {
			const gchar * ids[] = { desktop_id, NULL };
			g_key_file_set_string_list(keyfile, DEFAULTS_GROUP, key, ids, 1);
		}
		ok = save_list(keyfile, path, error);
	}

	g_key_file_unref(keyfile);
	g_free(key);
	g_free(path);

	return ok && default_apps_ensure_routing(error);
}

gboolean
default_apps_ensure_routing (GError ** error)
{
	/* Nothing to route to without the dispatcher's entry */
	GDesktopAppInfo * self = g_desktop_app_info_new(DEFAULT_APPS_DISPATCHER_ID);
	if (self == NULL) {
		return TRUE;
	}
	g_object_unref(self);

	gchar * path = config_path("lomiri-mimeapps.list");
	GKeyFile * keyfile = g_key_file_new();
	gboolean ok = load_list(keyfile, path, error);
	gboolean changed = FALSE;

	for (int i = 0; ok && routed_schemes[i] != NULL; i++) {
		gchar * key = g_strdup_printf("x-scheme-handler/%s", routed_schemes[i]);
		gchar ** ids = g_key_file_get_string_list(keyfile, DEFAULTS_GROUP, key, NULL, NULL);

		if (ids == NULL || g_strcmp0(ids[0], DEFAULT_APPS_DISPATCHER_ID) != 0) {
			const gchar * dispatcher[] = { DEFAULT_APPS_DISPATCHER_ID, NULL };
			g_key_file_set_string_list(keyfile, DEFAULTS_GROUP, key, dispatcher, 1);
			changed = TRUE;
		}

		g_strfreev(ids);
		g_free(key);
	}

	if (ok && changed) {
		ok = save_list(keyfile, path, error);
	}

	g_key_file_unref(keyfile);
	g_free(path);
	return ok;
}
