/* All Apps - every installed app as a small tile on one screen; OK opens it.
 * Copyright (C) 2026 IZ8UYT Sandro. Licence: GNU General Public License version 3.
 * It only lists and starts what is installed: it changes no app and no channel and it never transmits.
 * The one setting it can change, and only after # pressed twice, is the PF1 key (Setup > Keys > PF1). */
#include "cec_sdk.h"
#include <string.h>

#ifdef ITA                      /* make EXTRA_CFLAGS=-DITA: the Italian texts */
#define T(it, en) it
#else
#define T(it, en) en
#endif

#define MAXA   80
#define COLS   4
#define ROWS   5
#define PER    (COLS * ROWS)
#define HEAD_Y 20
#define HEAD_H 24
#define GRID_Y 46
#define CELL_W 58
#define CELL_H 50
#define ICON   34
#define FOOT_Y 298

#define COL_BG   RGB565(6, 11, 28)
#define COL_HEAD RGB565(18, 58, 120)
#define COL_SEL  RGB565(18, 56, 110)
#define COL_OFF  RGB565(34, 48, 78)
#define COL_Y    RGB565(255, 225, 74)
#define COL_TXT  RGB565(255, 255, 255)
#define COL_DIM  RGB565(138, 154, 184)

enum { F_S11, F_S14, F_S20, F_N };
static const int STD_ID[F_N] = { CEC_FONT_S11, CEC_FONT_S14, CEC_FONT_S20 };
static const int OEM_ID[F_N] = { FONT12, FONT16, FONT24 };
static cec_font_t s_font[F_N];
static bool s_has_font[F_N];

typedef struct { char name[16], pkg[17]; uint8_t entry, idx, pk; } app_t;   /* idx: launcher entry; pk: package, 0xFF = draw it by idx */
static app_t s_a[MAXA];
static int s_n, s_sel;
static struct { uint32_t magic; char pkg[17]; uint8_t entry; uint8_t giro; uint8_t pad[5]; uint32_t n; } s;
/* the app opened last. n goes up at every start: a skin that sees a new number after an app ended may open All Apps again
 * (TriFlash does; magic at offset 0, n at offset 28 of the data area) */
#define MAGIC 0x32504141u
_Static_assert(sizeof s == 32, "read by the skin");

/* ---- text and shapes ---- */
static int txt(int f, int y, int x, const char *t, uint16_t fg, uint16_t bg)
{
    if (s_has_font[f]) return font->text(&s_font[f], y, x, t, fg, bg);
    return gfx->text(y, x, t, OEM_ID[f], bg, fg);
}
static int txt_w(int f, const char *t) { return s_has_font[f] ? font->width(&s_font[f], t) : gfx->text_width(t, OEM_ID[f]); }
static void txt_c(int f, int y, int xc, const char *t, uint16_t fg, uint16_t bg) { txt(f, y, xc - txt_w(f, t) / 2, t, fg, bg); }
static void box(int y, int x, int w, int h, uint16_t c)           /* round corners: 3 px */
{
    gfx->fill(y, x + 3, w - 6, 1, c); gfx->fill(y + 1, x + 1, w - 2, 2, c);
    gfx->fill(y + 3, x, w, h - 6, c);
    gfx->fill(y + h - 3, x + 1, w - 2, 2, c); gfx->fill(y + h - 1, x + 3, w - 6, 1, c);
}

/* ---- the list ---- */
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int cmp(const char *a, const char *b) { while (*a && low(*a) == low(*b)) a++, b++; return low((uint8_t)*a) - low((uint8_t)*b); }
/* Asking the launcher for an entry takes about 70 ms on the radio, a package 0.2 ms: the finished list is kept in the data
 * area (offset 256) and made again only when a package was installed, updated or removed, or an entry hidden or shown. */
