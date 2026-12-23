#include "acds_cred.h"
#include <gio/gio.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
static int fails = 0, passes = 0;
#define CHECK(c, m) do { if (c) { passes++; printf("PASS %s\n", m); } else { fails++; printf("FAIL %s\n", m); } } while (0)
int main(void) {
    cred_set_kdf_cost(10);
    char *dir = g_dir_make_tmp("credtest-XXXXXX", NULL);
    char *path = g_build_filename(dir, "sub", "logins.avlt", NULL);
    GError *e = NULL;
    CredStore *s = cred_new(path);
    CHECK(!cred_exists(s), "no vault yet");
    CHECK(!cred_create(s, "short", &e) && e, "short passphrase refused"); g_clear_error(&e);
    CHECK(cred_create(s, "correct horse battery staple", &e), "create vault");
    struct stat st; stat(path, &st);
    CHECK((st.st_mode & 0777) == 0600, "vault file is 0600");
    CHECK(cred_unlocked(s) && cred_list(s) && cred_list(s)->len == 0, "unlocked and empty after create");
    CredEntry *a = cred_add(s, "Example.com", "Example", "alice@example.com", "S3cretPassw0rd!xyz", "https://example.com/login", "note", &e);
    CHECK(a && !strcmp(a->site, "example.com"), "add entry, site normalised");
    CredEntry *b = cred_add(s, "accounts.google.com", NULL, "bob", "pw-bob-123456", NULL, NULL, &e);
    CHECK(b && !strcmp(b->label, "accounts.google.com"), "label defaults to site");
    char *b_id = g_strdup(b->id);
    CHECK(!cred_add(s, "https://evil.com/x", NULL, "u", "p", NULL, NULL, &e), "site with scheme/path refused"); g_clear_error(&e);
    gchar *raw; gsize rl; g_file_get_contents(path, &raw, &rl, NULL);
    CHECK(!g_strstr_len(raw, rl, "alice@example.com") && !g_strstr_len(raw, rl, "S3cretPassw0rd") && !g_strstr_len(raw, rl, "example.com"), "no plaintext user/password/site in file");
    g_free(raw);
    cred_lock(s);
    CHECK(!cred_unlocked(s) && cred_list(s) == NULL, "locked: list is NULL");
    CHECK(!cred_add(s, "x.com", NULL, "u", "p", NULL, NULL, &e), "cannot add while locked"); g_clear_error(&e);
    CHECK(!cred_unlock(s, "wrong passphrase 1", &e) && e && e->code == G_IO_ERROR_PERMISSION_DENIED, "wrong passphrase refused"); g_clear_error(&e);
    CHECK(!cred_unlock(s, "wrong passphrase 2", &e), "second wrong"); g_clear_error(&e);
    CHECK(!cred_unlock(s, "wrong passphrase 3", &e), "third wrong"); g_clear_error(&e);
    CHECK(cred_lockout_seconds(s) > 0, "lockout after 3 failures");
    CHECK(!cred_unlock(s, "correct horse battery staple", &e) && e && e->code == G_IO_ERROR_BUSY, "correct passphrase refused during lockout"); g_clear_error(&e);
    sleep(3);
    CHECK(cred_unlock(s, "correct horse battery staple", &e), "unlock after the wait");
    CHECK(cred_list(s)->len == 2, "entries survive lock/unlock");
    cred_free(s);

    s = cred_new(path);
    CHECK(cred_exists(s) && !cred_unlocked(s), "fresh store sees existing file, locked");
    CHECK(cred_unlock(s, "correct horse battery staple", &e), "unlock from disk in a new store");
    CredEntry *a2 = NULL; for (guint i = 0; i < cred_list(s)->len; i++) { CredEntry *x = cred_list(s)->pdata[i]; if (!strcmp(x->site, "example.com")) a2 = x; }
    CHECK(a2 && !strcmp(a2->password, "S3cretPassw0rd!xyz") && !strcmp(a2->username, "alice@example.com") && !strcmp(a2->notes, "note"), "all fields round-trip");

    /* matching */
    struct { const char *site, *host; int want; } T[] = {
        {"example.com", "example.com", 1}, {"example.com", "www.example.com", 1}, {"example.com", "a.b.example.com", 1},
        {"example.com", "evilexample.com", 0}, {"example.com", "example.com.evil.com", 0}, {"example.com", "examp1e.com", 0},
        {"example.com", "EXAMPLE.COM.", 1}, {"accounts.google.com", "google.com", 0}, {"accounts.google.com", "mail.google.com", 0},
        {"accounts.google.com", "x.accounts.google.com", 1}, {"example.com", "xn--exmple-cua.com", 0}, {"3.4", "1.2.3.4", 0},
        {"example.com", "", 0}, {"", "example.com", 0}, {"localhost", "localhost", 1}, {"example.com", "\xc3\xa9xample.com", 0},
    };
    for (guint i = 0; i < G_N_ELEMENTS(T); i++) {
        char *m = g_strdup_printf("host match '%s' vs '%s' = %d", T[i].site, T[i].host, T[i].want);
        CHECK(cred_host_matches(T[i].site, T[i].host) == T[i].want, m); g_free(m);
    }
    gboolean insecure; GPtrArray *m;
    struct { const char *url; guint want; int insec; } U[] = {
        {"https://example.com/login", 1, 0}, {"https://www.example.com:8443/x?y=1", 1, 0}, {"http://example.com/login", 0, 1},
        {"https://example.com@evil.com/", 0, 0}, {"https://evil.com/?u=example.com", 0, 0}, {"https://evil.com/example.com/", 0, 0},
        {"ftp://example.com/", 0, 0}, {"about:blank", 0, 0}, {"https://accounts.google.com/signin", 1, 0}, {"https://google.com/", 0, 0},
    };
    for (guint i = 0; i < G_N_ELEMENTS(U); i++) {
        m = cred_match(s, U[i].url, &insecure);
        char *msg = g_strdup_printf("url match %s -> %u entries (insecure=%d)", U[i].url, U[i].want, U[i].insec);
        CHECK(m->len == U[i].want && insecure == U[i].insec, msg); g_free(msg); g_ptr_array_free(m, TRUE);
    }
    cred_add(s, "localhost", "dev", "dev", "devpw-123456", NULL, NULL, &e);
    m = cred_match(s, "http://localhost:8099/login", &insecure);
    CHECK(m->len == 1 && !insecure, "http allowed for localhost only"); g_ptr_array_free(m, TRUE);

    /* update / delete / manual flag */
    CHECK(cred_update(s, a2->id, NULL, "Ex", "alice2", "newpass-12345-abc", NULL, NULL, TRUE, &e), "update entry");
    char *id_del = g_strdup(b_id);
    CHECK(cred_delete(s, id_del, &e), "delete entry");
    cred_free(s);
    char *bak = g_strdup_printf("%s.bak", path);
    CHECK(g_file_test(bak, G_FILE_TEST_EXISTS), "previous generation kept as .bak");
    s = cred_new(path); cred_unlock(s, "correct horse battery staple", &e);
    CHECK(cred_list(s)->len == 2 && !cred_find(s, id_del), "delete persisted");
    CredEntry *u = NULL; for (guint i = 0; i < cred_list(s)->len; i++) { CredEntry *x = cred_list(s)->pdata[i]; if (!strcmp(x->site, "example.com")) u = x; }
    CHECK(u && !strcmp(u->username, "alice2") && u->no_autofill, "update + no_autofill persisted");

    /* change passphrase */
    CHECK(!cred_change_passphrase(s, "not the passphrase", "another long passphrase 9", &e), "change with wrong old refused"); g_clear_error(&e);
    CHECK(!cred_change_passphrase(s, "correct horse battery staple", "short", &e), "change to short refused"); g_clear_error(&e);
    CHECK(cred_change_passphrase(s, "correct horse battery staple", "another long passphrase 9", &e), "change passphrase");
    cred_free(s);
    s = cred_new(path);
    CHECK(!cred_unlock(s, "correct horse battery staple", &e), "old passphrase no longer works"); g_clear_error(&e);
    CHECK(cred_unlock(s, "another long passphrase 9", &e) && cred_list(s)->len == 2, "new passphrase works, data intact");
    cred_free(s);

    /* tamper */
    gchar *d; gsize n; g_file_get_contents(path, &d, &n, NULL);
    d[n - 5] ^= 1; g_file_set_contents(path, d, n, NULL);
    s = cred_new(path);
    CHECK(!cred_unlock(s, "another long passphrase 9", &e), "tampered file is refused"); g_clear_error(&e);
    cred_free(s);
    d[n - 5] ^= 1; d[10] ^= 0x40; g_file_set_contents(path, d, n, NULL);
    s = cred_new(path);
    CHECK(!cred_unlock(s, "another long passphrase 9", &e), "tampered KDF header is refused"); g_clear_error(&e);
    cred_free(s);

    /* idle auto-lock helper */
    d[10] ^= 0x40; g_file_set_contents(path, d, n, NULL);
    s = cred_new(path); cred_unlock(s, "another long passphrase 9", &e);
    CHECK(!cred_idle_expired(s, 60), "not idle yet");
    g_usleep(1200000);
    CHECK(cred_idle_expired(s, 1), "idle expiry detected");
    cred_touch(s);
    CHECK(!cred_idle_expired(s, 1), "touch resets idle timer");
    cred_free(s);

    /* generator + strength */
    int bad = 0; GHashTable *seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (int i = 0; i < 200; i++) {
        char *p = cred_generate(20, i % 2); size_t l = strlen(p);
        int lo = 0, up = 0, dg = 0, sy = 0;
        for (char *c = p; *c; c++) { if (strchr("0O1lI", *c)) bad++; if (g_ascii_islower(*c)) lo = 1; else if (g_ascii_isupper(*c)) up = 1; else if (g_ascii_isdigit(*c)) dg = 1; else sy = 1; }
        if (l != 20 || !lo || !up || !dg || ((i % 2) && !sy) || (!(i % 2) && sy)) bad++;
        g_hash_table_add(seen, p);
    }
    CHECK(bad == 0, "generator: length, classes, no look-alike characters, symbols only on request");
    CHECK(g_hash_table_size(seen) == 200, "generator: 200 distinct passwords");
    CHECK(!strcmp(cred_strength("abc"), "too short") && !strcmp(cred_strength("password12345"), "weak") && !strcmp(cred_strength("correct horse battery staple"), "strong")
          && !strcmp(cred_strength("Summer2024!"), "fair"), "strength labels");
    printf("== %d passed, %d failed ==\n", passes, fails);
    return fails != 0;
}
