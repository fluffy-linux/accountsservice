#include "config.h"

#include <glib.h>

#ifdef HAVE_CRYPT_H
#include <crypt.h>
#else
#include <unistd.h>
#endif

#include "src/crypt-util.h"

static void
assert_password_hash (const char *password)
{
        g_autofree char *hash = hash_password (password);
        const char *verification;

        g_assert_nonnull (hash);
        g_assert_cmpstr (hash, !=, "");
        g_assert_cmpstr (hash, !=, password);

        verification = crypt (password, hash);
        g_assert_nonnull (verification);
        g_assert_cmpstr (verification, ==, hash);

        verification = crypt ("a different password", hash);
        g_assert_nonnull (verification);
        g_assert_cmpstr (verification, !=, hash);
}

static void
test_hash_verification (void)
{
        assert_password_hash ("correct horse battery staple");
        assert_password_hash ("");
        assert_password_hash ("p\xc3\xa4ssw\xc3\xb6rd-\xf0\x9f\x94\x90");
}

static void
test_unique_salts (void)
{
        const char *password = "the same password";
        g_autofree char *first_hash = hash_password (password);
        g_autofree char *second_hash = hash_password (password);

        g_assert_nonnull (first_hash);
        g_assert_nonnull (second_hash);
        g_assert_cmpstr (first_hash, !=, second_hash);
}

int
main (int    argc,
      char **argv)
{
        g_test_init (&argc, &argv, NULL);

        g_test_add_func ("/crypt-util/hash-verification", test_hash_verification);
        g_test_add_func ("/crypt-util/unique-salts", test_unique_salts);

        return g_test_run ();
}
