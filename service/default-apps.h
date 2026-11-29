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

/* Default apps for URL schemes, the XDG way.
 *
 * The user's choice of app for a scheme is the XDG default in the user's
 * mimeapps.list ($XDG_CONFIG_HOME/mimeapps.list, "x-scheme-handler/<scheme>"),
 * which System Settings, xdg-settings, xdg-mime and GIO all write. Desktop
 * entries declaring "x-scheme-handler/<scheme>" are the apps that can be
 * chosen, next to the apps that register .url-dispatcher files.
 *
 * So that every URL still reaches its app through lomiri-app-launch, the
 * dispatcher's own desktop entry is the default in the desktop-specific
 * lists: the distribution's lomiri-mimeapps.list and the user's
 * $XDG_CONFIG_HOME/lomiri-mimeapps.list, which takes precedence over the
 * user's mimeapps.list for XDG_CURRENT_DESKTOP=Lomiri. xdg-open, GIO and
 * xdg-desktop-portal's OpenURI then run the dispatcher, and the dispatcher
 * starts the app the user chose.
 */

#ifndef DEFAULT_APPS_H
#define DEFAULT_APPS_H 1

#include <gio/gio.h>
#include <gio/gdesktopappinfo.h>

G_BEGIN_DECLS

#define DEFAULT_APPS_DISPATCHER_ID "lomiri-url-dispatcher.desktop"

/* The schemes whose XDG handler is the dispatcher */
const gchar * const * default_apps_routed_schemes        (void);

/* An RFC 3986 scheme in lower case */
gboolean              default_apps_valid_scheme          (const gchar *  scheme);

/* The dispatcher's own entry, or one that would hand the URL back to the
   desktop's default (xdg-open, gio open, ...): never a handler */
gboolean              default_apps_is_dispatcher         (GAppInfo *     info);

/* The lomiri-app-launch app id that starts @desktop_id, or NULL */
gchar *               default_apps_appid_for_desktop_id  (const gchar *  desktop_id);

/* The desktop entry of a lomiri-app-launch app id, or NULL */
gchar *               default_apps_desktop_id_for_appid  (const gchar *  appid);

/* The desktop entries (GDesktopAppInfo, referenced) that handle @scheme and
   can be started, by desktop id. @shown_only leaves out NoDisplay entries. */
GList *               default_apps_candidates            (const gchar *  scheme,
                                                          gboolean       shown_only);

/* The app id of the first candidate for @scheme, entries shown in the app
   list before hidden ones, or NULL */
gchar *               default_apps_first_candidate_appid (const gchar *  scheme);

/* The desktop id the user chose for @scheme, or NULL */
gchar *               default_apps_get_user_default      (const gchar *  scheme);

/* Choose @desktop_id for @scheme; NULL or "" goes back to the system's
   choice. Keeps the dispatcher the session's handler. */
gboolean              default_apps_set_user_default      (const gchar *  scheme,
                                                          const gchar *  desktop_id,
                                                          GError **      error);

/* Make the dispatcher the handler of the routed schemes in the user's
   lomiri-mimeapps.list, when its desktop entry is installed */
gboolean              default_apps_ensure_routing        (GError **      error);

G_END_DECLS

#endif /* DEFAULT_APPS_H */
