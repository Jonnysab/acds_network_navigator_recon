/*
 * Copyright (c) 2026 2027 [Jonathan Sabourin Prop. /  Next Level Labs (Canada Inc.) ]
 *.All Rights Reserved.
 *
 * Licensed under the Custom Non-Commercial & Civil Critical Infrastructure License.
 * Free use is strictly limited to personal hobbyists, accredited academic
 * institutions, and approved Civil Critical Infrastructure operators.
 *
 * Telecoms, 5G vendors, military/defense, general government, and commercial
 * entities require a separate paid commercial license.
 *
 * See the LICENSE file in the project root for full terms and disclaimers.
 */

/* acds_options_ui.inc - v16.2
 * The old "Browser Options" and "Security Profiler Matrix" menus, now a page of the config drawer ("Options").
 * Session exempt domains are managed here instead of in a pop-up text dialog. */

static void on_exempt_current_domain_clicked(GtkWidget *btn, gpointer data);
static void on_toggle_inspector(GtkWidget *mi, gpointer data);
static GtkWidget *about_build_options_section(BrowserApp *app);
static void about_options_refresh(void);

static struct {
    BrowserApp *app;
    GtkWidget *rb[3], *js_chk, *sec_msg;
    GtkWidget *ex_list, *ex_entry, *ex_del, *ex_msg;
    guint ex_arm;
    gboolean upd;
} O;

/* ------------------------------------------------------------- security profile */
static void opt_sync_security(void) {
    if (!O.app || !O.rb[0]) return;
    O.upd = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(O.rb[O.app->security_mode]), TRUE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(O.js_chk), O.app->javascript_globally_enabled);
    O.upd = FALSE;
}
static void opt_on_level(GtkToggleButton *b, gpointer d) {
    if (O.upd || !gtk_toggle_button_get_active(b)) return;
    SecurityLevel lv = (SecurityLevel)GPOINTER_TO_INT(d);
    set_global_security_level(O.app, lv);
    static const char *m[] = { "Strict isolation is on: scripts are off in every tab (tabs reloaded).",
                               "Hardened protocol is on: scripts run under monitoring (tabs reloaded).",
                               "Standard low-risk profile is on (tabs reloaded)." };
    gtk_label_set_text(GTK_LABEL(O.sec_msg), m[lv]);
}
static void opt_on_js(GtkToggleButton *b, gpointer d) {
    if (O.upd) return;
    if (gtk_toggle_button_get_active(b) != O.app->javascript_globally_enabled) {
        on_toggle_javascript_engine(NULL, O.app);
        gtk_label_set_text(GTK_LABEL(O.sec_msg), O.app->javascript_globally_enabled ? "JavaScript runtime is on (monitored)." : "JavaScript runtime is suspended in every tab.");
    }
}

