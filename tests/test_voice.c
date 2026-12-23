/* Voice module tests: action parser (no GUI) and the whole turn / agent loop through the external-command backend. */
#include "../acds_voice.h"
#include <string.h>
static int fails, passes;
#define CHECK(c, ...) do { if (c) passes++; else { fails++; g_printerr("FAIL %s:%d  ", __FILE__, __LINE__); g_printerr(__VA_ARGS__); g_printerr("\n"); } } while (0)

static void parser_tests(void) {
    char *s;
    s = voice_strip_actions("Hello <<ACTION {\"tool\":\"tabs\"}>> there"); CHECK(!strcmp(s, "Hello  there"), "mid block [%s]", s); g_free(s);
    s = voice_strip_actions("Hello <<ACTION {\"tool\":\"op"); CHECK(!strcmp(s, "Hello "), "partial block [%s]", s); g_free(s);
    s = voice_strip_actions("Hello <<ACT"); CHECK(!strcmp(s, "Hello "), "partial marker [%s]", s); g_free(s);
    s = voice_strip_actions("Hello <"); CHECK(!strcmp(s, "Hello "), "lone < [%s]", s); g_free(s);
    s = voice_strip_actions("a < b and c << d"); CHECK(!strcmp(s, "a < b and c << d"), "plain angle brackets [%s]", s); g_free(s);
    s = voice_strip_actions("x <<ACTION {\"t\":\"a>>b\"}>> y"); CHECK(!strcmp(s, "x  y"), "quote-aware >> [%s]", s); g_free(s);
    s = voice_strip_actions("x <<ACTION {\"t\":\"a\\\"b>>c\"}>> y"); CHECK(!strcmp(s, "x  y"), "escaped quote [%s]", s); g_free(s);
    s = voice_strip_actions(NULL); CHECK(!strcmp(s, ""), "NULL"); g_free(s);
    GPtrArray *a = g_ptr_array_new_with_free_func(g_free);
    voice_extract_actions("t <<ACTION {\"tool\":\"open\",\"url\":\"u>>\"}>> m <<ACTION  {\"tool\":\"read\"} >> z <<ACTION {\"tool\":\"cli", a);
    CHECK(a->len == 2, "two complete blocks, got %u", a->len);
    if (a->len == 2) { CHECK(!strcmp(g_ptr_array_index(a, 0), "{\"tool\":\"open\",\"url\":\"u>>\"}"), "block0 [%s]", (char *)g_ptr_array_index(a, 0));
                       CHECK(!strcmp(g_ptr_array_index(a, 1), "{\"tool\":\"read\"}"), "block1 [%s]", (char *)g_ptr_array_index(a, 1)); }
    g_ptr_array_free(a, TRUE);
}

static GMainLoop *loop; static int replies, stops; static char *last_raw; static guint last_gen;
static gboolean on_reply(const char *raw, guint gen, gpointer ud) { (void)ud; replies++; g_free(last_raw); last_raw = g_strdup(raw); last_gen = gen; g_main_loop_quit(loop); return TRUE; }
static const char *suffix(gpointer ud) { (void)ud; return "BROWSER-TOOLS-SUFFIX"; }
static void on_stop(gpointer ud) { (void)ud; stops++; }
static gboolean timeout_cb(gpointer d) { (void)d; g_printerr("timeout\n"); g_main_loop_quit(loop); return FALSE; }
static void spin_until(gboolean (*cond)(void), int ms) {
    guint t = g_timeout_add(ms, timeout_cb, NULL);
    while (!cond()) { g_main_context_iteration(NULL, TRUE); }
    g_source_remove(t);
}
static gboolean c_replied(void) { return replies >= 1; }
static gboolean c_idle(void) { return !voice_busy(); }
static gboolean c_load(void) { return strstr(voice_backend_info(), "external command") != NULL; }

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    parser_tests();
    VoiceHooks h = { on_reply, suffix, on_stop, NULL, NULL };
    VoicePalette p; memset(&p, 0, sizeof p);
    g_strlcpy(p.accent, "#336633", 16); g_strlcpy(p.text_on_acc, "#ffffff", 16); g_strlcpy(p.view_bg, "#112211", 16); g_strlcpy(p.text_fg, "#eeeeee", 16);
    g_strlcpy(p.border, "#445544", 16); g_strlcpy(p.text_sub, "#99aa99", 16); g_strlcpy(p.accent_hover, "#55aa55", 16);
    GtkWidget *w = voice_embed_new(&h, &p);
    CHECK(w != NULL, "widget");
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL); gtk_window_set_default_size(GTK_WINDOW(win), 420, 700);
    gtk_container_add(GTK_CONTAINER(win), w); gtk_widget_show_all(win);
    loop = g_main_loop_new(NULL, FALSE);
    /* wait for the load thread to pick the external command */
    { guint t = g_timeout_add(5000, timeout_cb, NULL); while (!c_load()) g_main_context_iteration(NULL, TRUE); g_source_remove(t); }
    CHECK(c_load(), "backend info: %s", voice_backend_info());
    voice_set_palette(&p);

    /* 1: plain reply, no action: turn completes by itself */
    voice_submit("say hello", FALSE);
    CHECK(voice_busy(), "busy after submit");
    spin_until(c_idle, 8000);
    CHECK(!voice_busy(), "idle after plain reply");
    CHECK(replies == 0, "on_reply not called for a plain reply (%d)", replies);

    /* 2: reply with an action: stays busy until the host reports back, then the model gets the TOOL RESULT */
    voice_submit("please open example", FALSE);
    spin_until(c_replied, 8000);
    CHECK(replies == 1, "on_reply called once (%d)", replies);
    CHECK(last_raw && strstr(last_raw, "<<ACTION") && strstr(last_raw, "a>>b"), "raw reply keeps the action: %s", last_raw ? last_raw : "(null)");
    CHECK(voice_busy(), "still busy while the host works");
    voice_inject_result(last_gen + 7, "ignored: wrong generation");
    CHECK(voice_busy(), "stale generation ignored");
    voice_inject_result(last_gen, "Title: Example Domain");
    spin_until(c_idle, 8000);
    CHECK(!voice_busy(), "idle after the follow-up turn");
    CHECK(replies == 1, "follow-up reply had no action (%d)", replies);

    /* 3: stop while the host works */
    replies = 0; voice_submit("open it again", FALSE);
    spin_until(c_replied, 8000);
    voice_cancel();
    CHECK(!voice_busy() && stops == 1, "cancel stops the agent wait (stops=%d)", stops);
    voice_inject_result(last_gen, "late result");
    CHECK(!voice_busy(), "late result after cancel is ignored");

    /* 4: agent_done path */
    replies = 0; voice_submit("open again please", FALSE);
    spin_until(c_replied, 8000);
    voice_agent_done(last_gen);
    CHECK(!voice_busy(), "agent_done ends the turn");

    voice_note("note line"); voice_say("spoken line");
    voice_shutdown();
    g_printerr("voice tests: %d passed, %d failed\n", passes, fails);
    return fails ? 1 : 0;
}
