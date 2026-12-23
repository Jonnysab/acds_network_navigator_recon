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

/* acds_about.inc - Network Navigator logo, About window and ship's manifest.
 *   1. the application logo (embedded PNG, acds_logo.h) as window icon, left header icon and a clickable header
 *      button placed right after the Security Alerts
 *   2. the About window: a floating panel in the same style as the assistant panel (.acds-float), about 30 x 25 cm
 *      (clamped to the browser window, so it adapts to any monitor), scrollable, with the large logo on top and a
 *      calligraphic ship's manifest of names and ranks underneath
 *   3. an Options section: add / update / remove / reorder names and ranks, change or reset the logo
 * Included from acds_ab_new_browser_v16.c after acds_panes.inc. */

#include "acds_logo.h"

#define AB_MAX_CREW 500
#define AB_NAME_MAX 60
#define AB_RANK_MAX 40
#define AB_W_CM 30.0
#define AB_H_CM 25.0

typedef struct { char *name, *rank; } AbCrew;

static struct {
    BrowserApp *app;
    GPtrArray *crew;                 /* AbCrew * */
    char *heading, *logo_path;       /* logo_path NULL = built-in logo */
    GdkPixbuf *src_large, *src_small, *src_custom;
    GtkWidget *btn, *btn_img, *frame, *scroll, *content, *logo_img, *manifest, *close_btn;
    int logo_px;
    gboolean shown;
    /* options page */
    GtkWidget *o_list, *o_name, *o_rank, *o_head, *o_msg, *o_del, *o_logo_lbl;
    guint o_arm;
    gboolean upd;
} AB;

/* ------------------------------------------------------------------ storage */
static char *ab_conf_path(void) { return g_build_filename(g_get_user_config_dir(), "acds_browser", "manifest.conf", NULL); }
static void ab_crew_free(gpointer p) { AbCrew *c = p; g_free(c->name); g_free(c->rank); g_free(c); }
static void ab_clean(char *s, size_t max) {
    for (char *p = s; *p; p++) if ((unsigned char)*p < 32) *p = ' ';
    g_strstrip(s);
    if (strlen(s) > max) { char *e = s + max; while (e > s && (*e & 0xC0) == 0x80) e--; *e = 0; }
}
static void ab_add_crew(const char *name, const char *rank) {
    if (AB.crew->len >= AB_MAX_CREW) return;
    AbCrew *c = g_new0(AbCrew, 1);
    c->name = g_strdup(name); c->rank = g_strdup(rank);
    ab_clean(c->name, AB_NAME_MAX); ab_clean(c->rank, AB_RANK_MAX);
    if (!*c->name) { ab_crew_free(c); return; }
    g_ptr_array_add(AB.crew, c);
}
static void ab_load(void) {
    GKeyFile *kf = g_key_file_new(); char *p = ab_conf_path();
    g_free(AB.heading); AB.heading = NULL; g_free(AB.logo_path); AB.logo_path = NULL;
    g_ptr_array_set_size(AB.crew, 0);
    if (g_key_file_load_from_file(kf, p, G_KEY_FILE_NONE, NULL)) {
        AB.heading = g_key_file_get_string(kf, "about", "heading", NULL);
        AB.logo_path = g_key_file_get_string(kf, "about", "logo", NULL);
        int n = CLAMP(g_key_file_get_integer(kf, "crew", "count", NULL), 0, AB_MAX_CREW);
        for (int i = 0; i < n; i++) {
            char k1[24], k2[24]; g_snprintf(k1, sizeof k1, "name%d", i); g_snprintf(k2, sizeof k2, "rank%d", i);
            char *nm = g_key_file_get_string(kf, "crew", k1, NULL), *rk = g_key_file_get_string(kf, "crew", k2, NULL);
            if (nm) ab_add_crew(nm, rk ? rk : "");
            g_free(nm); g_free(rk);
        }
    }
    if (AB.logo_path && !*AB.logo_path) { g_free(AB.logo_path); AB.logo_path = NULL; }
    if (!AB.heading || !*g_strstrip(AB.heading)) { g_free(AB.heading); AB.heading = g_strdup("Ship's Manifest"); }
    g_key_file_free(kf); g_free(p);
}
static void ab_save(void) {
    GKeyFile *kf = g_key_file_new(); char *p = ab_conf_path(), *dir = g_path_get_dirname(p);
    g_key_file_set_string(kf, "about", "heading", AB.heading);
    g_key_file_set_string(kf, "about", "logo", AB.logo_path ? AB.logo_path : "");
    g_key_file_set_integer(kf, "crew", "count", (int)AB.crew->len);
    for (guint i = 0; i < AB.crew->len; i++) {
        AbCrew *c = AB.crew->pdata[i]; char k1[24], k2[24];
        g_snprintf(k1, sizeof k1, "name%u", i); g_snprintf(k2, sizeof k2, "rank%u", i);
        g_key_file_set_string(kf, "crew", k1, c->name); g_key_file_set_string(kf, "crew", k2, c->rank);
    }
    g_mkdir_with_parents(dir, 0700);
    g_key_file_save_to_file(kf, p, NULL);
    g_chmod(p, 0600);
    g_key_file_free(kf); g_free(dir); g_free(p);
}

