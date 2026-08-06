#include <glib.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>

#define fgetpwent accountsservice_fgetpwent
#include "src/fgetpwent.c"

static FILE *
stream_from_string (const char *contents)
{
        FILE *stream;
        gsize length = strlen (contents);

        stream = tmpfile ();
        g_assert_nonnull (stream);
        g_assert_cmpuint (fwrite (contents, 1, length, stream), ==, length);
        g_assert_cmpint (fflush (stream), ==, 0);
        rewind (stream);

        return stream;
}

static void
assert_passwd_entry (const struct passwd *entry,
                     const char          *name,
                     const char          *password,
                     uid_t                uid,
                     gid_t                gid,
                     const char          *gecos,
                     const char          *directory,
                     const char          *shell)
{
        g_assert_nonnull (entry);
        g_assert_cmpstr (entry->pw_name, ==, name);
        g_assert_cmpstr (entry->pw_passwd, ==, password);
        g_assert_cmpuint (entry->pw_uid, ==, uid);
        g_assert_cmpuint (entry->pw_gid, ==, gid);
        g_assert_cmpstr (entry->pw_gecos, ==, gecos);
        g_assert_cmpstr (entry->pw_dir, ==, directory);
        g_assert_cmpstr (entry->pw_shell, ==, shell);
}

static void
test_valid_entry (void)
{
        FILE *stream = stream_from_string (
                "alice:x:1000:1001:Alice Example:/home/alice:/bin/bash\n");

        assert_passwd_entry (fgetpwent (stream),
                             "alice", "x", 1000, 1001,
                             "Alice Example", "/home/alice", "/bin/bash");
        g_assert_null (fgetpwent (stream));
        g_assert_cmpint (fclose (stream), ==, 0);
}

static void
test_empty_fields (void)
{
        FILE *stream = stream_from_string ("empty::0:0:::\n");

        assert_passwd_entry (fgetpwent (stream),
                             "empty", "", 0, 0, "", "", "");
        g_assert_null (fgetpwent (stream));
        g_assert_cmpint (fclose (stream), ==, 0);
}

static void
test_skips_comments_and_blank_lines (void)
{
        FILE *stream = stream_from_string (
                "\n"
                "   \n"
                "# comment\n"
                "   # indented comment\n"
                "   bob:*:42:43:Bob:/srv/bob:/bin/sh\n");

        assert_passwd_entry (fgetpwent (stream),
                             "bob", "*", 42, 43,
                             "Bob", "/srv/bob", "/bin/sh");
        g_assert_null (fgetpwent (stream));
        g_assert_cmpint (fclose (stream), ==, 0);
}

static void
test_skips_malformed_entries (void)
{
        FILE *stream = stream_from_string (
                "missing-fields:x:1000\n"
                "bad-uid:x:not-a-number:1000:Bad:/home/bad:/bin/sh\n"
                "trailing-uid:x:10x:1000:Bad:/home/bad:/bin/sh\n"
                "overflow-uid:x:18446744073709551616:1000:Bad:/home/bad:/bin/sh\n"
                "bad-gid:x:1000:not-a-number:Bad:/home/bad:/bin/sh\n"
                "trailing-gid:x:1000:10x:Bad:/home/bad:/bin/sh\n"
                "missing-gecos-colon:x:1000:1000:Bad\n"
                "missing-home-colon:x:1000:1000:Bad:/home/bad\n"
                "valid:x:2000:2001:Valid:/home/valid:/bin/sh\n");

        assert_passwd_entry (fgetpwent (stream),
                             "valid", "x", 2000, 2001,
                             "Valid", "/home/valid", "/bin/sh");
        g_assert_null (fgetpwent (stream));
        g_assert_cmpint (fclose (stream), ==, 0);
}

static void
test_multiple_entries (void)
{
        FILE *stream = stream_from_string (
                "first:x:1000:1000:First:/home/first:/bin/sh\n"
                "second:!:1001:1002:Second:/home/second:/bin/bash\n");

        assert_passwd_entry (fgetpwent (stream),
                             "first", "x", 1000, 1000,
                             "First", "/home/first", "/bin/sh");
        assert_passwd_entry (fgetpwent (stream),
                             "second", "!", 1001, 1002,
                             "Second", "/home/second", "/bin/bash");
        g_assert_null (fgetpwent (stream));
        g_assert_cmpint (fclose (stream), ==, 0);
}

static void
test_long_entry (void)
{
        g_autofree char *gecos = g_strnfill (4096, 'a');
        g_autofree char *contents = g_strdup_printf (
                "long:x:1234:5678:%s:/home/long:/bin/sh\n", gecos);
        FILE *stream = stream_from_string (contents);

        assert_passwd_entry (fgetpwent (stream),
                             "long", "x", 1234, 5678,
                             gecos, "/home/long", "/bin/sh");
        g_assert_null (fgetpwent (stream));
        g_assert_cmpint (fclose (stream), ==, 0);
}

int
main (int    argc,
      char **argv)
{
        g_test_init (&argc, &argv, NULL);

        g_test_add_func ("/fgetpwent/valid-entry", test_valid_entry);
        g_test_add_func ("/fgetpwent/empty-fields", test_empty_fields);
        g_test_add_func ("/fgetpwent/skip/comments-and-blank-lines",
                         test_skips_comments_and_blank_lines);
        g_test_add_func ("/fgetpwent/skip/malformed-entries",
                         test_skips_malformed_entries);
        g_test_add_func ("/fgetpwent/multiple-entries", test_multiple_entries);
        g_test_add_func ("/fgetpwent/long-entry", test_long_entry);

        return g_test_run ();
}
