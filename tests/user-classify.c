#include "config.h"

#include <glib.h>

#include "src/user-classify.h"

static void
test_uid_threshold (void)
{
        g_assert_true (user_classify_is_human ((uid_t) MINIMUM_UID,
                                               "ordinary-user",
                                               NULL));
        g_assert_true (user_classify_is_human ((uid_t) MINIMUM_UID + 1,
                                               "ordinary-user",
                                               NULL));

        if (MINIMUM_UID > 0) {
                g_assert_false (user_classify_is_human ((uid_t) MINIMUM_UID - 1,
                                                        "ordinary-user",
                                                        NULL));
        }
}

static void
test_blacklist (void)
{
        const char *blacklisted_users[] = {
                "bin",
                "root",
                "daemon",
                "adm",
                "lp",
                "sync",
                "shutdown",
                "halt",
                "mail",
                "news",
                "uucp",
                "nobody",
                "postgres",
                "pvm",
                "rpm",
                "nfsnobody",
                "pcap",
                "mysql",
                "ftp",
                "games",
                "man",
                "at",
                "gdm",
                "lightdm",
                "gnome-initial-setup",
                "git",
        };

        for (gsize i = 0; i < G_N_ELEMENTS (blacklisted_users); i++) {
                g_test_message ("Testing blacklisted user %s",
                                blacklisted_users[i]);
                g_assert_false (user_classify_is_human ((uid_t) MINIMUM_UID,
                                                        blacklisted_users[i],
                                                        NULL));
        }

        g_assert_true (user_classify_is_human ((uid_t) MINIMUM_UID,
                                               "Root",
                                               NULL));
}

static void
test_shells (void)
{
        const char *invalid_shells[] = {
                "",
                "false",
                "nologin",
                "/bin/false",
                "/sbin/nologin",
                "/usr/sbin/nologin",
                "/some/custom/path/false",
        };

        g_assert_true (user_classify_is_human ((uid_t) MINIMUM_UID,
                                               "ordinary-user",
                                               NULL));
        g_assert_true (user_classify_is_human ((uid_t) MINIMUM_UID,
                                               "ordinary-user",
                                               "/bin/sh"));

        for (gsize i = 0; i < G_N_ELEMENTS (invalid_shells); i++) {
                g_test_message ("Testing invalid shell %s", invalid_shells[i]);
                g_assert_false (user_classify_is_human ((uid_t) MINIMUM_UID,
                                                        "ordinary-user",
                                                        invalid_shells[i]));
        }

#ifdef HAVE_GETUSERSHELL
        g_assert_false (user_classify_is_human ((uid_t) MINIMUM_UID,
                                                "ordinary-user",
                                                "/definitely/not/a/real/shell"));
#endif
}

int
main (int    argc,
      char **argv)
{
        g_test_init (&argc, &argv, NULL);

        g_test_add_func ("/user-classify/uid-threshold", test_uid_threshold);
        g_test_add_func ("/user-classify/blacklist", test_blacklist);
        g_test_add_func ("/user-classify/shells", test_shells);

        return g_test_run ();
}
