#include "acds_cred.h"
#include <stdio.h>
int main(int c, char **v) {  /* cred_cli PATH PASS SITE USER PW */
    cred_set_kdf_cost(12);
    CredStore *s = cred_new(v[1]); GError *e = NULL;
    if (!cred_create(s, v[2], &e)) { fprintf(stderr, "%s\n", e->message); return 1; }
    if (!cred_add(s, v[3], "", v[4], v[5], "", "", &e)) { fprintf(stderr, "%s\n", e->message); return 1; }
    return 0;
}