/* ------------------------------------------------------------------- logo */
static GdkPixbuf *ab_pixbuf_mem(const unsigned char *d, unsigned len) {
    GdkPixbufLoader *l = gdk_pixbuf_loader_new();
    GdkPixbuf *pb = NULL;
    if (gdk_pixbuf_loader_write(l, d, len, NULL) && gdk_pixbuf_loader_close(l, NULL)) {
        pb = gdk_pixbuf_loader_get_pixbuf(l);
        if (pb) g_object_ref(pb);
    }
    g_object_unref(l);
    return pb;
}
static void ab_logo_sources(void) {
    if (!AB.src_large) AB.src_large = ab_pixbuf_mem(NN_LOGO_LARGE, NN_LOGO_LARGE_LEN);
    if (!AB.src_small) AB.src_small = ab_pixbuf_mem(NN_LOGO_SMALL, NN_LOGO_SMALL_LEN);
}
/* the pixbuf to draw at "px" device pixels: the person's own picture when set, else the built-in one */
static GdkPixbuf *ab_logo_scaled(int px, gboolean small_ok) {
    ab_logo_sources();
    GdkPixbuf *src = AB.src_custom ? AB.src_custom : (small_ok && px <= 96 && AB.src_small ? AB.src_small : AB.src_large);
    if (!src) return NULL;
    int w = gdk_pixbuf_get_width(src), h = gdk_pixbuf_get_height(src);
    double f = MIN((double)px / w, (double)px / h);
    int nw = MAX(1, (int)(w * f + 0.5)), nh = MAX(1, (int)(h * f + 0.5));
    return gdk_pixbuf_scale_simple(src, nw, nh, GDK_INTERP_HYPER);
}
static void ab_set_image(GtkWidget *img, int logical_px, gboolean small_ok) {
    if (!img) return;
    int sc = MAX(1, gtk_widget_get_scale_factor(img));
    GdkPixbuf *pb = ab_logo_scaled(logical_px * sc, small_ok);
    if (!pb) return;
    cairo_surface_t *cs = gdk_cairo_surface_create_from_pixbuf(pb, sc, NULL);
    gtk_image_set_from_surface(GTK_IMAGE(img), cs);
    cairo_surface_destroy(cs); g_object_unref(pb);
    gtk_widget_set_size_request(img, logical_px, logical_px);
}
static void ab_load_custom_logo(void) {
    g_clear_object(&AB.src_custom);
    if (AB.logo_path) {
        GError *e = NULL;
        AB.src_custom = gdk_pixbuf_new_from_file_at_size(AB.logo_path, 1024, 1024, &e);
        if (!AB.src_custom) { g_clear_error(&e); g_free(AB.logo_path); AB.logo_path = NULL; }   /* file gone: back to the built-in logo */
    }
}
static void ab_refresh_logos(void) {
    ab_set_image(AB.btn_img, 38, TRUE);
    if (AB.logo_img) ab_set_image(AB.logo_img, AB.logo_px, FALSE);
}
static void nn_apply_window_icon(GtkWidget *win) {
    ab_logo_sources();
    if (!AB.src_large) return;
    GdkPixbuf *pb = gdk_pixbuf_scale_simple(AB.src_large, 256, 256, GDK_INTERP_HYPER);
    if (pb) { gtk_window_set_icon(GTK_WINDOW(win), pb); g_object_unref(pb); }
}
static GtkWidget *nn_title_icon(void) {
    GtkWidget *img = gtk_image_new();
    ab_logo_sources();
    GdkPixbuf *pb = AB.src_small ? gdk_pixbuf_scale_simple(AB.src_small, 30, 30, GDK_INTERP_HYPER) : NULL;
    if (pb) { gtk_image_set_from_pixbuf(GTK_IMAGE(img), pb); g_object_unref(pb); }
    return img;
}

/* -------------------------------------------------------------- fonts, ink */
static const char *ab_family(const char *const *cands, const char *fallback) {
    PangoFontMap *fm = pango_cairo_font_map_get_default();
    PangoFontFamily **fams = NULL; int n = 0;
    pango_font_map_list_families(fm, &fams, &n);
    for (int c = 0; cands[c]; c++)
        for (int i = 0; i < n; i++)
            if (!g_ascii_strcasecmp(pango_font_family_get_name(fams[i]), cands[c])) { g_free(fams); return cands[c]; }
    g_free(fams);
    return fallback;
}
static const char *ab_script_font(void) {
    static const char *c[] = { "Z003", "URW Chancery L", "Apple Chancery", "Lucida Calligraphy", "Monotype Corsiva", "Zapfino",
                               "TeX Gyre Chorus", "Palace Script MT", "Lucida Handwriting", "Mistral", NULL };
    static const char *r = NULL; if (!r) r = ab_family(c, "Serif Italic"); return r;
}
static const char *ab_serif_font(void) {
    static const char *c[] = { "Cinzel", "Trajan Pro", "P052", "TeX Gyre Pagella", "Palatino Linotype", "Book Antiqua", "Palatino",
                               "Georgia", "DejaVu Serif", NULL };
    static const char *r = NULL; if (!r) r = ab_family(c, "Serif"); return r;
}
static PangoLayout *ab_layout(cairo_t *cr, const char *family, double px, const char *text, double spacing_px) {
    PangoLayout *l = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_from_string(family);
    pango_font_description_set_absolute_size(fd, px * PANGO_SCALE);
    pango_layout_set_font_description(l, fd); pango_font_description_free(fd);
    pango_layout_set_text(l, text, -1);
    if (spacing_px > 0) {
        PangoAttrList *al = pango_attr_list_new();
        pango_attr_list_insert(al, pango_attr_letter_spacing_new((int)(spacing_px * PANGO_SCALE)));
        pango_layout_set_attributes(l, al); pango_attr_list_unref(al);
    }
    return l;
}
static void ab_rgba(cairo_t *cr, const char *hex, double a) {
    GdkRGBA c; gdk_rgba_parse(&c, hex); cairo_set_source_rgba(cr, c.red, c.green, c.blue, a);
}
static double ab_lw(PangoLayout *l) { int w, h; pango_layout_get_pixel_size(l, &w, &h); return w; }
static double ab_lh(PangoLayout *l) { int w, h; pango_layout_get_pixel_size(l, &w, &h); return h; }
static double ab_baseline(PangoLayout *l) { return pango_layout_get_baseline(l) / (double)PANGO_SCALE; }
static void ab_roman(int n, char *out, size_t sz) {
    static const int v[] = { 1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1 };
    static const char *s[] = { "M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I" };
    out[0] = 0;
    for (int i = 0; i < 13 && n > 0; i++) while (n >= v[i]) { g_strlcat(out, s[i], sz); n -= v[i]; }
}
static guint32 ab_rnd(guint32 *st) { *st = *st * 1664525u + 1013904223u; return *st >> 8; }

