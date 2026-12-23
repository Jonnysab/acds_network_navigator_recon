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

/* acds_panes.inc - v16.2
 * Split screen and floating tab panes.
 *   Right-click a tab (or the Split button): the tab's page moves into a pane next to the tab strip.
 *   A pane can sit beside / below the tabs (docked, with a draggable divider), float anywhere over the page
 *   (drag the title bar, drag the corner to resize, click it to bring it to the front), be tucked away into
 *   a chip at the bottom left, or go back to the tab strip.
 * The page itself (the WebKit view) is only re-parented, so everything else keeps working on it. */

enum { PN_DOCK, PN_FLOAT };
typedef struct Pane Pane;
struct Pane {
    BrowserTab *tab;
    GtkWidget *rev, *frame, *head, *badge, *flag, *title, *btn_mode, *btn_dir, *chip, *placeholder;
    int mode, dir;                 /* dir: 0 = beside the tabs, 1 = below */
    gboolean hidden;
    int x, y, w, h;
    int drag, dx0, dy0, px0, py0, pw0, ph0;
    gboolean press_docked;
};
static struct {
    BrowserApp *app;
    GPtrArray *panes;
    GtkWidget *stage, *tray;
    GPtrArray *paneds;
    int fixpos_tries;
} PN;

#define PN_MIN_W 300
#define PN_MIN_H 200

/* ------------------------------------------------------------- helpers */
static Pane *pn_of(BrowserTab *t) { return t ? t->pane : NULL; }
/* WebKit can stay blank after its view is re-parented; a hide/show shortly afterwards makes it paint again */
static gboolean pn_kick_cb(gpointer d) {
    GtkWidget *wv = d;
    if (gtk_widget_get_realized(wv) && gtk_widget_get_visible(wv)) { gtk_widget_hide(wv); gtk_widget_show(wv); gtk_widget_queue_draw(wv); }
    g_object_unref(wv);
    return G_SOURCE_REMOVE;
}
static void pn_kick(GtkWidget *wv) { g_timeout_add(180, pn_kick_cb, g_object_ref(wv)); }
static void pn_unparent(GtkWidget *w) {
    GtkWidget *par = gtk_widget_get_parent(w);
    if (par) gtk_container_remove(GTK_CONTAINER(par), w);
}
static void about_raise(void);
static void pn_chrome_on_top(void) {
    BrowserApp *a = PN.app;
    if (P.rev && P.mode == AP_FLOAT && gtk_widget_get_parent(P.rev)) gtk_overlay_reorder_overlay(GTK_OVERLAY(a->overlay), P.rev, -1);
    gtk_overlay_reorder_overlay(GTK_OVERLAY(a->overlay), PN.tray, -1);
    if (a->pulltab) gtk_overlay_reorder_overlay(GTK_OVERLAY(a->overlay), a->pulltab, -1);
    gtk_overlay_reorder_overlay(GTK_OVERLAY(a->overlay), a->left_rev, -1);
    gtk_overlay_reorder_overlay(GTK_OVERLAY(a->overlay), a->right_rev, -1);
    gtk_overlay_reorder_overlay(GTK_OVERLAY(a->overlay), a->bottom_rev, -1);
    about_raise();                          /* the About window stays above every panel */
}
static void pn_raise(Pane *p) {
    if (p->mode == PN_FLOAT && gtk_widget_get_parent(p->rev) == PN.app->overlay) {
        gtk_overlay_reorder_overlay(GTK_OVERLAY(PN.app->overlay), p->rev, -1);
        pn_chrome_on_top();
    }
}
static void pn_highlight(void) {
    for (guint i = 0; i < PN.panes->len; i++) {
        Pane *p = PN.panes->pdata[i];
        GtkStyleContext *sc = gtk_widget_get_style_context(p->frame);
        if (PN.app->focus_tab == p->tab) gtk_style_context_add_class(sc, "acds-pane-active");
        else gtk_style_context_remove_class(sc, "acds-pane-active");
    }
}
static void pn_set_focus(BrowserTab *t) {
    BrowserApp *a = PN.app;
    BrowserTab *want = (t && t->pane) ? t : NULL;
    if (a->focus_tab == want) return;
    a->focus_tab = want;
    pn_highlight();
    update_nav_state(a);
}

