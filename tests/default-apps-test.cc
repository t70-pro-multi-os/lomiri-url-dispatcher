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

#include "test-config.h"

#include <string>
#include <vector>
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <gtest/gtest.h>
#include "default-apps.h"
#include "dispatcher.h"
#include "lomiri-app-launch-mock.h"
#include "overlay-tracker-mock.h"
#include "url-db.h"
#include "apparmor-mock.h"

static std::string root;

static void
write_file (const std::string & path, const std::string & contents)
{
	gchar * dir = g_path_get_dirname(path.c_str());
	g_mkdir_with_parents(dir, 0700);
	g_free(dir);
	ASSERT_TRUE(g_file_set_contents(path.c_str(), contents.c_str(), -1, nullptr));
}

static std::string
read_file (const std::string & path)
{
	gchar * contents = nullptr;
	if (!g_file_get_contents(path.c_str(), &contents, nullptr, nullptr)) {
		return "";
	}
	std::string out(contents);
	g_free(contents);
	return out;
}

static std::string
entry (const std::string & name, const std::string & exec, const std::string & mime, const std::string & extra = "")
{
	return "[Desktop Entry]\nType=Application\nName=" + name + "\nExec=" + exec +
		"\nIcon=" + name + "\nMimeType=" + mime + "\n" + extra;
}

static std::vector<std::string>
ids (GList * infos)
{
	std::vector<std::string> out;
	for (GList * l = infos; l != nullptr; l = l->next) {
		out.push_back(g_app_info_get_id(G_APP_INFO(l->data)));
	}
	g_list_free_full(infos, g_object_unref);
	return out;
}

static std::string
take (gchar * str)
{
	std::string out(str != nullptr ? str : "(null)");
	g_free(str);
	return out;
}

/* The fixture's desktop entries, before GIO reads any directory */
static void
make_fixture ()
{
	root = std::string(CMAKE_BINARY_DIR) + "/default-apps-test";
	gchar * cmdline = g_strdup_printf("rm -rf \"%s\"", root.c_str());
	g_spawn_command_line_sync(cmdline, nullptr, nullptr, nullptr, nullptr);
	g_free(cmdline);

	/* GLib takes an entry only when its program is on PATH */
	const std::string bin = root + "/bin/";
	for (const char * program : {"browser-a", "browser-b", "hidden-foo", "nested", "aa-exec-click", "xdg-open"}) {
		write_file(bin + program, "#!/bin/sh\nexit 0\n");
		g_chmod((bin + program).c_str(), 0755);
	}
	g_setenv("PATH", (bin.substr(0, bin.size() - 1) + ":" + g_getenv("PATH")).c_str(), TRUE);

	const std::string apps = root + "/data/applications/";
	write_file(apps + "browser-a.desktop", entry("Browser A", "browser-a %u", "x-scheme-handler/http;x-scheme-handler/https;"));
	write_file(apps + "browser-b.desktop", entry("Browser B", "browser-b %u", "x-scheme-handler/http;"));
	write_file(apps + "hidden-foo.desktop", entry("Hidden Foo", "hidden-foo %u", "x-scheme-handler/foo;", "NoDisplay=true\n"));
	write_file(apps + "opener.desktop", entry("Opener", "xdg-open %u", "x-scheme-handler/http;"));
	write_file(apps + "env-opener.desktop", entry("Env Opener", "env -u X FOO=1 gio open %u", "x-scheme-handler/http;"));
	write_file(apps + "sub/nested.desktop", entry("Nested", "nested %u", "x-scheme-handler/http;"));
	write_file(apps + "lomiri-url-dispatcher.desktop", read_file(std::string(CMAKE_SOURCE_DIR) + "/data/lomiri-url-dispatcher.desktop"));
	write_file(apps + "lomiri-mimeapps.list", read_file(std::string(CMAKE_SOURCE_DIR) + "/data/lomiri-mimeapps.list"));

	write_file(root + "/home-data/applications/com.test.mail_mail_1.0.desktop",
		entry("Mail", "aa-exec-click -p com.test.mail_mail_1.0 -- mail %u", "x-scheme-handler/mailto;",
			"X-Lomiri-Application-ID=com.test.mail_mail_1.0\n"));

	write_file(root + "/snapd/desktop/applications/firefox_firefox.desktop",
		entry("Firefox", "env BAMF_DESKTOP_FILE_HINT=/var/lib/snapd/desktop/applications/firefox_firefox.desktop /snap/bin/firefox %u",
			"x-scheme-handler/http;x-scheme-handler/https;", "X-SnapInstanceName=firefox\n"));

	/* Something another program keeps in the user's list */
	write_file(root + "/config/mimeapps.list", "# kept\n[Added Associations]\ntext/plain=browser-a.desktop;\n");

	g_setenv("XDG_DATA_DIRS", (root + "/data:" + root + "/snapd/desktop").c_str(), TRUE);
	g_setenv("XDG_DATA_HOME", (root + "/home-data").c_str(), TRUE);
	g_setenv("XDG_CONFIG_HOME", (root + "/config").c_str(), TRUE);
	g_setenv("XDG_CONFIG_DIRS", (root + "/etc-xdg").c_str(), TRUE);
	g_setenv("XDG_CURRENT_DESKTOP", "Lomiri", TRUE);
	g_setenv("URL_DISPATCHER_CACHE_DIR", (root + "/cache").c_str(), TRUE);

	/* The snap's revision, as lomiri-app-launch would find it */
	g_free(lomiri_app_launch_triplet_to_app_id("firefox", "firefox", "5751"));
}