/* ------------------------------------------------------------- exempt domains */
static void opt_ex_msg(const char *m) { gtk_label_set_text(GTK_LABEL(O.ex_msg), m); }
static char **opt_ex_read(void) {
    char *txt = NULL;
    GPtrArray *a = g_ptr_array_new_with_free_func(g_free);
    if (g_file_get_contents(EXEMPTIONS_FILE, &txt, NULL, NULL)) {
        char **ln = g_strsplit(txt, "\n", -1);
        for (char **p = ln; *p; p++) {
            char *h = g_strstrip(g_strdup(*p));
            gboolean dup = !*h;
            for (guint i = 0; !dup && i < a->len; i++) if (!g_ascii_strcasecmp(a->pdata[i], h)) dup = TRUE;
            if (dup) g_free(h); else g_ptr_array_add(a, h);
        }
        g_strfreev(ln); g_free(txt);
    }
    g_ptr_array_add(a, NULL);
    return (char **)g_ptr_array_free(a, FALSE);
}
static void opt_ex_write(char **hosts, const char *skip) {
    GString *s = g_string_new(NULL);
    for (char **p = hosts; *p; p++) if (!skip || g_ascii_strcasecmp(*p, skip)) g_string_append_printf(s, "%s\n", *p);
    mkdir_p(ACDS_BASE_DIR);
    g_file_set_contents(EXEMPTIONS_FILE, s->str, -1, NULL);
    g_chmod(EXEMPTIONS_FILE, 0600);
    g_string_free(s, TRUE);
}
static void opt_ex_refresh(void) {
    GList *kids = gtk_container_get_children(GTK_CONTAINER(O.ex_list));
    for (GList *k = kids; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(kids);
    char **h = opt_ex_read();
    guint n = 0;
    for (char **p = h; *p; p++, n++) {
        GtkWidget *row = gtk_list_box_row_new(), *l = gtk_label_new(*p);
        gtk_label_set_xalign(GTK_LABEL(l), 0);
        gtk_container_add(GTK_CONTAINER(row), l);
        g_object_set_data_full(G_OBJECT(row), "host", g_strdup(*p), g_free);
        gtk_list_box_insert(GTK_LIST_BOX(O.ex_list), row, -1);
    }
    if (!n) {
        GtkWidget *row = gtk_list_box_row_new(), *l = gtk_label_new("No exempt domains yet. Add the current site, or type a host name below.");
        gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
        gtk_container_add(GTK_CONTAINER(row), l);
        gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);
        gtk_list_box_insert(GTK_LIST_BOX(O.ex_list), row, -1);
    }
    g_strfreev(h);
    gtk_widget_show_all(O.ex_list);
}
static gboolean opt_ex_disarm(gpointer d) { O.ex_arm = 0; gtk_button_set_label(GTK_BUTTON(O.ex_del), "Remove"); return G_SOURCE_REMOVE; }
static void opt_ex_remove(GtkButton *b, gpointer d) {
    GtkListBoxRow *r = gtk_list_box_get_selected_row(GTK_LIST_BOX(O.ex_list));
    const char *host = r ? g_object_get_data(G_OBJECT(r), "host") : NULL;
    if (!host) { opt_ex_msg("Select a domain in the list first."); return; }
    if (!O.ex_arm) {
        gtk_button_set_label(b, "Sure?");
        opt_ex_msg("Press Remove again to take this domain off the list.");
        O.ex_arm = g_timeout_add(4000, opt_ex_disarm, NULL);
        return;
    }
    g_source_remove(O.ex_arm); opt_ex_disarm(NULL);
    char *gone = g_strdup(host), **h = opt_ex_read();
    opt_ex_write(h, gone);
    g_strfreev(h);
    char *m = g_strdup_printf("Removed %s.", gone);
    opt_ex_refresh(); opt_ex_msg(m);
    g_free(m); g_free(gone);
}
static void opt_ex_add(GtkWidget *w, gpointer d) {
    char *host = g_strstrip(g_ascii_strdown(gtk_entry_get_text(GTK_ENTRY(O.ex_entry)), -1));
    if (!*host || strchr(host, '/') || strchr(host, ' ') || !strchr(host, '.')) {
        if (!strcmp(host, "localhost")) goto ok;
        opt_ex_msg("Type a host name such as example.com (no http://, no slashes).");
        g_free(host); return;
    }
ok:;
    char **h = opt_ex_read();
    gboolean dup = FALSE;
    for (char **p = h; *p; p++) if (!g_ascii_strcasecmp(*p, host)) dup = TRUE;
    g_strfreev(h);
    if (dup) opt_ex_msg("That domain is already on the list.");
    else {
        mkdir_p(ACDS_BASE_DIR);
        FILE *f = fopen(EXEMPTIONS_FILE, "a");
        if (f) { fprintf(f, "%s\n", host); fclose(f); g_chmod(EXEMPTIONS_FILE, 0600); }
        char *m = g_strdup_printf("Added %s.", host);
        opt_ex_refresh(); opt_ex_msg(m); g_free(m);
        gtk_entry_set_text(GTK_ENTRY(O.ex_entry), "");
    }
    g_free(host);
}
static void opt_ex_add_current(GtkButton *b, gpointer d) {
    on_exempt_current_domain_clicked(NULL, O.app);
    opt_ex_refresh();
    opt_ex_msg("Current site added (see the list).");
}

/* ------------------------------------------------------------- misc buttons */
static void opt_open_library(GtkButton *b, gpointer d) { reveal(O.app, O.app->left_rev, TRUE); }
static void opt_inspector(GtkButton *b, gpointer d) { on_toggle_inspector(NULL, O.app); }

/* ------------------------------------------------------------- country display */
static void opt_on_cc_style(GtkToggleButton *b, gpointer d) {
    if (O.upd || !gtk_toggle_button_get_active(b)) return;
    g_cc_style = GPOINTER_TO_INT(d);
    GKeyFile *kf = g_key_file_new(); char *p = ui_conf_path(), *dir = g_path_get_dirname(p);
    g_key_file_load_from_file(kf, p, G_KEY_FILE_NONE, NULL);
    g_key_file_set_integer(kf, "ui", "country_style", g_cc_style);
    g_mkdir_with_parents(dir, 0700); g_key_file_save_to_file(kf, p, NULL);
    g_free(dir); g_free(p); g_key_file_free(kf);
    for (gint i = 0; i < gtk_notebook_get_n_pages(GTK_NOTEBOOK(O.app->notebook)); i++) { BrowserTab *t = tab_at(O.app, i); if (t) tab_update_badge(t); }
    update_nav_state(O.app);
}

static GtkWidget *opt_section(const char *title, GtkWidget *body) {
    GtkWidget *f = gtk_frame_new(title);
    gtk_container_set_border_width(GTK_CONTAINER(body), 8);
    gtk_container_add(GTK_CONTAINER(f), body);
    return f;
}

static void options_page_shown(void) { opt_sync_security(); opt_ex_refresh(); about_options_refresh(); }