/* keep the pane header (route badge, flag, title) in step with its tab */
static void pn_tab_changed(BrowserTab *t) {
    Pane *p = pn_of(t);
    if (!p) return;
    gtk_label_set_text(GTK_LABEL(p->badge), gtk_label_get_text(GTK_LABEL(t->badge)));
    GtkStyleContext *sc = gtk_widget_get_style_context(p->badge);
    gtk_style_context_remove_class(sc, "route-direct"); gtk_style_context_remove_class(sc, "route-iso"); gtk_style_context_remove_class(sc, "route-tor");
    gtk_style_context_add_class(sc, t->kind == ROUTE_TOR ? "route-tor" : t->kind == ROUTE_ISOLATED ? "route-iso" : "route-direct");
    flag_set(p->flag, t->country, 20, 15);
    const char *ti = gtk_label_get_text(GTK_LABEL(t->tab_label));
    gtk_label_set_text(GTK_LABEL(p->title), ti && *ti ? ti : "New tab");
    if (p->chip) gtk_button_set_label(GTK_BUTTON(p->chip), ti && *ti ? ti : "New tab");
}
static void pn_on_title(GObject *o, GParamSpec *ps, gpointer d) {
    Pane *p = d;
    const char *t = webkit_web_view_get_title(WEBKIT_WEB_VIEW(o));
    gtk_label_set_text(GTK_LABEL(p->title), t && *t ? t : "New tab");
    if (p->chip) gtk_button_set_label(GTK_BUTTON(p->chip), t && *t ? t : "New tab");
}