TEST(DefaultApps, Schemes)
{
	EXPECT_TRUE(default_apps_valid_scheme("http"));
	EXPECT_TRUE(default_apps_valid_scheme("web+foo"));
	EXPECT_FALSE(default_apps_valid_scheme("HTTP"));
	EXPECT_FALSE(default_apps_valid_scheme("1http"));
	EXPECT_FALSE(default_apps_valid_scheme("x-scheme-handler/http"));
	EXPECT_FALSE(default_apps_valid_scheme(""));
	EXPECT_FALSE(default_apps_valid_scheme(nullptr));
}

TEST(DefaultApps, AppIds)
{
	EXPECT_EQ("browser-a", take(default_apps_appid_for_desktop_id("browser-a.desktop")));
	EXPECT_EQ("com.test.mail_mail_1.0", take(default_apps_appid_for_desktop_id("com.test.mail_mail_1.0.desktop")));
	EXPECT_EQ("firefox_firefox_5751", take(default_apps_appid_for_desktop_id("firefox_firefox.desktop")));
	/* Never the dispatcher, nor an entry handing the URL back */
	EXPECT_EQ("(null)", take(default_apps_appid_for_desktop_id(DEFAULT_APPS_DISPATCHER_ID)));
	EXPECT_EQ("(null)", take(default_apps_appid_for_desktop_id("opener.desktop")));
	EXPECT_EQ("(null)", take(default_apps_appid_for_desktop_id("env-opener.desktop")));
	/* lomiri-app-launch can not start an entry in a subdirectory */
	EXPECT_EQ("(null)", take(default_apps_appid_for_desktop_id("sub-nested.desktop")));
	EXPECT_EQ("(null)", take(default_apps_appid_for_desktop_id("gone.desktop")));
	EXPECT_EQ("(null)", take(default_apps_appid_for_desktop_id("browser-a")));

	EXPECT_EQ("browser-a.desktop", take(default_apps_desktop_id_for_appid("browser-a")));
	EXPECT_EQ("com.test.mail_mail_1.0.desktop", take(default_apps_desktop_id_for_appid("com.test.mail_mail_1.0")));
	EXPECT_EQ("firefox_firefox.desktop", take(default_apps_desktop_id_for_appid("firefox_firefox_5751")));
	EXPECT_EQ("(null)", take(default_apps_desktop_id_for_appid("gone")));
}

