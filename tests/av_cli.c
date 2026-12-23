/* av_cli: run the vault pipeline on one file.  usage: av_cli [--ram] [--ghidra-all] [--no-sandbox] FILE [NAME] */
#include "acds_vault.h"
#include <stdio.h>
#include <string.h>
static void logcb(AvJob *j, const char *l, gpointer u) { (void)j; (void)u; printf("%s\n", l); fflush(stdout); }
int main(int argc, char **argv) {
    AvConfig *c = av_config_new(); AvDlMode mode = AV_DL_SEALED; const char *file = NULL, *name = NULL;
    const char *vd = g_getenv("AV_VAULT_DIR"); if (vd) { g_free(c->vault_dir); c->vault_dir = g_strdup(vd); }
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--ram")) mode = AV_DL_RAM;
        else if (!strcmp(argv[i], "--ghidra-all")) c->ghidra_all = TRUE;
        else if (!strcmp(argv[i], "--no-sandbox")) c->require_sandbox = FALSE;
        else if (!strcmp(argv[i], "--no-ghidra")) { g_free(c->ghidra_dir); c->ghidra_dir = g_strdup(""); }
        else if (!file) file = argv[i]; else name = argv[i];
    }
    if (!file) { fprintf(stderr, "usage\n"); return 2; }
    AvJob *j = av_job_new(name ? name : file, "cli.test", "file://cli", mode);
    j->log_cb = logcb;
    char *st = av_job_staging_path(j, c);
    gchar *d; gsize n; g_file_get_contents(file, &d, &n, NULL); g_file_set_contents(st, d, n, NULL);
    av_job_run(j, c);
    printf("\nRESULT %s | %s | vault=%s\n", av_verdict_name(j->verdict), j->summary, j->vault_path ? j->vault_path : "-");
    return j->verdict == AV_V_DANGEROUS ? 10 : j->verdict == AV_V_SUSPICIOUS ? 11 : j->verdict == AV_V_ERROR ? 12 : 0;
}