/* eight-point compass star */
static void ab_star(cairo_t *cr, double cx, double cy, double r, const char *fill, const char *edge) {
    cairo_save(cr); cairo_new_path(cr);
    for (int i = 0; i < 16; i++) {
        double a = -G_PI / 2 + i * G_PI / 8, rr = (i % 4 == 0) ? r : (i % 2 == 0) ? r * 0.58 : r * 0.2;
        double x = cx + cos(a) * rr, y = cy + sin(a) * rr;
        if (!i) cairo_move_to(cr, x, y); else cairo_line_to(cr, x, y);
    }
    cairo_close_path(cr); ab_rgba(cr, fill, 1); cairo_fill_preserve(cr);
    ab_rgba(cr, edge, 1); cairo_set_line_width(cr, MAX(0.8, r * 0.09)); cairo_stroke(cr);
    cairo_arc(cr, cx, cy, r * 0.14, 0, 2 * G_PI); ab_rgba(cr, edge, 1); cairo_fill(cr);
    cairo_restore(cr);
}
static void ab_diamond(cairo_t *cr, double cx, double cy, double r) {
    cairo_move_to(cr, cx, cy - r); cairo_line_to(cr, cx + r * 0.65, cy); cairo_line_to(cr, cx, cy + r); cairo_line_to(cr, cx - r * 0.65, cy);
    cairo_close_path(cr); cairo_fill(cr);
}
/* a rule that fades out at both ends, with a diamond at each end of the centre gap */
static void ab_fade_rule(cairo_t *cr, double x0, double x1, double y, double gap, double lw, double s) {
    double cx = (x0 + x1) / 2;
    for (int side = -1; side <= 1; side += 2) {
        double a = cx + side * gap, b = side < 0 ? x0 : x1;
        cairo_pattern_t *g = cairo_pattern_create_linear(a, 0, b, 0);
        cairo_pattern_add_color_stop_rgba(g, 0, 0.42, 0.28, 0.10, 0.95);
        cairo_pattern_add_color_stop_rgba(g, 1, 0.42, 0.28, 0.10, 0.0);
        cairo_set_source(cr, g); cairo_set_line_width(cr, lw);
        cairo_move_to(cr, a, y); cairo_line_to(cr, b, y); cairo_stroke(cr);
        cairo_pattern_destroy(g);
        ab_rgba(cr, "#7a5420", 1); ab_diamond(cr, a + side * 5 * s, y, 2.6 * s);
    }
}
/* corner ornament: rounded bracket, curl and leaf.  (dx,dy) = +-1 picks the corner. */
static void ab_corner(cairo_t *cr, double x, double y, int dx, int dy, double s) {
    cairo_save(cr); cairo_translate(cr, x, y); cairo_scale(cr, dx, dy);
    ab_rgba(cr, "#7a5420", 1); cairo_set_line_width(cr, 2.4 * s); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, 0, 64 * s); cairo_line_to(cr, 0, 16 * s); cairo_curve_to(cr, 0, 6 * s, 6 * s, 0, 16 * s, 0); cairo_line_to(cr, 64 * s, 0);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 1.3 * s); ab_rgba(cr, "#a8782e", 1);
    /* curl */
    cairo_new_path(cr);
    for (int i = 0; i <= 40; i++) {
        double t = i / 40.0 * 3.4 * G_PI, r = (1.5 + t * 2.3) * s;
        double px = 27 * s + cos(t + G_PI) * r, py = 27 * s + sin(t + G_PI) * r;
        if (!i) cairo_move_to(cr, px, py); else cairo_line_to(cr, px, py);
    }
    cairo_stroke(cr);
    ab_rgba(cr, "#7a5420", 1); cairo_arc(cr, 27 * s, 27 * s, 2.4 * s, 0, 2 * G_PI); cairo_fill(cr);
    /* leaves along the arms */
    for (int k = 0; k < 2; k++) {
        cairo_save(cr);
        if (k) { cairo_translate(cr, 0, 0); cairo_scale(cr, 1, 1); cairo_rotate(cr, 0); cairo_matrix_t m; cairo_matrix_init(&m, 0, 1, 1, 0, 0, 0); cairo_transform(cr, &m); }
        cairo_move_to(cr, 40 * s, 8 * s); cairo_curve_to(cr, 46 * s, 2 * s, 54 * s, 2 * s, 58 * s, 8 * s);
        cairo_curve_to(cr, 54 * s, 14 * s, 46 * s, 14 * s, 40 * s, 8 * s);
        ab_rgba(cr, "#a8782e", 0.9); cairo_fill(cr);
        cairo_restore(cr);
    }
    cairo_restore(cr);
}

