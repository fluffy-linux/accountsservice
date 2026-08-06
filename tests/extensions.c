#include <gio/gio.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <unistd.h>

#include "src/extensions.c"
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

int
main (int    argc,
      char **argv)
{
        g_test_init (&argc, &argv, NULL);

        g_test_add_func ("/extensions/interface-filtering", test_interface_filtering);
        g_test_add_func ("/extensions/first-interface-wins", test_first_interface_wins);

        return g_test_run ();
}
