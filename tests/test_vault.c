#include "acds_vault.h"
#include <gio/gio.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
static int fails = 0;
#define CHECK(c, m) do { if (c) printf("PASS %s\n", m); else { printf("FAIL %s\n", m); fails++; } } while (0)
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    guint8 k1[32], k2[32]; memset(k1, 1, 32); memset(k2, 2, 32);
    GError *e = NULL;
    GPtrArray *a = av_vault_read(argv[1], k1, &e);          /* the real key is in vault.key; k1 is wrong */
    CHECK(a == NULL && e && e->code == G_IO_ERROR_PERMISSION_DENIED, "wrong key -> locked"); g_clear_error(&e);
    AvConfig *c = av_config_new(); guint8 key[32];
    CHECK(av_key_get(c, key), "master key available");
    a = av_vault_read(argv[1], key, &e);
    CHECK(a != NULL, "right key opens vault");
    gboolean have_file = FALSE, have_rep = FALSE, have_log = FALSE;
    for (guint i = 0; a && i < a->len; i++) { AvEntry *x = a->pdata[i]; if (!strcmp(x->name, "file")) have_file = TRUE; if (!strcmp(x->name, "report.txt")) have_rep = TRUE; if (!strcmp(x->name, "analysis.log")) have_log = TRUE; }
    CHECK(have_file && have_rep && have_log, "vault holds file + report + log");
    if (a) g_ptr_array_free(a, TRUE);
    /* tamper */
    gchar *d; gsize n; g_file_get_contents(argv[1], &d, &n, NULL); d[n / 2] ^= 0x40;
    g_file_set_contents("/tmp/av/tampered.avault", d, n, NULL);
    a = av_vault_read("/tmp/av/tampered.avault", key, &e);
    CHECK(a == NULL, "bit-flip is detected (GCM tag)"); g_clear_error(&e);
    /* plaintext must not appear in the container */
    CHECK(!g_strstr_len(d, n, "ELF"), "no plaintext ELF magic visible in sealed file") ;
    /* export */
    unlink("/tmp/av/exported.bin");
    CHECK(av_vault_export(argv[1], key, "file", "/tmp/av/exported.bin", &e), "export succeeds");
    struct stat st; stat("/tmp/av/exported.bin", &st);
    CHECK((st.st_mode & 0111) == 0, "exported file has no exec bit");
    CHECK(!av_vault_export(argv[1], key, "file", "/tmp/av/exported.bin", &e), "export refuses to overwrite"); g_clear_error(&e);
    CHECK(!av_vault_export(argv[1], key, "nope", "/tmp/av/exported2.bin", &e), "unknown entry fails"); g_clear_error(&e);
    /* round trip incl. empty entry and big entry */
    AvEntry en[2]; en[0].name = "empty"; en[0].data = (guint8 *)g_strdup(""); en[0].len = 0;
    en[1].name = "big"; en[1].len = 5 << 20; en[1].data = g_malloc0(en[1].len);
    CHECK(av_vault_write("/tmp/av/rt.avault", k2, en, 2, &e), "write 5MB + empty");
    a = av_vault_read("/tmp/av/rt.avault", k2, &e);
    CHECK(a && a->len == 2 && ((AvEntry *)a->pdata[1])->len == (5u << 20), "round-trip sizes");
    printf("%s\n", fails ? "SOME FAILED" : "ALL PASSED");
    return fails != 0;
}