/* ---------------------------------------------------------------- manifest */
#define AB_MIN_ROWS 8
static double ab_scale(int w) { return CLAMP(w / 700.0, 0.62, 1.35); }
static int ab_rows(void) { return MAX((int)AB.crew->len, AB_MIN_ROWS); }
static int ab_manifest_height(int w) {
    double s = ab_scale(w);
    return (int)(s * (34 + 54 + 30 + 46 + 36 + 84 + 26) + s * 40 * ab_rows());
}
static gboolean ab_manifest_draw(GtkWidget *da, cairo_t *cr, gpointer d) {
    int W = gtk_widget_get_allocated_width(da), H = gtk_widget_get_allocated_height(da);
    double s = ab_scale(W), padx = 46 * s;
    const char *script = ab_script_font(), *serif = ab_serif_font();

    /* paper */
    cairo_save(cr);
    double rad = 12 * s;
    cairo_new_path(cr);
    cairo_arc(cr, W - rad, rad, rad, -G_PI / 2, 0); cairo_arc(cr, W - rad, H - rad, rad, 0, G_PI / 2);
    cairo_arc(cr, rad, H - rad, rad, G_PI / 2, G_PI); cairo_arc(cr, rad, rad, rad, G_PI, 1.5 * G_PI); cairo_close_path(cr);
    cairo_clip(cr);
    cairo_pattern_t *pg = cairo_pattern_create_radial(W / 2.0, H * 0.45, MIN(W, H) * 0.10, W / 2.0, H * 0.5, MAX(W, H) * 0.78);
    cairo_pattern_add_color_stop_rgb(pg, 0, 0.965, 0.925, 0.790);
    cairo_pattern_add_color_stop_rgb(pg, 0.75, 0.905, 0.825, 0.640);
    cairo_pattern_add_color_stop_rgb(pg, 1, 0.790, 0.670, 0.440);
    cairo_set_source(cr, pg); cairo_paint(cr); cairo_pattern_destroy(pg);
    guint32 st = 12345;                                    /* paper fibres, the same on every draw */
    cairo_set_line_width(cr, 0.7);
    for (int i = 0; i < 700; i++) {
        double x = ab_rnd(&st) % (guint)MAX(W, 1), y = ab_rnd(&st) % (guint)MAX(H, 1), l = 2 + ab_rnd(&st) % 9, a = (ab_rnd(&st) % 628) / 100.0;
        cairo_set_source_rgba(cr, 0.45, 0.32, 0.15, 0.05 + (ab_rnd(&st) % 6) / 100.0);
        cairo_move_to(cr, x, y); cairo_line_to(cr, x + cos(a) * l, y + sin(a) * l); cairo_stroke(cr);
    }
    cairo_restore(cr);

    /* triple border and corners */
    double b1 = 9 * s, b2 = 17 * s, b3 = 21 * s;
    ab_rgba(cr, "#6b4a1a", 1); cairo_set_line_width(cr, 3.2 * s); cairo_rectangle(cr, b1, b1, W - 2 * b1, H - 2 * b1); cairo_stroke(cr);
    ab_rgba(cr, "#a8782e", 1); cairo_set_line_width(cr, 1.1 * s); cairo_rectangle(cr, b2, b2, W - 2 * b2, H - 2 * b2); cairo_stroke(cr);
    ab_rgba(cr, "#a8782e", 0.7); cairo_set_line_width(cr, 0.8 * s); cairo_rectangle(cr, b3, b3, W - 2 * b3, H - 2 * b3); cairo_stroke(cr);
    ab_corner(cr, b2, b2, 1, 1, s); ab_corner(cr, W - b2, b2, -1, 1, s);
    ab_corner(cr, b2, H - b2, 1, -1, s); ab_corner(cr, W - b2, H - b2, -1, -1, s);
    ab_rgba(cr, "#7a5420", 1);
    ab_diamond(cr, W / 2.0, b2, 4.5 * s); ab_diamond(cr, W / 2.0, H - b2, 4.5 * s);

    /* heading */
    double y = 34 * s;
    {
        PangoLayout *l = ab_layout(cr, script, 40 * s, AB.heading, 1.2 * s);
        double lw = ab_lw(l);
        if (lw > W - 2 * padx) { g_object_unref(l); l = ab_layout(cr, script, 40 * s * (W - 2 * padx) / lw, AB.heading, 0); lw = ab_lw(l); }
        double x = (W - lw) / 2.0;
        ab_rgba(cr, "#fff3cf", 0.9); cairo_move_to(cr, x + 1.3 * s, y + 1.3 * s); pango_cairo_show_layout(cr, l);   /* letterpress highlight */
        ab_rgba(cr, "#14295a", 1); cairo_move_to(cr, x, y); pango_cairo_show_layout(cr, l);
        g_object_unref(l);
    }
    y += 54 * s;
    {
        PangoLayout *l = ab_layout(cr, script, 17 * s, "Officers, Petty Officers and Crew of the Network Navigator", 0);
        double lw = ab_lw(l), x = (W - lw) / 2.0;
        if (lw > W - 2 * padx) { pango_layout_set_width(l, (int)((W - 2 * padx) * PANGO_SCALE)); pango_layout_set_alignment(l, PANGO_ALIGN_CENTER); x = padx; }
        ab_rgba(cr, "#5a3d16", 1); cairo_move_to(cr, x, y); pango_cairo_show_layout(cr, l); g_object_unref(l);
    }
    y += 30 * s;
    ab_fade_rule(cr, padx * 0.7, W - padx * 0.7, y + 16 * s, 24 * s, 1.4 * s, s);
    ab_star(cr, W / 2.0, y + 16 * s, 13 * s, "#14295a", "#b8862f");
    y += 46 * s;

    /* column heads */
    double x_num = padx, x_name = padx + 62 * s, x_rank = W - padx;
    {
        const char *t[3] = { "No.", "Name", "Rank" };
        for (int i = 0; i < 3; i++) {
            PangoLayout *l = ab_layout(cr, serif, 12 * s, t[i], 2.2 * s);
            double x = i == 0 ? x_num : i == 1 ? x_name : x_rank - ab_lw(l);
            ab_rgba(cr, "#5a3d16", 1); cairo_move_to(cr, x, y + 4 * s); pango_cairo_show_layout(cr, l); g_object_unref(l);
        }
        ab_rgba(cr, "#6b4a1a", 1); cairo_set_line_width(cr, 1.6 * s);
        cairo_move_to(cr, padx, y + 28 * s); cairo_line_to(cr, W - padx, y + 28 * s); cairo_stroke(cr);
        cairo_set_line_width(cr, 0.7 * s);
        cairo_move_to(cr, padx, y + 31 * s); cairo_line_to(cr, W - padx, y + 31 * s); cairo_stroke(cr);
    }
    y += 36 * s;

    /* rows */
    int rows = ab_rows();
    double rh = 40 * s;
    for (int i = 0; i < rows; i++) {
        double top = y + i * rh;
        gboolean real = i < (int)AB.crew->len;
        if (i % 2 == 0) { ab_rgba(cr, "#c9a45a", 0.10); cairo_rectangle(cr, padx - 6 * s, top, W - 2 * padx + 12 * s, rh); cairo_fill(cr); }
        char rn[24]; ab_roman(i + 1, rn, sizeof rn); g_strlcat(rn, ".", sizeof rn);
        PangoLayout *ln = ab_layout(cr, serif, 14 * s, rn, 0.6 * s);
        ab_rgba(cr, real ? "#5a3d16" : "#a58a58", real ? 1 : 0.7);
        cairo_move_to(cr, x_num, top + (rh - ab_lh(ln)) / 2.0); pango_cairo_show_layout(cr, ln); g_object_unref(ln);
        if (real) {
            AbCrew *c = AB.crew->pdata[i];
            char *up = g_utf8_strup(c->rank, -1);
            PangoLayout *lr = ab_layout(cr, serif, 13 * s, up, 1.6 * s);
            double cap = (x_rank - x_name) * 0.42, rw = ab_lw(lr);
            if (rw > cap) { pango_layout_set_width(lr, (int)(cap * PANGO_SCALE)); pango_layout_set_ellipsize(lr, PANGO_ELLIPSIZE_END); rw = ab_lw(lr); }
            double avail = x_rank - rw - x_name - 26 * s;
            PangoLayout *lm = ab_layout(cr, script, 24 * s, c->name, 0);
            if (ab_lw(lm) > MAX(avail, 40 * s)) { pango_layout_set_width(lm, (int)(MAX(avail, 40 * s) * PANGO_SCALE)); pango_layout_set_ellipsize(lm, PANGO_ELLIPSIZE_END); }
            double nw = ab_lw(lm), by = top + (rh - ab_lh(lm)) / 2.0 + 1 * s;
            ab_rgba(cr, "#14295a", 1); cairo_move_to(cr, x_name, by); pango_cairo_show_layout(cr, lm);
            double base = by + ab_baseline(lm);
            ab_rgba(cr, "#7a5a2a", 0.75);                              /* dotted leader */
            for (double dx = x_name + nw + 12 * s; dx < x_rank - rw - 12 * s; dx += 7 * s) { cairo_arc(cr, dx, base - 1.5 * s, 0.9 * s, 0, 2 * G_PI); cairo_fill(cr); }
            ab_rgba(cr, "#7b1f12", 1); cairo_move_to(cr, x_rank - rw, top + (rh - ab_lh(lr)) / 2.0); pango_cairo_show_layout(cr, lr);
            g_object_unref(lm); g_object_unref(lr); g_free(up);
        }
        ab_rgba(cr, "#8a6a30", 0.45); cairo_set_line_width(cr, 0.8 * s);
        cairo_move_to(cr, padx - 6 * s, top + rh); cairo_line_to(cr, W - padx + 6 * s, top + rh); cairo_stroke(cr);
    }
    if (!AB.crew->len) {
        PangoLayout *l = ab_layout(cr, script, 21 * s, "The roster awaits its first signature.", 0);
        ab_rgba(cr, "#14295a", 0.9); cairo_move_to(cr, (W - ab_lw(l)) / 2.0, y + 1 * rh + (rh - ab_lh(l)) / 2.0); pango_cairo_show_layout(cr, l); g_object_unref(l);
        l = ab_layout(cr, script, 16 * s, "Add names and ranks under Options, Ship's manifest.", 0);
        ab_rgba(cr, "#5a3d16", 0.9); cairo_move_to(cr, (W - ab_lw(l)) / 2.0, y + 2 * rh + (rh - ab_lh(l)) / 2.0); pango_cairo_show_layout(cr, l); g_object_unref(l);
    }
    y += rows * rh;

    /* footer */
    ab_fade_rule(cr, padx * 0.7, W - padx * 0.7, y + 18 * s, 16 * s, 1.2 * s, s);
    ab_star(cr, W / 2.0, y + 18 * s, 8 * s, "#7b1f12", "#b8862f");
    {
        char *t = AB.crew->len ? g_strdup_printf("%u souls aboard  \xC2\xB7  Fair winds and following seas", AB.crew->len) : g_strdup("Fair winds and following seas");
        PangoLayout *l = ab_layout(cr, script, 17 * s, t, 0);
        ab_rgba(cr, "#5a3d16", 1); cairo_move_to(cr, (W - ab_lw(l)) / 2.0, y + 36 * s); pango_cairo_show_layout(cr, l);
        g_object_unref(l); g_free(t);
    }
    return TRUE;
}
static void ab_manifest_alloc(GtkWidget *da, GdkRectangle *a, gpointer d) {
    int h = ab_manifest_height(a->width);
    int cur; gtk_widget_get_size_request(da, NULL, &cur);
    if (cur != h) gtk_widget_set_size_request(da, -1, h);
}
static void ab_manifest_a11y(void) {
    if (!AB.manifest) return;
    GString *g = g_string_new(AB.heading);
    if (!AB.crew->len) g_string_append(g, ". The roster is empty.");
    for (guint i = 0; i < AB.crew->len; i++) { AbCrew *c = AB.crew->pdata[i]; g_string_append_printf(g, ". %s%s%s", c->rank, *c->rank ? ": " : "", c->name); }
    AtkObject *ao = gtk_widget_get_accessible(AB.manifest);
    if (ao) { atk_object_set_name(ao, "Ship's manifest"); atk_object_set_description(ao, g->str); }
    g_string_free(g, TRUE);
}
static void about_changed(void) {          /* crew, heading or logo changed: redraw everything that shows them */
    ab_manifest_a11y();
    if (AB.manifest) { gtk_widget_queue_resize(AB.manifest); gtk_widget_queue_draw(AB.manifest); }
}