#define L_OFF   256u
#define L_MAGIC 0x314C4141u
static struct { uint32_t magic, sig; int32_t entries, n; } s_l;
static uint32_t pk_sig(void)
{
    const cec_pkg_t *pk = DK_MOD(cec_pkg_t, CEC_MOD_PKG, 1); cec_pkg_info_t i; uint32_t h = 2166136261u;
    if (!pk) return 0;
    for (int k = 0, n = pk->count(); k < n; k++) {
        if (!pk->info(k, &i, false)) continue;
        for (const char *c = i.name; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
        h = (h ^ i.addr) * 16777619u; h = (h ^ i.crc32) * 16777619u; h = (h ^ (uint32_t)k ^ i.state) * 16777619u;
    }
    return h ? h : 1u;
}
static void load(bool fresh)
{
    uint32_t sig = pk_sig(); cec_self_t me; cec_launch_t e; cec_pkg_info_t pi;
    const cec_pkg_t *pk = DK_MOD(cec_pkg_t, CEC_MOD_PKG, 1);
    bool ok = !fresh && sig && dk->data_read(L_OFF, &s_l, sizeof s_l) && s_l.magic == L_MAGIC && s_l.sig == sig && s_l.n >= 0 && s_l.n <= MAXA &&
              dk->data_read(L_OFF + sizeof s_l, s_a, (uint32_t)s_l.n * sizeof s_a[0]);
    if (ok) s_n = s_l.n;
    else {
        dk->self(&me); s_n = 0;
        int n = dk->entry_count();
        for (int i = 0; i < n && s_n < MAXA && i < 255; i++) {
            if (!dk->entry_info(i, &e) || !strcmp(e.pkg, me.name)) continue;
            app_t a; memset(&a, 0, sizeof a); memcpy(a.name, e.name, 15); memcpy(a.pkg, e.pkg, 16); a.entry = e.entry; a.idx = (uint8_t)i; a.pk = 0xFF;
            int p = s_n++;
            while (p > 0 && cmp(s_a[p - 1].name, a.name) > 0) { s_a[p] = s_a[p - 1]; p--; }
            s_a[p] = a;
        }
        for (int i = 0; i < s_n && pk; i++) {                       /* one entry in the package: its icon is the package's */
            int same = 0; for (int k = 0; k < s_n; k++) same += !strcmp(s_a[k].pkg, s_a[i].pkg);
            for (int k = 0, c = pk->count(); same == 1 && k < c && k < 255; k++)
                if (pk->info(k, &pi, false) && pi.state == 1 && !strcmp(pi.name, s_a[i].pkg)) s_a[i].pk = (uint8_t)k;
        }
        s_l.magic = L_MAGIC; s_l.sig = sig; s_l.entries = n; s_l.n = s_n;
        if (sig) { dk->data_write(L_OFF + sizeof s_l, s_a, (uint32_t)s_n * sizeof s_a[0]); dk->data_write(L_OFF, &s_l, sizeof s_l); }
    }
    s_sel = 0;
    for (int i = 0; i < s_n && s.magic == MAGIC; i++) if (s_a[i].entry == s.entry && !strcmp(s_a[i].pkg, s.pkg)) s_sel = i;
    dk_log("list %s", ok ? "kept" : "made");
}

/* ---- the PF1 key ---- */
static int s_pf1 = -2, s_pf1_n;                /* 1 opens All Apps, 0 something else, -1 no such setting, -2 not read yet
                                                (reading it takes seconds on the radio: only when # is pressed) */
static uint8_t s_pf1_path[2];
static char s_pf1_now[24];
static bool s_wait;
static uint32_t s_ask, s_done;                 /* waiting for the second #; the note after it */
static bool find_child(uint8_t *path, int depth, const char *name, cec_cfg_t *c)
{
    if (sys->cfg_info(path, depth, c) != 0) return false;
    int n = c->n;
    for (int i = 0; i < n; i++) {
        path[depth] = (uint8_t)i;
        if (sys->cfg_info(path, depth + 1, c) == 0 && !strcmp(c->name, name)) return true;
    }
    return false;
}
static bool is_us(const char *l) { return !strncmp(l, "All Apps", 8) && (!l[8] || l[8] == ' '); }
static void read_pf1(void)
{
    cec_cfg_t c;
    s_pf1 = -1;
    if (!sys || !find_child(s_pf1_path, 0, "Keys", &c) || !find_child(s_pf1_path, 1, "PF1", &c) || c.type != CEC_CFG_OPT) { dk_log("pf1 not found"); return; }
    s_pf1_n = c.n; s_pf1 = is_us(c.label);
    dk_sprintf(s_pf1_now, sizeof s_pf1_now, "%s", c.label);
    dk_log("pf1 = %s", c.label);
}
static bool bind_pf1(void)
{
    char o[24];
    for (int i = 0; i < s_pf1_n; i++) {
        if (sys->cfg_label(s_pf1_path, 2, i, o) < 0 || !is_us(o)) continue;
        int rc = sys->cfg_set(s_pf1_path, 2, i);
        read_pf1(); dk_log("pf1 set %d rc=%d", i, rc);
        return !rc && s_pf1 == 1;
    }
    return false;
}

/* ---- drawing ---- */
static void draw_foot(void)
{
    char b[48]; const char *t = b; uint16_t c = COL_DIM, bg = COL_BG;
    if (s_wait) { c = COL_Y; bg = COL_SEL; t = T("Leggo il tasto PF1...", "Reading the PF1 key..."); }
    else if (s_ask) {
        c = COL_Y; bg = COL_SEL; dk_sprintf(b, sizeof b, T("PF1: %s   # cambia", "PF1: %s   # change"), s_pf1_now);
        if (txt_w(F_S14, b) > 232) t = T("# ancora: PF1 apre All Apps", "# again: PF1 opens All Apps");
    } else if (s_done) { c = COL_Y; bg = COL_SEL; t = s_pf1 == 1 ? T("Fatto: PF1 apre All Apps", "Done: PF1 opens All Apps") : T("PF1 non cambiato", "PF1 not changed"); }
    else if (s_pf1 == 0 || s_pf1 == -2) { c = COL_Y; t = s_n > PER ? T("OK apri   * pagina   # tasto PF1", "OK open   * page   # PF1 key") : T("OK apri   # tasto PF1   EXIT", "OK open   # PF1 key   EXIT"); }
    else t = s_n > PER ? T("OK apri   * pagina   EXIT", "OK open   * page   EXIT") : T("frecce scegli   OK apri   EXIT", "arrows pick   OK open   EXIT");
    gfx->hline(FOOT_Y, 0, 240, COL_OFF); gfx->fill(FOOT_Y + 1, 0, 240, 320 - FOOT_Y - 1, bg);
    txt_c(F_S14, FOOT_Y + 3, 120, t, c, bg);
}
static void draw_head(void)
{
    char b[16];
    gfx->canvas_open(0, 240, HEAD_Y, HEAD_Y + HEAD_H, COL_HEAD);
    txt(F_S20, HEAD_Y + 1, 8, s_n ? s_a[s_sel].name : "All Apps", COL_Y, COL_HEAD);
    dk_sprintf(b, sizeof b, "%d/%d", s_n ? s_sel + 1 : 0, s_n);
    txt(F_S14, HEAD_Y + 5, 232 - txt_w(F_S14, b), b, COL_TXT, COL_HEAD);
    gfx->canvas_flush();
}
static void draw_cell(int i)
{
    int k = i % PER, x = 4 + (k % COLS) * CELL_W, y = GRID_Y + (k / COLS) * CELL_H;
    bool sel = i == s_sel; uint16_t bg = sel ? COL_SEL : COL_BG;
    char t[16]; const char *nm = s_a[i].name;
    if (txt_w(F_S11, nm) > CELL_W - 4 && !strncmp(nm, "CEC ", 4)) nm += 4;
    dk_sprintf(t, sizeof t, "%s", nm);
    for (int n = (int)strlen(t); n > 1 && (txt_w(F_S11, t) > CELL_W - 4 || t[n - 1] == ' '); ) t[--n] = 0;
    if (sel) { box(y, x, CELL_W, CELL_H, COL_Y); box(y + 1, x + 1, CELL_W - 2, CELL_H - 2, bg); }
    else gfx->fill(y, x, CELL_W, CELL_H, bg);
    const cec_pkg_t *pk = DK_MOD(cec_pkg_t, CEC_MOD_PKG, 1);
    if (pk && s_a[i].pk != 0xFF) pk->tile(s_a[i].pk, y + 2, x + (CELL_W - ICON) / 2, ICON, false);
    else dk->entry_tile(s_a[i].idx, y + 2, x + (CELL_W - ICON) / 2, ICON, false);
    txt_c(F_S11, y + 36, x + CELL_W / 2, t, sel ? COL_Y : COL_TXT, bg);
}
static void draw_page(void)
{
    int p0 = s_sel / PER * PER;
    gfx->fill(HEAD_Y + HEAD_H, 0, 240, 320 - HEAD_Y - HEAD_H, COL_BG);
    draw_head();
    for (int i = p0; i < s_n && i < p0 + PER; i++) draw_cell(i);
    if (!s_n) txt_c(F_S14, 150, 120, T("nessuna app installata", "no other app installed"), COL_TXT, COL_BG);
    draw_foot();
}
static void go_to(int i)
{
    if (!s_n || i == s_sel) return;
    int old = s_sel; s_sel = i;
    if (old / PER != i / PER) { draw_page(); return; }
    draw_head(); draw_cell(old); draw_cell(i);
}
/* Opened from one of the radio's lists, an app goes back to that list and the skin never sees it end. The skin (TriFlash)
 * leaves a mark in its RAM while the main screen shows; an old mark = we come from a list. Then All Apps goes to the main
 * screen once and the skin opens it again from there. giro keeps it from doing that twice. */
#define SKIN_RAM 0x20016600u
static bool from_list(void)
{
    const volatile uint32_t *w = (const volatile uint32_t *)SKIN_RAM; int k = 0;
    while (k < 3072 / 4 - 2 && (w[k] != 0x54464C31u || w[k + 1] != 0x41415050u)) k++;
    if (k >= 3072 / 4 - 2) return false;
    uint32_t d = dk->millis() - w[k + 2];
    dk_log("main seen %d ms ago", (int)d);
    if (d <= 1500u) return false;
    const cec_pkg_t *pk = DK_MOD(cec_pkg_t, CEC_MOD_PKG, 1); cec_pkg_info_t i;
    for (int j = 0, n = pk ? pk->count() : 0; j < n; j++)
        if (pk->info(j, &i, false) && i.state == 1 && (i.flags & CEC_PKGF_ACTIVE) && !strncmp(i.name, "TriFlash", 8)) return true;
    return false;
}
static void open_it(void)
{
    if (!s_n) return;
    const app_t *e = &s_a[s_sel];
    uint32_t n = s.magic == MAGIC ? s.n + 1 : dk->millis() | 1u;
    memset(&s, 0, sizeof s); s.magic = MAGIC; memcpy(s.pkg, e->pkg, sizeof s.pkg); s.entry = e->entry; s.n = n ? n : 1;
    dk->data_write(0, &s, sizeof s);
    int r = dk->launch(e->pkg, e->entry, 0);
    dk_log("open %s = %d", e->name, r);
    if (r) { load(true); draw_page(); }
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type == EV_ENC) { key = key == K_ENC_CW ? K_RIGHT : K_LEFT; type = EV_REPEAT; }      /* the knob: one by one */
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (s_ask && key != K_HASH) { s_ask = 0; draw_foot(); if (key == K_EXIT) return; }
    int up = s_sel - COLS, dn = s_sel + COLS;
    if (key == K_LEFT) go_to(s_sel ? s_sel - 1 : s_n - 1);
    else if (key == K_RIGHT) go_to(s_sel + 1 < s_n ? s_sel + 1 : 0);
    else if (key == K_UP) { if (up < 0 && s_n) { up = (s_n - 1) / COLS * COLS + s_sel; if (up >= s_n) up -= COLS; } go_to(up < 0 ? 0 : up); }
    else if (key == K_DOWN) go_to(dn < s_n ? dn : s_n && s_sel / COLS < (s_n - 1) / COLS ? s_n - 1 : s_sel % COLS);
    else if (type != EV_PRESS) return;
    else if (key == K_EXIT || key == K_SIDE_B) dk->quit();
    else if (key == K_MENU) open_it();
    else if (key == K_HASH) {
        if (s_pf1 == -2) { s_wait = true; draw_foot(); read_pf1(); s_wait = false; }
        if (s_pf1) s_done = dk->millis() | 1u;                      /* already ours, or no such key */
        else if (!s_ask) s_ask = dk->millis() | 1u;
        else { s_ask = 0; bind_pf1(); s_done = dk->millis() | 1u; }
        draw_foot();
    }
    else if (key == K_STAR && s_n > PER) { int p = s_sel / PER * PER + PER; go_to(p < s_n ? p : 0); }
}
static uint32_t s_check;                       /* once, a moment after the start: entries hidden or shown? */
static void on_tick(void)
{
    uint32_t t = dk->millis();
    if (s_check && t - s_check > 700u) { s_check = 0; if (dk->entry_count() != s_l.entries) { load(true); draw_page(); } }
    if (s_ask && t - s_ask > 6000u) { s_ask = 0; draw_foot(); }
    if (s_done && t - s_done > 3000u) { s_done = 0; draw_foot(); }
}
static void on_event(uint32_t ev, uint32_t arg) { (void)ev; (void)arg; gfx->std_status_bar(false); draw_page(); }

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .event = on_event };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules(); uint32_t t0 = dk->millis();
    if (dk->version < 3 || !dk->entry_count) return 0;
    bool ok = font && font->h.ver >= 2;
    for (int i = 0; i < F_N; i++) s_has_font[i] = ok && font->open_std(&s_font[i], STD_ID[i]);
    if (!dk->data_read(0, &s, sizeof s) || s.magic != MAGIC) memset(&s, 0, sizeof s);
    s.pkg[16] = 0;
    if (s.giro) { s.giro = 0; dk->data_write(0, &s, sizeof s); }
    else if (from_list()) {
        s.n = s.magic == MAGIC ? s.n + 1 : dk->millis() | 1u; if (!s.n) s.n = 1;
        s.magic = MAGIC; s.giro = 1; dk->data_write(0, &s, sizeof s);
        if (dk->screen_open(CEC_SCR_MAIN, 0) == 0) { dk_log("via the main screen"); return &CB; }
        s.giro = 0; dk->data_write(0, &s, sizeof s);
    }
    load(false);
    gfx->std_status_bar(false);
    draw_page();
    s_check = dk->millis() | 1u;
    dk_log("all apps %d in %d ms", s_n, (int)(dk->millis() - t0));
    return &CB;
}
