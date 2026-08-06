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

int
main (int    argc,
      char **argv)
{
        g_test_init (&argc, &argv, NULL);

        g_test_add_func ("/extensions/interface-filtering", test_interface_filtering);

        return g_test_run ();
}