static GtkWidget *build_options_page(BrowserApp *app) {
    O.app = app;
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 4);

    /* security profile */
    GtkWidget *sb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    static const char *lab[3] = { "Strict isolation: scripting is switched off in every tab",
                                  "Hardened protocol: scripts run, spoofing and purging active (default)",
                                  "Standard low risk: scripts run, normal protection" };
    GtkWidget *first = NULL;
    for (int i = 0; i < 3; i++) {
        O.rb[i] = gtk_radio_button_new_with_label_from_widget(first ? GTK_RADIO_BUTTON(first) : NULL, lab[i]);
        if (!first) first = O.rb[i];
        g_signal_connect(O.rb[i], "toggled", G_CALLBACK(opt_on_level), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(sb), O.rb[i], FALSE, FALSE, 0);
    }
    O.js_chk = gtk_check_button_new_with_label("JavaScript runtime enabled (untick to suspend it everywhere)");
    g_signal_connect(O.js_chk, "toggled", G_CALLBACK(opt_on_js), NULL);
    gtk_box_pack_start(GTK_BOX(sb), O.js_chk, FALSE, FALSE, 0);
    O.sec_msg = gtk_label_new("Changing the profile reloads every open tab.");
    gtk_label_set_xalign(GTK_LABEL(O.sec_msg), 0); gtk_label_set_line_wrap(GTK_LABEL(O.sec_msg), TRUE);
    gtk_box_pack_start(GTK_BOX(sb), O.sec_msg, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), opt_section("Security profile", sb), FALSE, FALSE, 0);

    /* exempt domains */
    GtkWidget *eb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *hint = gtk_label_new("Domains you have authorised for session storage. Authorize adds the current site; you can also type one.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0); gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
    gtk_box_pack_start(GTK_BOX(eb), hint, FALSE, FALSE, 0);
    O.ex_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(O.ex_list), GTK_SELECTION_SINGLE);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(sw), 120);
    gtk_container_add(GTK_CONTAINER(sw), O.ex_list);
    gtk_box_pack_start(GTK_BOX(eb), sw, FALSE, FALSE, 0);
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    O.ex_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(O.ex_entry), "example.com");
    gtk_entry_set_width_chars(GTK_ENTRY(O.ex_entry), 8);
    g_signal_connect(O.ex_entry, "activate", G_CALLBACK(opt_ex_add), NULL);
    GtkWidget *add = gtk_button_new_with_label("Add");
    g_signal_connect(add, "clicked", G_CALLBACK(opt_ex_add), NULL);
    GtkWidget *cur = gtk_button_new_with_label("Add current site");
    g_signal_connect(cur, "clicked", G_CALLBACK(opt_ex_add_current), NULL);
    O.ex_del = gtk_button_new_with_label("Remove");
    g_signal_connect(O.ex_del, "clicked", G_CALLBACK(opt_ex_remove), NULL);
    gtk_box_pack_start(GTK_BOX(row), O.ex_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), add, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(eb), row, FALSE, FALSE, 0);
    GtkWidget *row2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(row2), cur, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(row2), O.ex_del, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(eb), row2, FALSE, FALSE, 0);
    O.ex_msg = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(O.ex_msg), 0); gtk_label_set_line_wrap(GTK_LABEL(O.ex_msg), TRUE);
    gtk_box_pack_start(GTK_BOX(eb), O.ex_msg, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), opt_section("Session exempt domains", eb), FALSE, FALSE, 0);

    /* country display */
    GtkWidget *cb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10), *cf = NULL;
    static const char *cl[3] = { "Text (CA)", "Flag", "Flag and text" };
    static const int cord[3] = { 0, 1, 2 };
    for (int i = 0; i < 3; i++) {
        GtkWidget *r = gtk_radio_button_new_with_label_from_widget(cf ? GTK_RADIO_BUTTON(cf) : NULL, cl[i]);
        if (!cf) cf = r;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(r), g_cc_style == cord[i]);
        g_signal_connect(r, "toggled", G_CALLBACK(opt_on_cc_style), GINT_TO_POINTER(cord[i]));
        gtk_box_pack_start(GTK_BOX(cb), r, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(page), opt_section("Country shown beside the address bar and on tabs", cb), FALSE, FALSE, 0);

    /* browser */
    GtkWidget *bb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *b1 = gtk_button_new_with_label("Bookmarks and history"), *b2 = gtk_button_new_with_label("Developer inspector");
    g_signal_connect(b1, "clicked", G_CALLBACK(opt_open_library), NULL);
    g_signal_connect(b2, "clicked", G_CALLBACK(opt_inspector), NULL);
    gtk_box_pack_start(GTK_BOX(bb), b1, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(bb), b2, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), opt_section("Browser", bb), FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(page), opt_section("Ship's manifest (About window)", about_build_options_section(app)), FALSE, FALSE, 0);

    GtkWidget *outer = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(outer), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(outer), page);
    opt_sync_security();
    return outer;
}