/* ------------------------------------------------------- the About panel */
static double ab_px_per_cm(void) {
    GdkDisplay *dp = gdk_display_get_default();
    GdkWindow *gw = AB.app && AB.app->window ? gtk_widget_get_window(AB.app->window) : NULL;
    GdkMonitor *mon = gw ? gdk_display_get_monitor_at_window(dp, gw) : gdk_display_get_primary_monitor(dp);
    double ppmm = 96.0 / 25.4;
    if (mon) {
        GdkRectangle g; gdk_monitor_get_geometry(mon, &g);
        int mm = gdk_monitor_get_width_mm(mon);
        if (mm > 0 && g.width > 0) ppmm = (double)g.width / mm;
    }
    return CLAMP(ppmm, 3.0, 5.5) * 10.0;      /* a bogus monitor size must not make the panel tiny or huge */
}
static gboolean ab_child_pos(GtkOverlay *o, GtkWidget *w, GdkRectangle *r, gpointer d) {
    if (w != AB.frame) return FALSE;
    int ow = gtk_widget_get_allocated_width(GTK_WIDGET(o)), oh = gtk_widget_get_allocated_height(GTK_WIDGET(o));
    double pc = ab_px_per_cm();
    int W = (int)MIN(AB_W_CM * pc, ow * 0.96), H = (int)MIN(AB_H_CM * pc, oh * 0.96);
    r->width = MAX(W, 120); r->height = MAX(H, 120);
    r->x = MAX(0, (ow - r->width) / 2); r->y = MAX(0, (oh - r->height) / 2);
    return TRUE;
}
static gboolean ab_idle_logo(gpointer d) {
    int px = GPOINTER_TO_INT(d);
    if (px != AB.logo_px || !gtk_image_get_storage_type(GTK_IMAGE(AB.logo_img))) { AB.logo_px = px; ab_set_image(AB.logo_img, px, FALSE); }
    return G_SOURCE_REMOVE;
}
static void ab_content_alloc(GtkWidget *w, GdkRectangle *a, gpointer d) {
    int px = CLAMP((int)(a->width * 0.46), 170, 400);
    if (abs(px - AB.logo_px) > 6) g_idle_add(ab_idle_logo, GINT_TO_POINTER(px));
}
static gboolean ab_content_draw(GtkWidget *w, cairo_t *cr, gpointer d) {
    int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    cairo_pattern_t *g = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.035, 0.105, 0.270);
    cairo_pattern_add_color_stop_rgb(g, 0.45, 0.055, 0.170, 0.400);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.030, 0.090, 0.230);
    cairo_set_source(cr, g); cairo_paint(cr); cairo_pattern_destroy(g);
    cairo_pattern_t *glow = cairo_pattern_create_radial(W / 2.0, 24 + AB.logo_px / 2.0, AB.logo_px * 0.25, W / 2.0, 24 + AB.logo_px / 2.0, AB.logo_px * 0.85);
    cairo_pattern_add_color_stop_rgba(glow, 0, 0.85, 0.66, 0.25, 0.30);
    cairo_pattern_add_color_stop_rgba(glow, 1, 0.85, 0.66, 0.25, 0.0);
    cairo_set_source(cr, glow); cairo_paint(cr); cairo_pattern_destroy(glow);
    guint32 st = 777;                                      /* stars */
    for (int i = 0; i < 140; i++) {
        double x = ab_rnd(&st) % (guint)MAX(W, 1), y = ab_rnd(&st) % (guint)MAX(H, 1), r = 0.5 + (ab_rnd(&st) % 10) / 9.0;
        cairo_set_source_rgba(cr, 1, 0.96, 0.82, 0.25 + (ab_rnd(&st) % 60) / 100.0);
        cairo_arc(cr, x, y, r, 0, 2 * G_PI); cairo_fill(cr);
    }
    return FALSE;                                          /* children are drawn on top */
}
static void about_raise(void) {
    if (AB.frame && AB.shown && AB.app && gtk_widget_get_parent(AB.frame) == AB.app->overlay) gtk_overlay_reorder_overlay(GTK_OVERLAY(AB.app->overlay), AB.frame, -1);
}
/* the assistant panel's own GDK window would stay on top of the About window, so it steps aside while About is open */
static void ab_panel_aside(gboolean aside) {
    if (P.rev && gtk_widget_get_parent(P.rev) == AB.app->overlay) gtk_widget_set_child_visible(P.rev, !aside);
    gtk_widget_queue_draw(AB.app->overlay);
}
static void about_show(gboolean show) {
    if (!AB.frame) return;
    AB.shown = show;
    ab_panel_aside(show);
    gtk_widget_set_visible(AB.frame, show);
    if (show) { about_raise(); gtk_widget_grab_focus(AB.close_btn); gtk_widget_queue_resize(AB.manifest); }
}
static void on_about_btn(GtkButton *b, gpointer d) { about_show(!AB.shown); }
static void on_about_close(GtkButton *b, gpointer d) { about_show(FALSE); }
static gboolean on_about_key(GtkWidget *w, GdkEventKey *e, gpointer d) {
    if (e->keyval == GDK_KEY_Escape) { about_show(FALSE); return TRUE; }
    return FALSE;
}

