#include <gio/gio.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <unistd.h>

#include "src/extensions.c"

static void
remove_tree (const char *path)
{
        GDir *directory;
        const char *name;

        if (g_file_test (path, G_FILE_TEST_IS_SYMLINK) ||
            !g_file_test (path, G_FILE_TEST_IS_DIR)) {
                g_assert_cmpint (g_remove (path), ==, 0);
                return;
        }

        directory = g_dir_open (path, 0, NULL);
        g_assert_nonnull (directory);

        while ((name = g_dir_read_name (directory)) != NULL) {
                g_autofree char *child = g_build_filename (path, name, NULL);

                remove_tree (child);
        }

        g_dir_close (directory);
        g_assert_cmpint (g_rmdir (path), ==, 0);
}

static GDBusNodeInfo *
node_info_from_xml (const char *xml)
{
        GDBusNodeInfo *node;

        g_autoptr (GError) error = NULL;

        node = g_dbus_node_info_new_for_xml (xml, &error);
        g_assert_no_error (error);
        g_assert_nonnull (node);

        return node;
}

static void
test_interface_filtering (void)
{
        const char *xml =
                "<node>"
                "  <interface name='com.example.Valid'>"
                "    <annotation name='org.freedesktop.Accounts.VendorExtension' value='true'/>"
                "    <property name='Enabled' type='b' access='readwrite'/>"
                "  </interface>"
                "  <interface name='com.example.Unannotated'>"
                "    <property name='Enabled' type='b' access='read'/>"
                "  </interface>"
                "  <interface name='com.example.WithMethod'>"
                "    <annotation name='org.freedesktop.Accounts.VendorExtension' value='true'/>"
                "    <method name='DoSomething'/>"
                "  </interface>"
                "  <interface name='com.example.WithSignal'>"
                "    <annotation name='org.freedesktop.Accounts.VendorExtension' value='true'/>"
                "    <signal name='SomethingHappened'/>"
                "  </interface>"
                "</node>";

        g_autoptr (GDBusNodeInfo) node = node_info_from_xml (xml);
        g_autoptr (GHashTable) interfaces = g_hash_table_new_full (
                g_str_hash,
                g_str_equal,
                g_free,
                (GDestroyNotify) g_dbus_interface_info_unref);

        for (gsize i = 0; node->interfaces[i] != NULL; i++) {
                daemon_maybe_add_extension_interface (interfaces, node->interfaces[i]);
        }

        g_assert_cmpuint (g_hash_table_size (interfaces), ==, 1);
        g_assert_true (g_hash_table_contains (interfaces, "com.example.Valid"));
        g_assert_false (g_hash_table_contains (interfaces, "com.example.Unannotated"));
        g_assert_false (g_hash_table_contains (interfaces, "com.example.WithMethod"));
        g_assert_false (g_hash_table_contains (interfaces, "com.example.WithSignal"));
}

static void
test_first_interface_wins (void)
{
        const char *first_xml =
                "<node><interface name='com.example.Duplicate'>"
                "<annotation name='org.freedesktop.Accounts.VendorExtension' value='true'/>"
                "<property name='First' type='s' access='read'/>"
                "</interface></node>";
        const char *second_xml =
                "<node><interface name='com.example.Duplicate'>"
                "<annotation name='org.freedesktop.Accounts.VendorExtension' value='true'/>"
                "<property name='Second' type='s' access='read'/>"
                "</interface></node>";

        g_autoptr (GDBusNodeInfo) first = node_info_from_xml (first_xml);
        g_autoptr (GDBusNodeInfo) second = node_info_from_xml (second_xml);
        g_autoptr (GHashTable) interfaces = g_hash_table_new_full (
                g_str_hash,
                g_str_equal,
                g_free,
                (GDestroyNotify) g_dbus_interface_info_unref);
        GDBusInterfaceInfo *stored;

        daemon_maybe_add_extension_interface (interfaces, first->interfaces[0]);
        daemon_maybe_add_extension_interface (interfaces, second->interfaces[0]);

        g_assert_cmpuint (g_hash_table_size (interfaces), ==, 1);
        stored = g_hash_table_lookup (interfaces, "com.example.Duplicate");
        g_assert_nonnull (stored);
        g_assert_cmpstr (stored->properties[0]->name, ==, "First");
        g_assert_null (stored->properties[1]);
}