/* ------------------------------------------------------------- layout */
static gboolean pn_fix_positions(gpointer d) {
    gboolean again = FALSE;
    for (guint k = 0; k < PN.paneds->len; k++) {
        GtkWidget *pd = PN.paneds->pdata[k];
        gboolean horiz = gtk_orientable_get_orientation(GTK_ORIENTABLE(pd)) == GTK_ORIENTATION_HORIZONTAL;
        int size = horiz ? gtk_widget_get_allocated_width(pd) : gtk_widget_get_allocated_height(pd);
        if (size < 100) { again = TRUE; continue; }
        gtk_paned_set_position(GTK_PANED(pd), size * (int)(k + 1) / (int)(k + 2));
    }
    if (again && ++PN.fixpos_tries < 20) return G_SOURCE_CONTINUE;
    return G_SOURCE_REMOVE;
}
static void pn_relayout(void) {
    GtkWidget *nb = PN.app->notebook;
    g_object_ref(nb);
    pn_unparent(nb);
    GPtrArray *held = g_ptr_array_new();   /* every pane still inside an old paned, including one that is just being floated */
    for (guint i = 0; i < PN.panes->len; i++) {
        Pane *p = PN.panes->pdata[i];
        GtkWidget *par = gtk_widget_get_parent(p->rev);
        if (par && GTK_IS_PANED(par)) { g_object_ref(p->rev); pn_unparent(p->rev); g_ptr_array_add(held, p->rev); }
    }
    GList *kids = gtk_container_get_children(GTK_CONTAINER(PN.stage));
    for (GList *k = kids; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(kids);
    g_ptr_array_set_size(PN.paneds, 0);
    GtkWidget *cur = nb;
    for (guint i = 0; i < PN.panes->len; i++) {
        Pane *p = PN.panes->pdata[i];
        if (p->mode != PN_DOCK) continue;
        GtkWidget *pd = gtk_paned_new(p->dir ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL);
        gtk_paned_pack1(GTK_PANED(pd), cur, TRUE, FALSE);
        gtk_paned_pack2(GTK_PANED(pd), p->rev, TRUE, FALSE);
        g_ptr_array_add(PN.paneds, pd);
        cur = pd;
    }
    gtk_box_pack_start(GTK_BOX(PN.stage), cur, TRUE, TRUE, 0);
    for (guint i = 0; i < held->len; i++) g_object_unref(held->pdata[i]);
    g_ptr_array_free(held, TRUE);
    g_object_unref(nb);
    gtk_widget_show_all(PN.stage);
    PN.fixpos_tries = 0;
    g_idle_add(pn_fix_positions, NULL);
}

/* ------------------------------------------------------------- tray (tucked-away panes) */
static void pn_tray_update(void) {
    gboolean any = FALSE;
    for (guint i = 0; i < PN.panes->len; i++) if (((Pane *)PN.panes->pdata[i])->hidden) any = TRUE;
    gtk_widget_set_visible(PN.tray, any);
}
static void pn_show(Pane *p) {
    p->hidden = FALSE;
    if (p->chip) { gtk_widget_destroy(p->chip); p->chip = NULL; }
    gtk_widget_set_visible(p->rev, TRUE);
    gtk_revealer_set_reveal_child(GTK_REVEALER(p->rev), TRUE);
    pn_raise(p);
    pn_tray_update();
}
static void pn_on_chip(GtkButton *b, gpointer d) { Pane *p = d; pn_show(p); pn_set_focus(p->tab); }

static void pn_make_floating(Pane *p, int x, int y);
static void pn_hide(Pane *p) {
    if (p->mode == PN_DOCK) pn_make_floating(p, -1, -1);
    p->hidden = TRUE;
    gtk_revealer_set_reveal_child(GTK_REVEALER(p->rev), FALSE);
    gtk_widget_set_visible(p->rev, FALSE);
    if (!p->chip) {
        p->chip = gtk_button_new_with_label(gtk_label_get_text(GTK_LABEL(p->title)));
        gtk_style_context_add_class(gtk_widget_get_style_context(p->chip), "acds-chip");
        gtk_widget_set_tooltip_text(p->chip, "Bring this panel back");
        gtk_button_set_image(GTK_BUTTON(p->chip), gtk_label_new(NULL));
        g_signal_connect(p->chip, "clicked", G_CALLBACK(pn_on_chip), p);
        gtk_box_pack_start(GTK_BOX(PN.tray), p->chip, FALSE, FALSE, 0);
        gtk_widget_show(p->chip);
    }
    if (PN.app->focus_tab == p->tab) { PN.app->focus_tab = NULL; pn_highlight(); update_nav_state(PN.app); }
    pn_tray_update();
}

/* ------------------------------------------------------------- floating position */
static gboolean pn_child_pos(GtkOverlay *o, GtkWidget *w, GdkRectangle *r, gpointer d) {
    for (guint i = 0; i < PN.panes->len; i++) {
        Pane *p = PN.panes->pdata[i];
        if (p->rev != w || p->mode != PN_FLOAT) continue;
        int ow = gtk_widget_get_allocated_width(GTK_WIDGET(o)), oh = gtk_widget_get_allocated_height(GTK_WIDGET(o));
        int W = CLAMP(p->w, PN_MIN_W, MAX(PN_MIN_W, ow - 8)), Hh = CLAMP(p->h, PN_MIN_H, MAX(PN_MIN_H, oh - 8));
        r->x = CLAMP(p->x, 0, MAX(0, ow - W)); r->y = CLAMP(p->y, 0, MAX(0, oh - Hh)); r->width = W; r->height = Hh;
        return TRUE;
    }
    return FALSE;
}
static void pn_make_floating(Pane *p, int x, int y) {
    if (p->mode == PN_FLOAT && gtk_widget_get_parent(p->rev) == PN.app->overlay) return;
    GtkAllocation a; gtk_widget_get_allocation(p->rev, &a);
    int n = (int)PN.panes->len;
    p->w = a.width > PN_MIN_W ? a.width : 640; p->h = a.height > PN_MIN_H ? a.height : 440;
    p->x = x >= 0 ? x : 50 + 28 * (n % 6); p->y = y >= 0 ? y : 50 + 28 * (n % 6);
    g_object_ref(p->rev);
    p->mode = PN_FLOAT;
    pn_relayout();                         /* takes it out of the docked chain */
    pn_unparent(p->rev);
    gtk_overlay_add_overlay(GTK_OVERLAY(PN.app->overlay), p->rev);
    g_object_unref(p->rev);
    gtk_widget_show_all(p->rev);
    gtk_revealer_set_reveal_child(GTK_REVEALER(p->rev), TRUE);
    gtk_button_set_label(GTK_BUTTON(p->btn_mode), "Dock");
    gtk_widget_set_sensitive(p->btn_dir, FALSE);
    pn_raise(p);
}
static void pn_make_docked(Pane *p) {
    if (p->mode == PN_DOCK) return;
    g_object_ref(p->rev);
    pn_unparent(p->rev);
    p->mode = PN_DOCK; p->hidden = FALSE;
    if (p->chip) { gtk_widget_destroy(p->chip); p->chip = NULL; }
    gtk_widget_set_visible(p->rev, TRUE);
    gtk_revealer_set_reveal_child(GTK_REVEALER(p->rev), TRUE);
    pn_relayout();                         /* adds it to the chain */
    g_object_unref(p->rev);                /* the extra ref taken above */
    pn_kick(p->tab->web_view);
    gtk_button_set_label(GTK_BUTTON(p->btn_mode), "Float");
    gtk_widget_set_sensitive(p->btn_dir, TRUE);
    pn_tray_update();
}

/* ------------------------------------------------------------- header buttons and dragging */
static void pn_on_mode(GtkButton *b, gpointer d) { Pane *p = d; if (p->mode == PN_DOCK) pn_make_floating(p, -1, -1); else pn_make_docked(p); }
static void pn_on_dir(GtkButton *b, gpointer d) {
    Pane *p = d; p->dir = !p->dir;
    gtk_button_set_label(b, p->dir ? "Side" : "Stack");
    pn_relayout();
}
static void pn_on_hide(GtkButton *b, gpointer d) { pn_hide(d); }
static void pn_unsplit(Pane *p, gboolean select);
static void pn_on_back(GtkButton *b, gpointer d) { pn_unsplit(d, TRUE); }

static gboolean pn_head_press(GtkWidget *w, GdkEventButton *e, gpointer d) {
    Pane *p = d;
    pn_set_focus(p->tab);
    pn_raise(p);
    if (e->button != 1) return FALSE;
    GtkAllocation a; gtk_widget_get_allocation(p->rev, &a);
    p->dx0 = (int)e->x_root; p->dy0 = (int)e->y_root;
    if (p->mode == PN_FLOAT) { p->drag = 1; p->px0 = p->x; p->py0 = p->y; }
    else { p->drag = 3; p->press_docked = TRUE; }
    return TRUE;
}
static gboolean pn_head_motion(GtkWidget *w, GdkEventMotion *e, gpointer d) {
    Pane *p = d;
    if (!p->drag) return FALSE;
    int ow = gtk_widget_get_allocated_width(PN.app->overlay), oh = gtk_widget_get_allocated_height(PN.app->overlay);
    int dx = (int)e->x_root - p->dx0, dy = (int)e->y_root - p->dy0;
    if (p->drag == 3) {                    /* pulled a docked pane away from its slot: it becomes a floating panel */
        if (abs(dx) + abs(dy) < 14) return TRUE;
        int wx = 0, wy = 0;
        gdk_window_get_origin(gtk_widget_get_window(PN.app->overlay), &wx, &wy);
        pn_make_floating(p, (int)e->x_root - wx - p->w / 2, (int)e->y_root - wy - 12);
        p->drag = 1; p->dx0 = (int)e->x_root; p->dy0 = (int)e->y_root; p->px0 = p->x; p->py0 = p->y;
        gtk_widget_queue_resize(p->rev);
        return TRUE;
    }
    if (p->drag == 1) { p->x = CLAMP(p->px0 + dx, 0, MAX(0, ow - p->w)); p->y = CLAMP(p->py0 + dy, 0, MAX(0, oh - p->h)); }
    else { p->w = CLAMP(p->pw0 + dx, PN_MIN_W, MAX(PN_MIN_W, ow - p->x)); p->h = CLAMP(p->ph0 + dy, PN_MIN_H, MAX(PN_MIN_H, oh - p->y)); }
    gtk_widget_queue_resize(p->rev);
    gtk_widget_queue_draw(PN.app->overlay);
    return TRUE;
}
static gboolean pn_head_release(GtkWidget *w, GdkEventButton *e, gpointer d) { Pane *p = d; p->drag = 0; return TRUE; }
static gboolean pn_grip_press(GtkWidget *w, GdkEventButton *e, gpointer d) {
    Pane *p = d;
    if (e->button != 1 || p->mode != PN_FLOAT) return FALSE;
    p->drag = 2; p->dx0 = (int)e->x_root; p->dy0 = (int)e->y_root; p->pw0 = p->w; p->ph0 = p->h;
    pn_raise(p);
    return TRUE;
}
static gboolean pn_wv_focus(GtkWidget *w, GdkEventFocus *e, gpointer d) {
    TabGuard *g = d; BrowserTab *t = g->tab;
    if (!t) return FALSE;
    if (t->pane) pn_raise(t->pane);
    pn_set_focus(t);
    return FALSE;
}

/* ------------------------------------------------------------- the pane itself */
static GtkWidget *pn_btn(const char *label, const char *name, const char *tip, GCallback cb, Pane *p) {
    GtkWidget *b = gtk_button_new_with_label(label);
    gtk_widget_set_focus_on_click(b, FALSE);
    hx_acc(b, name, tip);
    g_signal_connect(b, "clicked", cb, p);
    return b;
}
static void pn_placeholder_back(GtkButton *b, gpointer d) { pn_unsplit(((BrowserTab *)d)->pane, TRUE); }
static void pn_placeholder_show(GtkButton *b, gpointer d) { Pane *p = ((BrowserTab *)d)->pane; if (p) { pn_show(p); pn_set_focus(p->tab); } }

static void pn_split(BrowserTab *t, int dir, gboolean as_float) {
    if (!t || t->pane) return;
    BrowserApp *a = PN.app;
    /* the tab strip must not end up empty: make a fresh tab if this is the only one */
    if (gtk_notebook_get_n_pages(GTK_NOTEBOOK(a->notebook)) <= 1) create_new_tab(a, DEFAULT_URL, ROUTE_DIRECT, NULL);
    gint idx = gtk_notebook_page_num(GTK_NOTEBOOK(a->notebook), t->scrolled_window);
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(a->notebook));
    if (gtk_notebook_get_current_page(GTK_NOTEBOOK(a->notebook)) == idx)
        gtk_notebook_set_current_page(GTK_NOTEBOOK(a->notebook), idx + 1 < n ? idx + 1 : idx - 1);

    Pane *p = g_new0(Pane, 1);
    p->tab = t; p->dir = dir; p->mode = PN_DOCK;
    t->pane = p;
    g_ptr_array_add(PN.panes, p);

    p->frame = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(p->frame), "acds-pane");
    GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *eb = gtk_event_box_new(), *hh = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(hb), "acds-pane-head");
    GtkWidget *grip = gtk_label_new("\xE2\xA0\xBF");
    p->badge = gtk_label_new(""); gtk_style_context_add_class(gtk_widget_get_style_context(p->badge), "route-badge");
    p->flag = gtk_image_new(); gtk_widget_set_no_show_all(p->flag, TRUE);
    p->title = gtk_label_new("New tab"); gtk_label_set_xalign(GTK_LABEL(p->title), 0); gtk_label_set_ellipsize(GTK_LABEL(p->title), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(hh), grip, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hh), p->badge, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hh), p->flag, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hh), p->title, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(eb), hh);
    gtk_widget_add_events(eb, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK | GDK_BUTTON1_MOTION_MASK);
    gtk_widget_set_tooltip_text(eb, "Drag to move this panel anywhere. Click to work in it.");
    g_signal_connect(eb, "button-press-event", G_CALLBACK(pn_head_press), p);
    g_signal_connect(eb, "motion-notify-event", G_CALLBACK(pn_head_motion), p);
    g_signal_connect(eb, "button-release-event", G_CALLBACK(pn_head_release), p);
    gtk_box_pack_start(GTK_BOX(hb), eb, TRUE, TRUE, 0);
    p->btn_dir = pn_btn(dir ? "Side" : "Stack", "Side by side or stacked", "Switch between side by side and stacked", G_CALLBACK(pn_on_dir), p);
    p->btn_mode = pn_btn("Float", "Float or dock", "Float this panel over the page, or dock it back", G_CALLBACK(pn_on_mode), p);
    gtk_box_pack_start(GTK_BOX(hb), p->btn_dir, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hb), p->btn_mode, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hb), pn_btn("Hide", "Hide this panel", "Tuck this panel away into a chip at the bottom left", G_CALLBACK(pn_on_hide), p), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hb), pn_btn("Tab", "Back to the tab strip", "Put this page back in the tab strip", G_CALLBACK(pn_on_back), p), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(p->frame), hb, FALSE, FALSE, 0);

    /* move the page: it leaves the tab's own page, which shows a note while the page is in the pane */
    g_object_ref(t->web_view);
    gtk_container_remove(GTK_CONTAINER(t->scrolled_window), t->web_view);
    gtk_box_pack_start(GTK_BOX(p->frame), t->web_view, TRUE, TRUE, 0);
    g_object_unref(t->web_view);
    p->placeholder = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(p->placeholder), 24);
    GtkWidget *pl = gtk_label_new("This page is open in a split panel.");
    gtk_box_pack_start(GTK_BOX(p->placeholder), pl, FALSE, FALSE, 0);
    GtkWidget *b1 = gtk_button_new_with_label("Show the panel"), *b2 = gtk_button_new_with_label("Bring the page back here");
    g_signal_connect(b1, "clicked", G_CALLBACK(pn_placeholder_show), t);
    g_signal_connect(b2, "clicked", G_CALLBACK(pn_placeholder_back), t);
    gtk_box_pack_start(GTK_BOX(p->placeholder), b1, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(p->placeholder), b2, FALSE, FALSE, 0);
    gtk_widget_set_halign(p->placeholder, GTK_ALIGN_CENTER); gtk_widget_set_valign(p->placeholder, GTK_ALIGN_CENTER);
    gtk_container_add(GTK_CONTAINER(t->scrolled_window), p->placeholder);
    gtk_widget_show_all(t->scrolled_window);
    g_signal_connect(t->web_view, "notify::title", G_CALLBACK(pn_on_title), p);

    /* corner grip for floating panels */
    GtkWidget *geb = gtk_event_box_new(), *gl = gtk_label_new("\xE2\x97\xA2");
    gtk_container_add(GTK_CONTAINER(geb), gl);
    gtk_widget_set_halign(geb, GTK_ALIGN_END);
    gtk_widget_add_events(geb, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK | GDK_BUTTON1_MOTION_MASK);
    gtk_widget_set_tooltip_text(geb, "Drag to resize (floating panels)");
    g_signal_connect(geb, "button-press-event", G_CALLBACK(pn_grip_press), p);
    g_signal_connect(geb, "motion-notify-event", G_CALLBACK(pn_head_motion), p);
    g_signal_connect(geb, "button-release-event", G_CALLBACK(pn_head_release), p);
    gtk_box_pack_start(GTK_BOX(p->frame), geb, FALSE, FALSE, 0);

    p->rev = gtk_revealer_new();
    gtk_revealer_set_transition_type(GTK_REVEALER(p->rev), dir ? GTK_REVEALER_TRANSITION_TYPE_SLIDE_UP : GTK_REVEALER_TRANSITION_TYPE_SLIDE_LEFT);
    gtk_revealer_set_transition_duration(GTK_REVEALER(p->rev), 260);
    gtk_widget_set_halign(p->rev, GTK_ALIGN_FILL); gtk_widget_set_valign(p->rev, GTK_ALIGN_FILL);
    gtk_container_add(GTK_CONTAINER(p->rev), p->frame);
    gtk_widget_show_all(p->rev);
    gtk_revealer_set_reveal_child(GTK_REVEALER(p->rev), FALSE);
    pn_tab_changed(t);
    pn_relayout();
    gtk_revealer_set_reveal_child(GTK_REVEALER(p->rev), TRUE);
    if (as_float) pn_make_floating(p, -1, -1);
    pn_set_focus(t);
    gtk_widget_grab_focus(t->web_view);
}

