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

/* Run at login: the dispatcher stays the session's URL handler for xdg-open,
   GIO and xdg-desktop-portal, also after a program wrote another default
   into the user's mimeapps.list (that one is still honoured: the dispatcher
   starts it). See default-apps.h. */

#include "default-apps.h"

int
main (int argc, char * argv[])
{
	GError * error = NULL;

	if (!default_apps_ensure_routing(&error)) {
		g_warning("Unable to make the URL dispatcher the session's URL handler: %s", error->message);
		g_error_free(error);
		return 1;
	}

	return 0;
}