TEST(DefaultApps, Candidates)
{
	EXPECT_EQ((std::vector<std::string>{"browser-a.desktop", "browser-b.desktop", "firefox_firefox.desktop"}),
		ids(default_apps_candidates("http", TRUE)));
	EXPECT_EQ((std::vector<std::string>{"browser-a.desktop", "firefox_firefox.desktop"}),
		ids(default_apps_candidates("https", TRUE)));
	EXPECT_EQ((std::vector<std::string>{"com.test.mail_mail_1.0.desktop"}),
		ids(default_apps_candidates("mailto", TRUE)));
	/* Hidden handlers only when asked */
	EXPECT_EQ((std::vector<std::string>{}), ids(default_apps_candidates("foo", TRUE)));
	EXPECT_EQ((std::vector<std::string>{"hidden-foo.desktop"}), ids(default_apps_candidates("foo", FALSE)));

	EXPECT_EQ("browser-a", take(default_apps_first_candidate_appid("http")));
	EXPECT_EQ("hidden-foo", take(default_apps_first_candidate_appid("foo")));
	EXPECT_EQ("(null)", take(default_apps_first_candidate_appid("nothing")));
}

TEST(DefaultApps, UserDefault)
{
	const std::string user = root + "/config/mimeapps.list";
	const std::string routing = root + "/config/lomiri-mimeapps.list";
	GError * error = nullptr;

	EXPECT_EQ("(null)", take(default_apps_get_user_default("http")));

	ASSERT_TRUE(default_apps_set_user_default("http", "firefox_firefox.desktop", &error));
	EXPECT_EQ("firefox_firefox.desktop", take(default_apps_get_user_default("http")));

	std::string contents = read_file(user);
	EXPECT_NE(std::string::npos, contents.find("x-scheme-handler/http=firefox_firefox.desktop;"));
	/* What other programs keep there stays */
	EXPECT_NE(std::string::npos, contents.find("# kept"));
	EXPECT_NE(std::string::npos, contents.find("text/plain=browser-a.desktop;"));

	/* The dispatcher stays the handler GIO and xdg-open use */
	contents = read_file(routing);
	for (const gchar * const * s = default_apps_routed_schemes(); *s != nullptr; s++) {
		std::string line = std::string("x-scheme-handler/") + *s + "=" DEFAULT_APPS_DISPATCHER_ID ";";
		EXPECT_NE(std::string::npos, contents.find(line)) << line;
	}

	/* Not the dispatcher, not an entry that loops, not an unknown one */
	EXPECT_FALSE(default_apps_set_user_default("http", DEFAULT_APPS_DISPATCHER_ID, &error));
	g_clear_error(&error);
	EXPECT_FALSE(default_apps_set_user_default("http", "opener.desktop", &error));
	g_clear_error(&error);
	EXPECT_FALSE(default_apps_set_user_default("http", "gone.desktop", &error));
	g_clear_error(&error);
	EXPECT_FALSE(default_apps_set_user_default("HTTP", "browser-a.desktop", &error));
	g_clear_error(&error);
	EXPECT_EQ("firefox_firefox.desktop", take(default_apps_get_user_default("http")));

	/* Back to the system's choice */
	ASSERT_TRUE(default_apps_set_user_default("http", "", &error));
	EXPECT_EQ("(null)", take(default_apps_get_user_default("http")));

	/* A list written by another program: the first app that is there */
	write_file(user, "[Default Applications]\nx-scheme-handler/https=gone.desktop;lomiri-url-dispatcher.desktop;browser-a.desktop;\n");
	EXPECT_EQ("browser-a.desktop", take(default_apps_get_user_default("https")));
	ASSERT_TRUE(default_apps_set_user_default("https", "", &error));

	/* Routing written by another program is put back */
	write_file(routing, "[Default Applications]\nx-scheme-handler/http=browser-b.desktop;\napplication/pdf=viewer.desktop;\n");
	ASSERT_TRUE(default_apps_ensure_routing(&error));
	contents = read_file(routing);
	EXPECT_NE(std::string::npos, contents.find("x-scheme-handler/http=" DEFAULT_APPS_DISPATCHER_ID ";"));
	EXPECT_NE(std::string::npos, contents.find("application/pdf=viewer.desktop;"));
}

/* The service: the order handlers are chosen in, and the D-Bus methods */
class DefaultAppsServiceTest : public ::testing::Test
{
	private:
		GTestDBus * testbus = nullptr;
		GMainLoop * mainloop = nullptr;

	protected:
		OverlayTrackerMock tracker;
		GDBusConnection * session = nullptr;