/* header button, packed right after the Security Alerts */
static void about_build(BrowserApp *app, GtkWidget *hb) {
    AB.app = app;
    if (!AB.crew) AB.crew = g_ptr_array_new_with_free_func(ab_crew_free);
    ab_load(); ab_load_custom_logo();
    GtkCssProvider *cp = gtk_css_provider_new();
    gtk_css_provider_load_from_data(cp,
        "button.nn-about { background-image: none; background-color: transparent; border: 1px solid transparent; border-radius: 50%; padding: 1px; min-width: 0; min-height: 0; box-shadow: none; }\n"
        "button.nn-about:hover { background-color: rgba(201,162,75,0.28); border-color: rgba(201,162,75,0.75); }\n"
        "button.nn-about:focus { border-color: rgba(201,162,75,0.75); }\n", -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(cp), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 2);
    g_object_unref(cp);
    AB.btn = gtk_button_new();
    AB.btn_img = gtk_image_new();
    gtk_container_add(GTK_CONTAINER(AB.btn), AB.btn_img);
    gtk_style_context_add_class(gtk_widget_get_style_context(AB.btn), "nn-about");
    gtk_widget_set_focus_on_click(AB.btn, FALSE);
    gtk_widget_set_valign(AB.btn, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_start(AB.btn, 6);
    hx_acc(AB.btn, "About Network Navigator", "About Network Navigator: logo, ship's manifest and crew");
    g_signal_connect(AB.btn, "clicked", G_CALLBACK(on_about_btn), NULL);
    ab_set_image(AB.btn_img, 38, TRUE);
    gtk_widget_show_all(AB.btn);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(hb), AB.btn);
}

/* the floating panel; call once the overlay exists */
static void about_init_overlay(BrowserApp *app) {
    AB.app = app;
    AB.frame = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(AB.frame), "acds-float");
    hx_acc(AB.frame, "About Network Navigator", NULL);
    g_signal_connect(AB.frame, "key-press-event", G_CALLBACK(on_about_key), NULL);

    GtkWidget *tb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *tl = gtk_label_new("Network Navigator  \xE2\x80\x94  About");
    gtk_style_context_add_class(gtk_widget_get_style_context(tb), "acds-float-title");
    gtk_label_set_xalign(GTK_LABEL(tl), 0);
    gtk_box_pack_start(GTK_BOX(tb), tl, TRUE, TRUE, 0);
    AB.close_btn = gtk_button_new_with_label("Close");
    gtk_widget_set_focus_on_click(AB.close_btn, FALSE);
    hx_acc(AB.close_btn, "Close the About window", "Close (Esc)");
    g_signal_connect(AB.close_btn, "clicked", G_CALLBACK(on_about_close), NULL);
    gtk_box_pack_end(GTK_BOX(tb), AB.close_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(AB.frame), tb, FALSE, FALSE, 0);

    AB.scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(AB.scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(AB.scroll), GTK_SHADOW_NONE);
    AB.content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_app_paintable(AB.content, TRUE);
    { GtkCssProvider *tp = gtk_css_provider_new();                 /* the theme must not paint over the night sky */
      gtk_css_provider_load_from_data(tp, "* { background-color: transparent; background-image: none; }", -1, NULL);
      gtk_style_context_add_provider(gtk_widget_get_style_context(AB.content), GTK_STYLE_PROVIDER(tp), GTK_STYLE_PROVIDER_PRIORITY_USER);
      g_object_unref(tp); }
    g_signal_connect(AB.content, "draw", G_CALLBACK(ab_content_draw), NULL);
    g_signal_connect(AB.content, "size-allocate", G_CALLBACK(ab_content_alloc), NULL);
    AB.logo_px = 340;
    AB.logo_img = gtk_image_new();
    gtk_widget_set_halign(AB.logo_img, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(AB.logo_img, 24); gtk_widget_set_margin_bottom(AB.logo_img, 22);
    { AtkObject *ao = gtk_widget_get_accessible(AB.logo_img); if (ao) atk_object_set_name(ao, "Network Navigator logo: a brass compass rose. The C will set you free. Join the adventure."); }
    ab_set_image(AB.logo_img, AB.logo_px, FALSE);
    gtk_box_pack_start(GTK_BOX(AB.content), AB.logo_img, FALSE, FALSE, 0);
    AB.manifest = gtk_drawing_area_new();
    g_signal_connect(AB.manifest, "draw", G_CALLBACK(ab_manifest_draw), NULL);
    g_signal_connect(AB.manifest, "size-allocate", G_CALLBACK(ab_manifest_alloc), NULL);
    gtk_widget_set_margin_start(AB.manifest, 28); gtk_widget_set_margin_end(AB.manifest, 28); gtk_widget_set_margin_bottom(AB.manifest, 28);
    gtk_widget_set_halign(AB.manifest, GTK_ALIGN_FILL);
    gtk_widget_set_size_request(AB.manifest, 300, ab_manifest_height(700));
    ab_manifest_a11y();
    gtk_box_pack_start(GTK_BOX(AB.content), AB.manifest, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(AB.scroll), AB.content);
    { GtkWidget *vp = gtk_bin_get_child(GTK_BIN(AB.scroll)); if (GTK_IS_VIEWPORT(vp)) gtk_viewport_set_shadow_type(GTK_VIEWPORT(vp), GTK_SHADOW_NONE); }
    gtk_box_pack_start(GTK_BOX(AB.frame), AB.scroll, TRUE, TRUE, 0);

    gtk_widget_set_halign(AB.frame, GTK_ALIGN_FILL); gtk_widget_set_valign(AB.frame, GTK_ALIGN_FILL);
    gtk_widget_show_all(AB.frame);                 /* children visible now; the frame itself starts hidden */
    gtk_widget_set_no_show_all(AB.frame, TRUE);
    gtk_overlay_add_overlay(GTK_OVERLAY(app->overlay), AB.frame);
    g_signal_connect(app->overlay, "get-child-position", G_CALLBACK(ab_child_pos), NULL);
    gtk_widget_hide(AB.frame);
}