static void pn_unsplit(Pane *p, gboolean select) {
    BrowserTab *t = p->tab;
    BrowserApp *a = PN.app;
    g_signal_handlers_disconnect_by_data(t->web_view, p);
    g_object_ref(t->web_view);
    gtk_container_remove(GTK_CONTAINER(p->frame), t->web_view);
    if (p->placeholder) { gtk_container_remove(GTK_CONTAINER(t->scrolled_window), gtk_widget_get_parent(p->placeholder) ? p->placeholder : p->placeholder); }
    gtk_container_add(GTK_CONTAINER(t->scrolled_window), t->web_view);
    g_object_unref(t->web_view);
    gtk_widget_show_all(t->scrolled_window);
    pn_kick(t->web_view);
    t->pane = NULL;
    if (a->focus_tab == t) a->focus_tab = NULL;
    g_ptr_array_remove(PN.panes, p);
    if (p->chip) gtk_widget_destroy(p->chip);
    GtkWidget *rev = p->rev;
    gboolean docked = p->mode == PN_DOCK;
    if (docked) { g_object_ref(rev); pn_unparent(rev); }
    gtk_widget_destroy(rev);
    if (docked) g_object_unref(rev);
    g_free(p);
    pn_relayout();
    pn_tray_update();
    pn_highlight();
    if (select) gtk_notebook_set_current_page(GTK_NOTEBOOK(a->notebook), gtk_notebook_page_num(GTK_NOTEBOOK(a->notebook), t->scrolled_window));
    update_nav_state(a);
}
/* called before a tab is closed: the page goes back to the tab so the normal close path is unchanged */
static void pn_tab_closing(BrowserTab *t) { if (t->pane) pn_unsplit(t->pane, FALSE); }