		void SetUp() override {
			sqlite3 * db = url_db_create_database();
			url_db_set_file_motification_time(db, "/testdir/browser.url-dispatcher", 1);
			url_db_insert_url(db, "/testdir/browser.url-dispatcher", "http", nullptr);
			url_db_set_file_motification_time(db, "/testdir/browser-b.url-dispatcher", 1);
			url_db_insert_url(db, "/testdir/browser-b.url-dispatcher", "http", nullptr);
			url_db_set_file_motification_time(db, "/testdir/webapp.url-dispatcher", 1);
			url_db_insert_url(db, "/testdir/webapp.url-dispatcher", "http", "foo.com");
			url_db_set_file_motification_time(db, "/testdir/intenter.url-dispatcher", 1);
			url_db_insert_url(db, "/testdir/intenter.url-dispatcher", "intent", "my.android.package");
			sqlite3_close(db);

			testbus = g_test_dbus_new(G_TEST_DBUS_NONE);
			g_test_dbus_up(testbus);
			session = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);

			mainloop = g_main_loop_new(nullptr, FALSE);
			dispatcher_init(mainloop, reinterpret_cast<OverlayTracker *>(&tracker));
			for (int i = 0; i < 500 && !dispatcher_is_name_acquired(); i++) {
				g_main_context_iteration(nullptr, FALSE);
				g_usleep(10000);
			}
			ASSERT_TRUE(dispatcher_is_name_acquired());
		}

		void TearDown() override {
			aa_mock_gettask_profile = nullptr;
			default_apps_set_user_default("http", "", nullptr);
			dispatcher_shutdown();
			g_main_context_iteration(nullptr, FALSE);
			g_main_loop_unref(mainloop);
			g_clear_object(&session);
			g_test_dbus_down(testbus);
			g_object_unref(testbus);
			gchar * cmdline = g_strdup_printf("rm -rf \"%s/cache\"", root.c_str());
			g_spawn_command_line_sync(cmdline, nullptr, nullptr, nullptr, nullptr);
			g_free(cmdline);
		}

		/* A method call to the service, running the main loop for it */
		GVariant * call (const gchar * method, GVariant * params, GError ** error) {
			struct Result {
				GVariant * value = nullptr;
				GError * error = nullptr;
				bool done = false;
			} result;

			g_dbus_connection_call(session, "com.lomiri.URLDispatcher", "/com/lomiri/URLDispatcher",
				"com.lomiri.URLDispatcher", method, params, nullptr, G_DBUS_CALL_FLAGS_NONE, -1, nullptr,
				[](GObject * obj, GAsyncResult * res, gpointer data) {
					auto r = static_cast<Result *>(data);
					r->value = g_dbus_connection_call_finish(G_DBUS_CONNECTION(obj), res, &r->error);
					r->done = true;
				}, &result);

			for (int i = 0; i < 1000 && !result.done; i++) {
				g_main_context_iteration(nullptr, TRUE);
			}
			if (result.error != nullptr) {
				g_propagate_error(error, result.error);
			}
			return result.value;
		}
};

TEST_F(DefaultAppsServiceTest, Order)
{
	/* No user default: the registered handler, the first by file name
	   ("browser-b" before "browser."), and a site's own app */
	EXPECT_EQ("browser-b", take(dispatcher_protocol_to_appid("http", "example.org")));
	EXPECT_EQ("webapp", take(dispatcher_protocol_to_appid("http", "www.foo.com")));

	/* The user's choice before registered handlers, after a site's own app */
	ASSERT_TRUE(default_apps_set_user_default("http", "firefox_firefox.desktop", nullptr));
	EXPECT_EQ("firefox_firefox_5751", take(dispatcher_protocol_to_appid("http", "example.org")));
	EXPECT_EQ("webapp", take(dispatcher_protocol_to_appid("http", "www.foo.com")));

	gchar * appid = nullptr;
	const gchar * url = nullptr;
	ASSERT_TRUE(dispatcher_url_to_appid("http://example.org/page", &appid, &url));
	EXPECT_EQ("firefox_firefox_5751", take(appid));
	EXPECT_STREQ("http://example.org/page", url);

	/* Intents keep to their package */
	EXPECT_EQ("intenter", take(dispatcher_protocol_to_appid("intent", "my.android.package")));

	/* Nothing registered: the desktop entries declaring the scheme */
	EXPECT_EQ("com.test.mail_mail_1.0", take(dispatcher_protocol_to_appid("mailto", nullptr)));
	EXPECT_EQ("hidden-foo", take(dispatcher_protocol_to_appid("foo", nullptr)));
	EXPECT_EQ("(null)", take(dispatcher_protocol_to_appid("nothing", nullptr)));
}