static void
create_extension (const char *data_dir,
                  const char *filename,
                  const char *xml)
{
        g_autofree char *interface_dir = NULL;
        g_autofree char *interface_file = NULL;
        g_autofree char *link_dir = NULL;
        g_autofree char *link_path = NULL;
        g_autofree char *link_target = NULL;

        interface_dir = g_build_filename (data_dir, "dbus-1", "interfaces", NULL);
        link_dir = g_build_filename (data_dir, "accountsservice", "interfaces", NULL);
        g_assert_cmpint (g_mkdir_with_parents (interface_dir, 0700), ==, 0);
        g_assert_cmpint (g_mkdir_with_parents (link_dir, 0700), ==, 0);

        interface_file = g_build_filename (interface_dir, filename, NULL);
        g_assert_true (g_file_set_contents (interface_file, xml, -1, NULL));

        link_path = g_build_filename (link_dir, filename, NULL);
        link_target = g_build_filename ("..", "..", "dbus-1", "interfaces", filename, NULL);
        g_assert_cmpint (symlink (link_target, link_path), ==, 0);
}

static void
test_read_extension_directories (void)
{
        const char *preferred_xml =
                "<node><interface name='com.example.FromDisk'>"
                "<annotation name='org.freedesktop.Accounts.VendorExtension' value='true'/>"
                "<property name='Preferred' type='s' access='read'/>"
                "</interface></node>";
        const char *fallback_xml =
                "<node><interface name='com.example.FromDisk'>"
                "<annotation name='org.freedesktop.Accounts.VendorExtension' value='true'/>"
                "<property name='Fallback' type='s' access='read'/>"
                "</interface></node>";
        g_autofree char *root_dir = NULL;
        g_autofree char *preferred_dir = NULL;
        g_autofree char *fallback_dir = NULL;
        g_autofree char *data_dirs = NULL;

        g_auto (GStrv) directories = NULL;
        g_autoptr (GHashTable) interfaces = NULL;
        GDBusInterfaceInfo *stored;

        root_dir = g_dir_make_tmp ("accountsservice-extensions-XXXXXX", NULL);
        g_assert_nonnull (root_dir);
        preferred_dir = g_build_filename (root_dir, "preferred", NULL);
        fallback_dir = g_build_filename (root_dir, "fallback", NULL);

        create_extension (preferred_dir, "com.example.FromDisk.xml", preferred_xml);
        create_extension (fallback_dir, "com.example.FromDisk.xml", fallback_xml);

        data_dirs = g_strjoin (G_SEARCHPATH_SEPARATOR_S,
                               preferred_dir,
                               fallback_dir,
                               NULL);
        g_assert_true (g_setenv ("XDG_DATA_DIRS", data_dirs, TRUE));

        interfaces = daemon_read_extension_ifaces (&directories);

        g_assert_cmpuint (g_hash_table_size (interfaces), ==, 1);
        stored = g_hash_table_lookup (interfaces, "com.example.FromDisk");
        g_assert_nonnull (stored);
        g_assert_cmpstr (stored->properties[0]->name, ==, "Preferred");
        g_assert_cmpuint (g_strv_length (directories), ==, 2);
        g_assert_true (g_str_has_prefix (directories[0], preferred_dir));
        g_assert_true (g_str_has_prefix (directories[1], fallback_dir));

        g_unsetenv ("XDG_DATA_DIRS");
        remove_tree (root_dir);
}

static void
test_invalid_extension_file (void)
{
        g_autofree char *directory = NULL;
        g_autofree char *filename = NULL;

        g_autoptr (GHashTable) interfaces = g_hash_table_new_full (
                g_str_hash,
                g_str_equal,
                g_free,
                (GDestroyNotify) g_dbus_interface_info_unref);

        directory = g_dir_make_tmp ("accountsservice-invalid-extension-XXXXXX", NULL);
        g_assert_nonnull (directory);
        filename = g_build_filename (directory, "invalid.xml", NULL);
        g_assert_true (g_file_set_contents (filename, "<not-valid", -1, NULL));

        g_test_expect_message (NULL,
                               G_LOG_LEVEL_WARNING,
                               "*Failed to parse file*invalid.xml*");
        daemon_read_extension_file (interfaces, filename);
        g_test_assert_expected_messages ();
        g_assert_cmpuint (g_hash_table_size (interfaces), ==, 0);

        remove_tree (directory);
}

int
main (int    argc,
      char **argv)
{
        g_test_init (&argc, &argv, NULL);

        g_test_add_func ("/extensions/interface-filtering", test_interface_filtering);
        g_test_add_func ("/extensions/first-interface-wins", test_first_interface_wins);
        g_test_add_func ("/extensions/read-directories", test_read_extension_directories);
        g_test_add_func ("/extensions/invalid-file", test_invalid_extension_file);

        return g_test_run ();
}