/* ------------------------------------------------------------ Options page */
static void ab_msg(const char *m) { if (AB.o_msg) gtk_label_set_text(GTK_LABEL(AB.o_msg), m); }
static void ab_opt_refresh(void) {
    if (!AB.o_list) return;
    GList *kids = gtk_container_get_children(GTK_CONTAINER(AB.o_list));
    for (GList *k = kids; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(kids);
    for (guint i = 0; i < AB.crew->len; i++) {
        AbCrew *c = AB.crew->pdata[i];
        GtkWidget *row = gtk_list_box_row_new(), *l = gtk_label_new(NULL);
        char *n = g_markup_escape_text(c->name, -1), *r = g_markup_escape_text(c->rank, -1);
        char *m = g_strdup_printf("<b>%s</b>%s%s", n, *c->rank ? "   \xE2\x80\x94   " : "", r);
        gtk_label_set_markup(GTK_LABEL(l), m); g_free(n); g_free(r); g_free(m);
        gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END);
        gtk_container_add(GTK_CONTAINER(row), l);
        gtk_list_box_insert(GTK_LIST_BOX(AB.o_list), row, -1);
    }
    if (!AB.crew->len) {
        GtkWidget *row = gtk_list_box_row_new(), *l = gtk_label_new("(nobody yet - add the first name below)");
        gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_container_add(GTK_CONTAINER(row), l);
        gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);
        gtk_list_box_insert(GTK_LIST_BOX(AB.o_list), row, -1);
    }
    gtk_widget_show_all(AB.o_list);
    char *lt = AB.logo_path ? g_path_get_basename(AB.logo_path) : g_strdup("Built-in Network Navigator logo");
    gtk_label_set_text(GTK_LABEL(AB.o_logo_lbl), lt); g_free(lt);
}
static int ab_selected(void) {
    GtkListBoxRow *r = gtk_list_box_get_selected_row(GTK_LIST_BOX(AB.o_list));
    return (r && AB.crew->len) ? gtk_list_box_row_get_index(r) : -1;
}
static void ab_select(int i) {
    GtkListBoxRow *r = i >= 0 ? gtk_list_box_get_row_at_index(GTK_LIST_BOX(AB.o_list), i) : NULL;
    if (r) gtk_list_box_select_row(GTK_LIST_BOX(AB.o_list), r);
}
static void ab_on_row_selected(GtkListBox *lb, GtkListBoxRow *r, gpointer d) {
    int i = ab_selected();
    if (i < 0) return;
    AbCrew *c = AB.crew->pdata[i];
    AB.upd = TRUE;
    gtk_entry_set_text(GTK_ENTRY(AB.o_name), c->name);
    gtk_entry_set_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(AB.o_rank))), c->rank);
    AB.upd = FALSE;
}
static gboolean ab_read_fields(char *name, size_t nn, char *rank, size_t rn) {
    g_strlcpy(name, gtk_entry_get_text(GTK_ENTRY(AB.o_name)), nn);
    g_strlcpy(rank, gtk_entry_get_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(AB.o_rank)))), rn);
    ab_clean(name, AB_NAME_MAX); ab_clean(rank, AB_RANK_MAX);
    if (!*name) { ab_msg("Type a name first."); gtk_widget_grab_focus(AB.o_name); return FALSE; }
    return TRUE;
}
static void ab_commit(const char *msg) {
    ab_save(); ab_opt_refresh(); about_changed(); ab_msg(msg);
}
static void ab_on_add(GtkWidget *w, gpointer d) {
    char n[AB_NAME_MAX * 4 + 4], r[AB_RANK_MAX * 4 + 4];
    if (!ab_read_fields(n, sizeof n, r, sizeof r)) return;
    if (AB.crew->len >= AB_MAX_CREW) { ab_msg("The manifest is full."); return; }
    ab_add_crew(n, r);
    gtk_entry_set_text(GTK_ENTRY(AB.o_name), "");
    ab_commit("Added to the manifest.");
    ab_select((int)AB.crew->len - 1);
    gtk_widget_grab_focus(AB.o_name);
}
static void ab_on_update(GtkWidget *w, gpointer d) {
    int i = ab_selected();
    if (i < 0) { ab_msg("Pick a name in the list first, change it, then press Update."); return; }
    char n[AB_NAME_MAX * 4 + 4], r[AB_RANK_MAX * 4 + 4];
    if (!ab_read_fields(n, sizeof n, r, sizeof r)) return;
    AbCrew *c = AB.crew->pdata[i];
    g_free(c->name); g_free(c->rank); c->name = g_strdup(n); c->rank = g_strdup(r);
    ab_commit("Updated.");
    ab_select(i);
}
static gboolean ab_disarm(gpointer d) { AB.o_arm = 0; if (AB.o_del) gtk_button_set_label(GTK_BUTTON(AB.o_del), "Remove"); return G_SOURCE_REMOVE; }
static void ab_on_remove(GtkWidget *w, gpointer d) {
    int i = ab_selected();
    if (i < 0) { ab_msg("Pick a name in the list first."); return; }
    if (!AB.o_arm) { gtk_button_set_label(GTK_BUTTON(AB.o_del), "Sure?"); AB.o_arm = g_timeout_add_seconds(4, ab_disarm, NULL); return; }
    g_source_remove(AB.o_arm); ab_disarm(NULL);
    g_ptr_array_remove_index(AB.crew, (guint)i);
    ab_commit("Removed.");
    ab_select(MIN(i, (int)AB.crew->len - 1));
}
static void ab_on_move(GtkWidget *w, gpointer d) {
    int i = ab_selected(), to = i + GPOINTER_TO_INT(d);
    if (i < 0) { ab_msg("Pick a name in the list first."); return; }
    if (to < 0 || to >= (int)AB.crew->len) return;
    gpointer a = AB.crew->pdata[i]; AB.crew->pdata[i] = AB.crew->pdata[to]; AB.crew->pdata[to] = a;
    ab_commit("Moved.");
    ab_select(to);
}
static void ab_on_heading(GtkEditable *e, gpointer d) {
    if (AB.upd) return;
    char h[AB_NAME_MAX * 4 + 4];
    g_strlcpy(h, gtk_entry_get_text(GTK_ENTRY(e)), sizeof h); ab_clean(h, AB_NAME_MAX);
    g_free(AB.heading); AB.heading = g_strdup(*h ? h : "Ship's Manifest");
    ab_save(); about_changed();
}
static void ab_on_logo_pick(GtkWidget *w, gpointer d) {
    GtkWidget *dlg = gtk_file_chooser_dialog_new("Choose a logo for the About window", GTK_WINDOW(AB.app->window), GTK_FILE_CHOOSER_ACTION_OPEN,
                                                 "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, "Pictures (PNG, JPEG, SVG, WebP, GIF)");
    gtk_file_filter_add_pixbuf_formats(f);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dlg), f);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *fn = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        GdkPixbuf *pb = fn ? gdk_pixbuf_new_from_file_at_size(fn, 1024, 1024, NULL) : NULL;
        if (pb) {
            g_clear_object(&AB.src_custom); AB.src_custom = pb;
            g_free(AB.logo_path); AB.logo_path = g_strdup(fn);
            ab_save(); ab_refresh_logos(); ab_opt_refresh(); ab_msg("Logo changed. It is used by the header icon and the About window.");
        } else ab_msg("That file could not be read as a picture.");
        g_free(fn);
    }
    gtk_widget_destroy(dlg);
}
static void ab_on_logo_reset(GtkWidget *w, gpointer d) {
    g_clear_object(&AB.src_custom); g_free(AB.logo_path); AB.logo_path = NULL;
    ab_save(); ab_refresh_logos(); ab_opt_refresh(); ab_msg("Back to the built-in logo.");
}
static void ab_on_open(GtkWidget *w, gpointer d) { about_show(TRUE); }
static void about_options_refresh(void) {
    if (!AB.o_list) return;
    AB.upd = TRUE; gtk_entry_set_text(GTK_ENTRY(AB.o_head), AB.heading); AB.upd = FALSE;
    ab_opt_refresh();
}
static GtkWidget *about_build_options_section(BrowserApp *app) {
    AB.app = app;
    if (!AB.crew) { AB.crew = g_ptr_array_new_with_free_func(ab_crew_free); ab_load(); }
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *hint = gtk_label_new("The names and ranks shown in the About window (click the logo in the header bar). Pick a row to edit or move it.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0); gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
    gtk_box_pack_start(GTK_BOX(box), hint, FALSE, FALSE, 0);

    GtkWidget *hr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *hl = gtk_label_new("Heading");
    AB.o_head = gtk_entry_new(); gtk_entry_set_max_length(GTK_ENTRY(AB.o_head), AB_NAME_MAX); gtk_entry_set_width_chars(GTK_ENTRY(AB.o_head), 8);
    gtk_entry_set_text(GTK_ENTRY(AB.o_head), AB.heading);
    hx_acc(AB.o_head, "Manifest heading", "The large title at the top of the manifest");
    g_signal_connect(AB.o_head, "changed", G_CALLBACK(ab_on_heading), NULL);
    gtk_box_pack_start(GTK_BOX(hr), hl, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(hr), AB.o_head, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), hr, FALSE, FALSE, 0);

    AB.o_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(AB.o_list), GTK_SELECTION_SINGLE);
    g_signal_connect(AB.o_list, "row-selected", G_CALLBACK(ab_on_row_selected), NULL);
    hx_acc(AB.o_list, "Crew list", NULL);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(sw), 150);
    gtk_container_add(GTK_CONTAINER(sw), AB.o_list);
    gtk_box_pack_start(GTK_BOX(box), sw, FALSE, FALSE, 0);

    GtkWidget *fr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    AB.o_name = gtk_entry_new(); gtk_entry_set_max_length(GTK_ENTRY(AB.o_name), AB_NAME_MAX); gtk_entry_set_width_chars(GTK_ENTRY(AB.o_name), 6);
    gtk_entry_set_placeholder_text(GTK_ENTRY(AB.o_name), "Name"); gtk_widget_set_hexpand(AB.o_name, TRUE);
    hx_acc(AB.o_name, "Name", "Name of the sailor");
    g_signal_connect(AB.o_name, "activate", G_CALLBACK(ab_on_add), NULL);
    AB.o_rank = gtk_combo_box_text_new_with_entry();
    static const char *ranks[] = { "Admiral", "Captain", "Commander", "Lieutenant Commander", "Lieutenant", "Ensign", "Master Chief", "Chief Petty Officer",
                                   "Petty Officer", "Navigator", "Quartermaster", "Boatswain", "First Mate", "Helmsman", "Radioman", "Able Seaman",
                                   "Ordinary Seaman", "Ship's Cook", "Deckhand", "Cabin Boy", NULL };
    for (int i = 0; ranks[i]; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(AB.o_rank), ranks[i]);
    GtkWidget *re = gtk_bin_get_child(GTK_BIN(AB.o_rank));
    gtk_entry_set_max_length(GTK_ENTRY(re), AB_RANK_MAX); gtk_entry_set_width_chars(GTK_ENTRY(re), 10);
    gtk_entry_set_placeholder_text(GTK_ENTRY(re), "Rank");
    hx_acc(AB.o_rank, "Rank", "Rank: pick one or type your own");
    g_signal_connect(re, "activate", G_CALLBACK(ab_on_add), NULL);
    gtk_box_pack_start(GTK_BOX(fr), AB.o_name, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(fr), AB.o_rank, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), fr, FALSE, FALSE, 0);

    GtkWidget *br = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *add = gtk_button_new_with_label("Add"), *upd = gtk_button_new_with_label("Update"), *up = gtk_button_new_with_label("\xE2\x96\xB2"), *dn = gtk_button_new_with_label("\xE2\x96\xBC");
    AB.o_del = gtk_button_new_with_label("Remove");
    hx_acc(add, "Add to the manifest", "Add this name and rank to the end of the list (Enter in the name box does the same)");
    hx_acc(upd, "Update the selected entry", "Replace the selected entry with the name and rank typed above");
    hx_acc(up, "Move up", "Move the selected entry up"); hx_acc(dn, "Move down", "Move the selected entry down");
    hx_acc(AB.o_del, "Remove the selected entry", "Remove the selected entry (press twice)");
    g_signal_connect(add, "clicked", G_CALLBACK(ab_on_add), NULL);
    g_signal_connect(upd, "clicked", G_CALLBACK(ab_on_update), NULL);
    g_signal_connect(up, "clicked", G_CALLBACK(ab_on_move), GINT_TO_POINTER(-1));
    g_signal_connect(dn, "clicked", G_CALLBACK(ab_on_move), GINT_TO_POINTER(1));
    g_signal_connect(AB.o_del, "clicked", G_CALLBACK(ab_on_remove), NULL);
    gtk_box_pack_start(GTK_BOX(br), add, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(br), upd, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(br), up, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(br), dn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(br), AB.o_del, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), br, FALSE, FALSE, 0);

    GtkWidget *lr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *ll = gtk_label_new("Logo:");
    AB.o_logo_lbl = gtk_label_new(""); gtk_label_set_xalign(GTK_LABEL(AB.o_logo_lbl), 0); gtk_label_set_ellipsize(GTK_LABEL(AB.o_logo_lbl), PANGO_ELLIPSIZE_MIDDLE);
    GtkWidget *pick = gtk_button_new_with_label("Change logo..."), *rst = gtk_button_new_with_label("Use built-in"), *opn = gtk_button_new_with_label("Open About");
    hx_acc(pick, "Change the logo", "Choose a picture from your disk for the header icon and the About window");
    hx_acc(rst, "Use the built-in logo", NULL); hx_acc(opn, "Open the About window", NULL);
    g_signal_connect(pick, "clicked", G_CALLBACK(ab_on_logo_pick), NULL);
    g_signal_connect(rst, "clicked", G_CALLBACK(ab_on_logo_reset), NULL);
    g_signal_connect(opn, "clicked", G_CALLBACK(ab_on_open), NULL);
    gtk_box_pack_start(GTK_BOX(lr), ll, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(lr), AB.o_logo_lbl, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), lr, FALSE, FALSE, 0);
    GtkWidget *lr2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(lr2), pick, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(lr2), rst, FALSE, FALSE, 0); gtk_box_pack_end(GTK_BOX(lr2), opn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), lr2, FALSE, FALSE, 0);

    AB.o_msg = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(AB.o_msg), 0); gtk_label_set_line_wrap(GTK_LABEL(AB.o_msg), TRUE);
    gtk_box_pack_start(GTK_BOX(box), AB.o_msg, FALSE, FALSE, 0);
    ab_opt_refresh();
    return box;
}