TEST_F(DefaultAppsServiceTest, DBus)
{
	GError * error = nullptr;

	GVariant * reply = call("ListHandlers", g_variant_new("(s)", "http"), &error);
	ASSERT_EQ(nullptr, error);
	ASSERT_NE(nullptr, reply);
	std::vector<std::string> handlers;
	GVariantIter * iter = nullptr;
	const gchar * desktop_id = nullptr;
	const gchar * appid = nullptr;
	const gchar * name = nullptr;
	const gchar * icon = nullptr;
	g_variant_get(reply, "(a(ssss))", &iter);
	while (g_variant_iter_loop(iter, "(&s&s&s&s)", &desktop_id, &appid, &name, &icon)) {
		handlers.push_back(std::string(desktop_id) + "|" + appid + "|" + name + "|" + icon);
	}
	g_variant_iter_free(iter);
	g_variant_unref(reply);
	/* Registered first (browser has no entry, so it is not listed), then the entries */
	EXPECT_EQ((std::vector<std::string>{
		"browser-b.desktop|browser-b|Browser B|Browser B",
		"browser-a.desktop|browser-a|Browser A|Browser A",
		"firefox_firefox.desktop|firefox_firefox_5751|Firefox|Firefox",
	}), handlers);

	gboolean userset = TRUE;
	reply = call("GetDefault", g_variant_new("(s)", "http"), &error);
	ASSERT_EQ(nullptr, error);
	g_variant_get(reply, "(&sb)", &desktop_id, &userset);
	/* The registered handler first by file name */
	EXPECT_STREQ("browser-b.desktop", desktop_id);
	EXPECT_FALSE(userset);
	g_variant_unref(reply);

	reply = call("SetDefault", g_variant_new("(ss)", "http", "browser-a.desktop"), &error);
	ASSERT_EQ(nullptr, error);
	g_variant_unref(reply);
	EXPECT_EQ("browser-a.desktop", take(default_apps_get_user_default("http")));

	reply = call("GetDefault", g_variant_new("(s)", "http"), &error);
	ASSERT_EQ(nullptr, error);
	g_variant_get(reply, "(&sb)", &desktop_id, &userset);
	EXPECT_STREQ("browser-a.desktop", desktop_id);
	EXPECT_TRUE(userset);
	g_variant_unref(reply);

	/* An app that does not handle the scheme, or a bad scheme */
	reply = call("SetDefault", g_variant_new("(ss)", "mailto", "browser-a.desktop"), &error);
	EXPECT_EQ(nullptr, reply);
	EXPECT_TRUE(g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS));
	g_clear_error(&error);
	reply = call("ListHandlers", g_variant_new("(s)", "Not A Scheme"), &error);
	EXPECT_EQ(nullptr, reply);
	EXPECT_TRUE(g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS));
	g_clear_error(&error);

	/* Confined apps may neither see nor change them */
	aa_mock_gettask_profile = "com.test.confined_app_1.0";
	reply = call("ListHandlers", g_variant_new("(s)", "http"), &error);
	EXPECT_EQ(nullptr, reply);
	EXPECT_TRUE(g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED));
	g_clear_error(&error);
	reply = call("SetDefault", g_variant_new("(ss)", "http", ""), &error);
	EXPECT_EQ(nullptr, reply);
	EXPECT_TRUE(g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED));
	g_clear_error(&error);
	EXPECT_EQ("browser-a.desktop", take(default_apps_get_user_default("http")));

	aa_mock_gettask_profile = "unconfined";
	reply = call("SetDefault", g_variant_new("(ss)", "http", ""), &error);
	ASSERT_EQ(nullptr, error);
	g_variant_unref(reply);
	EXPECT_EQ("(null)", take(default_apps_get_user_default("http")));
}

int
main (int argc, char ** argv)
{
	make_fixture();
	::testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