/* ------------------------------------------------------------- context menu items and the Split button */
static void pn_menu_right(GtkMenuItem *mi, gpointer d) { TabGuard *g = d; if (g->tab) pn_split(g->tab, 0, FALSE); }
static void pn_menu_below(GtkMenuItem *mi, gpointer d) { TabGuard *g = d; if (g->tab) pn_split(g->tab, 1, FALSE); }
static void pn_menu_float(GtkMenuItem *mi, gpointer d) { TabGuard *g = d; if (g->tab) pn_split(g->tab, 0, TRUE); }
static void pn_menu_back(GtkMenuItem *mi, gpointer d) { TabGuard *g = d; if (g->tab && g->tab->pane) pn_unsplit(g->tab->pane, TRUE); }
static void pn_menu_show(GtkMenuItem *mi, gpointer d) { TabGuard *g = d; if (g->tab && g->tab->pane) { pn_show(g->tab->pane); pn_set_focus(g->tab); } }
static void pn_menu_append(GtkWidget *menu, BrowserTab *t) {
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    struct { const char *l; GCallback cb; } it_tab[] = { { "Split screen: page to the right", G_CALLBACK(pn_menu_right) }, { "Split screen: page below", G_CALLBACK(pn_menu_below) }, { "Open as a floating panel", G_CALLBACK(pn_menu_float) } };
    struct { const char *l; GCallback cb; } it_pane[] = { { "Show this panel", G_CALLBACK(pn_menu_show) }, { "Put the page back in the tab strip", G_CALLBACK(pn_menu_back) } };
    if (!t->pane) for (guint i = 0; i < G_N_ELEMENTS(it_tab); i++) { GtkWidget *m = gtk_menu_item_new_with_label(it_tab[i].l); g_signal_connect(m, "activate", it_tab[i].cb, t->guard); gtk_menu_shell_append(GTK_MENU_SHELL(menu), m); }
    else for (guint i = 0; i < G_N_ELEMENTS(it_pane); i++) { GtkWidget *m = gtk_menu_item_new_with_label(it_pane[i].l); g_signal_connect(m, "activate", it_pane[i].cb, t->guard); gtk_menu_shell_append(GTK_MENU_SHELL(menu), m); }
}
static void pn_on_split_button(GtkWidget *b, gpointer d) {
    BrowserTab *t = current_tab(PN.app);
    if (!t) return;
    if (t->pane) pn_unsplit(t->pane, TRUE); else pn_split(t, 0, FALSE);
}
/* a new tab opened while panes exist is a normal tab; nothing to do. Tabs keep the focus handler: */
static void pn_tab_created(BrowserTab *t) { g_signal_connect(t->web_view, "focus-in-event", G_CALLBACK(pn_wv_focus), t->guard); }

static void pn_init(BrowserApp *app, GtkWidget *stage) {
    PN.app = app; PN.stage = stage;
    PN.panes = g_ptr_array_new();
    PN.paneds = g_ptr_array_new();
    PN.tray = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(PN.tray), "acds-tray");
    gtk_widget_set_halign(PN.tray, GTK_ALIGN_START); gtk_widget_set_valign(PN.tray, GTK_ALIGN_END);
    gtk_widget_set_margin_start(PN.tray, 10); gtk_widget_set_margin_bottom(PN.tray, 10);
    gtk_widget_set_no_show_all(PN.tray, TRUE);
    gtk_overlay_add_overlay(GTK_OVERLAY(app->overlay), PN.tray);
    g_signal_connect(app->overlay, "get-child-position", G_CALLBACK(pn_child_pos), NULL);
}
