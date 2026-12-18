#include "menu.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cj.h"
#include "draw.h"
#include "sfx.h"
#include "sprite.h"
#include "ui.h"

#define NAVY UI_NAVY
#define SUN UI_SUN

/* ---------- texts (game.js) ---------- */

static const CjPage STORY[] = {
    {NULL, "Someday in the small town of Happy-city…"},
    {NULL, "The evil forces kidnapped the princess…"},
    {"For you to find !", NULL},
};
static const CjPage STORY_L4[] = {
    {NULL, "Die and save the princess taking the red path."},
    {NULL, "Or stay alive and let die the princess taking the blue path."},
};
static const CjPage ENDING[] = {
    {"You saved the princess!", NULL},
    {"Thanks for playing!", NULL},
    {NULL, "A game created by Anki"},
    {"The end…", NULL},
};
static const CjPage HELP[] = {
    {"HELP YOURSELF",
     "← → or A D move · Space, ↑ or W jump (hold to jump higher) · H level select · P pause · R restart · "
     "O settings · M sound · F11 fullscreen\n"
     "Controller: stick or D-pad move · A jump · START pause · SELECT level select · B (right button) confirm in menus · X back"},
};
static const CjPage LOCKED_RUN[] = {{"Speedrun locked", "Finish the game first: beat the Snake King in level 2-10 to unlock the speedrun."}};
static const CjPage LOCKED_LOOK[] = {{"Customize locked", "Finish the game first: beat the Snake King in level 2-10. Then the secret looks you find can be worn here."}};
static const CjPage INFO[] = {{NULL, "Press \"H\" to open the level selector"}};
static const CjPage LOSE[] = {{"You died", "Welcome to the cemetery…"}};
static const CjPage BAD[] = {{"Bad choice", "Welcome to the cemetery…"}};
static const CjPage FAIL[] = {{"Fail !", NULL}};

static const char *LEVELS[] = {"L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8", "L9", "L10"};

/* THEMES[...].page: the title card's colours */
static void page_colors(const char *theme, CjColor *a, CjColor *b) {
    static const struct { const char *name; CjColor a, b; } P[] = {
        {"sky", 0x3b8ff0ff, 0x173f86ff}, {"meadow", 0x4fa6ecff, 0x1b4f8cff}, {"sunset", 0xc95a78ff, 0x2e1b52ff},
        {"night", 0x1c3466ff, 0x060b1cff}, {"castle", 0x4b1c1cff, 0x120606ff}, {"choice", 0x6a1530ff, 0x0f1d48ff},
        {"picnic", 0x86552aff, 0x2c1a0dff}, {"grave", 0x4a2a72ff, 0x120822ff}, {"graveGreen", 0x1f5a32ff, 0x06160bff},
        {"hall", 0x7a2030ff, 0x26080eff},
    };
    size_t i;
    for (i = 0; i < sizeof P / sizeof P[0]; i++)
        if (strcmp(P[i].name, theme) == 0) { *a = P[i].a; *b = P[i].b; return; }
    *a = P[0].a; *b = P[0].b;
}

static double ease(double k) { return k < 0.5 ? 2 * k * k : 1 - (-2 * k + 2) * (-2 * k + 2) / 2; }

static int pad_mode(const CjGame *g) { return g->input.device == CJ_DEV_PAD; }

static int mouse_over(const CjGame *g, double x, double y, double w, double h) {
    const CjInput *in = &g->input;
    return in->mouse_in && in->device != CJ_DEV_PAD && in->mx >= x && in->mx <= x + w && in->my >= y && in->my <= y + h;
}

/* ---------- panels ---------- */

void menu_dialog(CjGame *g, const CjPage *pages, int n, const char *after) {
    g->overlay = CJ_OV_DIALOG;
    g->pages = pages; g->npages = n; g->page = 0;
    g->ov_focus = 0;
    snprintf(g->after_dialog, sizeof g->after_dialog, "%s", after ? after : "");
}

void menu_ending(CjGame *g) { menu_dialog(g, ENDING, 4, "end"); }
void menu_story_l4(CjGame *g) { g->iris.pages = STORY_L4; g->iris.npages = 2; }
void menu_wrong_exit(CjGame *g, const char *kind, const char *dest) {
    menu_dialog(g, strcmp(kind, "lose") == 0 ? LOSE : strcmp(kind, "bad") == 0 ? BAD : FAIL, 1, dest);
}

static void open_pause(CjGame *g) {
    if (g->screen != CJ_SC_LEVEL || g->overlay != CJ_OV_NONE || g->iris.phase) return;
    g->overlay = CJ_OV_PAUSE;
    g->ov_focus = 0;
}

void menu_focus_lost(CjGame *g) {
    if (g->state == CJ_GS_PLAY || g->state == CJ_GS_INTRO) open_pause(g);
}

static void open_opts(CjGame *g, int from_pause) {
    g->overlay = CJ_OV_OPTS;
    g->opts_from_pause = from_pause;
    g->ov_focus = -1; /* the first control drawn takes it */
}

static void close_opts(CjGame *g) {
    g->overlay = g->opts_from_pause ? CJ_OV_PAUSE : CJ_OV_NONE;
    g->ov_focus = g->opts_from_pause ? 3 : 0;
    g->opts_from_pause = 0;
}

static void dialog_next(CjGame *g) {
    sfx_play("click");
    if (g->page + 1 < g->npages) { g->page++; return; }
    g->overlay = CJ_OV_NONE;
    if (strcmp(g->after_dialog, "pause") == 0) { g->overlay = CJ_OV_PAUSE; g->ov_focus = 2; }
    else if (g->after_dialog[0]) game_go(g, g->after_dialog, 0, 0, -1, -1);
    g->after_dialog[0] = 0;
    input_take(&g->input); /* the key that closed it does not also jump */
}

static void go_select(CjGame *g) { if (!g->iris.phase && g->screen != CJ_SC_SELECT) game_go(g, "select", 0, 0, -1, -1); }

static void apply_sound(CjGame *g) { sfx_settings(g->save.muted, g->save.volume); game_persist(g); }

static void toggle_mute(CjGame *g) { g->save.muted = !g->save.muted; apply_sound(g); }

/* the buttons of the title and end screens, from the level file, in screen order */
typedef struct { double x, y, w, h; const char *label, *action; } Btn;

static int screen_buttons(const CjGame *g, Btn *out, int max) {
    int i, j, n = 0;
    if (!g->loaded) return 0;
    for (i = 0; i < g->def.nents && n < max; i++) {
        const CjEnt *e = &g->def.ents[i];
        if (strcmp(e->kind, "button") != 0) continue;
        out[n].x = e->num[0]; out[n].y = e->num[1];
        out[n].w = ent_num(e, 4, 160); out[n].h = 48;
        out[n].label = e->str[2]; out[n].action = e->str[3];
        n++;
    }
    for (i = 1; i < n; i++) /* sorted by y, then x */
        for (j = i; j > 0 && (out[j].y < out[j - 1].y || (out[j].y == out[j - 1].y && out[j].x < out[j - 1].x)); j--) {
            Btn t = out[j]; out[j] = out[j - 1]; out[j - 1] = t;
        }
    return n;
}

static void act(CjGame *g, const char *a) {
    sfx_play("click");
    if (strcmp(a, "play") == 0) menu_dialog(g, STORY, 3, "L1");
    else if (strcmp(a, "speedrun") == 0) menu_dialog(g, LOCKED_RUN, 1, NULL);   /* opens once world 2 is in */
    else if (strcmp(a, "wardrobe") == 0) menu_dialog(g, LOCKED_LOOK, 1, NULL);
    else if (strcmp(a, "options") == 0) open_opts(g, 0);
    else if (strcmp(a, "quit") == 0) g->quit = 1;
    else if (strcmp(a, "select") == 0) go_select(g);
    else if (strcmp(a, "info") == 0) menu_dialog(g, INFO, 1, NULL);
    else if (strcmp(a, "title") == 0) game_go(g, "title", 0, 0, -1, -1);
}

/* the level selector: cards 0-9, Back 11 (10 and 12, the bonus and the cemetery, come later) */
#define CARD_W 96
#define CARD_H 92
static void card_pos(int i, double *x, double *y) {
    *x = (640 - (5 * CARD_W + 4 * 14)) / 2.0 + (i % 5) * (CARD_W + 14);
    *y = 108 + (i / 5) * (CARD_H + 22);
}
static const double BACK[4] = {24, 418, 118, 42};

static void sel_pick(CjGame *g, int f) {
    if (f < 10) game_go(g, LEVELS[f], 0, 0, -1, -1);
    else act(g, "title");
}

static void select_nav(CjGame *g, int dir) { /* selectKey: 0 left, 1 right, 2 up, 3 down */
    int f = g->focus < 0 ? 0 : g->focus;
    if (dir == 1) f = f < 10 ? (f % 5 == 4 ? f : f + 1) : f;
    else if (dir == 0) f = f < 10 ? (f % 5 == 0 ? f : f - 1) : f;
    else if (dir == 3) f = f < 5 ? f + 5 : 11;
    else f = f >= 5 && f < 10 ? f - 5 : f == 11 ? 5 : f;
    if (f != g->focus) sfx_play("click");
    g->focus = f;
}

/* ---------- the panels' layout (style.css .card), shared by drawing and input ---------- */

enum { /* controls */
    C_OK, C_RESUME, C_SELECT, C_HELP, C_OPTS, C_TITLE, C_QUIT,
    C_WIN, C_FULL, C_RUM_ON, C_RUM_OFF, C_SND_ON, C_SND_OFF, C_VOL_DOWN, C_VOL_UP, C_BACK
};
typedef struct { double x, y, w, h; int id; } Ctl;
#define MAX_CTL 16

#define EM 17.92            /* the card's font size: 1.12 x 16 px */
#define CARD_W_PX 502.0     /* min(100%, 28em) */
#define PAD_X (1.6 * EM)
#define BTN_H 42.4          /* 2.15em of the buttons' 1.1em */
#define BTN_FS (1.1 * EM)
#define SEG_H 28.0

static const char *ctl_label(const CjGame *g, int id, char *buf) {
    static const char *L[] = {"OK", "Resume", "Select a level", "Help", "Settings", "Main menu", "Quit game",
                              "Windowed", "Fullscreen", "On", "Off", "On", "Off", "−", "+", "Back"};
    if (id == C_OK) return g->page < g->npages - 1 ? "Next" : "OK";
    (void)buf;
    return L[id];
}

static int ctl_checked(const CjGame *g, int id) {
    switch (id) {
    case C_WIN: return !plat_fullscreen();
    case C_FULL: return plat_fullscreen();
    case C_RUM_ON: return g->save.rumble;
    case C_RUM_OFF: return !g->save.rumble;
    case C_SND_ON: return !g->save.muted;
    case C_SND_OFF: return g->save.muted;
    default: return 0;
    }
}

/* a panel button: sun or white, navy border, a navy step under it */
static void card_button(const CjGame *g, const Ctl *c, int sun, int focus) {
    char buf[8];
    int down = g->input.mouse_down && mouse_over(g, c->x, c->y, c->w, c->h);
    double y = c->y + (down ? 0.15 * BTN_FS : 0), r = c->h / 2;
    if (!down) ui_rrect(c->x, c->y + 0.22 * BTN_FS, c->w, c->h, r, NAVY, NAVY);
    ui_rrect(c->x, y, c->w, c->h, r, sun ? SUN : 0xffffffff, sun ? SUN : 0xffffffff);
    ui_rrect_line(c->x + 1.5, y + 1.5, c->w - 3, c->h - 3, r - 1.5, 3, NAVY);
    font_draw(&g->font_display, ctl_label(g, c->id, buf), (float)(c->x + c->w / 2), (float)(y + c->h / 2 + 1), (float)BTN_FS, CJ_ALIGN_CENTER, NAVY);
    if (focus) ui_rrect_dash(c->x - 7.5, y - 7.5, c->w + 15, c->h + 15, r + 7.5, 3, 6, 4, NAVY);
}

/* lays out the open panel; draws it when draw is set. Returns the number of controls */
static int panel(CjGame *g, Ctl *ctl, int draw) {
    const CjFont *fd = &g->font_display, *ft = &g->font_text;
    const char *lines[16];
    char wrapbuf[512], buf[8];
    double inner = CARD_W_PX - 2 * PAD_X - 2 * 0.19 * EM, h, x0, y0, y, cx = 320;
    int n = 0, i, nl = 0;
    float h2 = (float)(1.8 * EM);
    const char *title = NULL;
    const CjPage *pg = g->overlay == CJ_OV_DIALOG ? &g->pages[g->page] : NULL;
    const char *keys = NULL;

    if (g->overlay == CJ_OV_DIALOG) title = pg->title;
    else if (g->overlay == CJ_OV_PAUSE) title = "Paused";
    else { title = "Settings"; h2 = (float)(1.6 * EM); }

    /* the height first */
    h = 1.05 * EM + 1.15 * EM;
    if (title) h += h2 * 1.05 + 0.25 * EM;
    if (g->overlay == CJ_OV_DIALOG) {
        if (pg->text) {
            const char *paras[4];
            char pbuf[512];
            int np = 0, k;
            /* the help has two paragraphs (two lines of keys) */
            snprintf(pbuf, sizeof pbuf, "%s", pg->text);
            paras[np++] = pbuf;
            for (k = 0; pbuf[k]; k++) if (pbuf[k] == '\n' && np < 4) { pbuf[k] = 0; paras[np++] = pbuf + k + 1; }
            {
                char *w = wrapbuf;
                float fs = pg->title && strcmp(pg->title, "HELP YOURSELF") == 0 ? (float)(0.72 * EM) : (float)EM;
                for (k = 0; k < np; k++) {
                    int got = ui_wrap(ft, paras[k], fs, (float)inner, w, (int)(sizeof wrapbuf - (w - wrapbuf)), lines + nl, 16 - nl);
                    nl += got;
                    w += strlen(paras[k]) + 1;
                }
                h += nl * fs * (fs < EM ? 1.7 : 1.4) + EM;
            }
        }
        h += BTN_H;
    } else if (g->overlay == CJ_OV_PAUSE) {
        h += 6 * BTN_H + 5 * 0.4 * EM + 0.75 * EM + 0.72 * EM * 1.7;
        keys = pad_mode(g) ? "A or B choose · START resume · SELECT levels" : "← → move · Space jump · H levels · R restart";
    } else {
        h += 2 * (0.78 * EM * 1.4 + SEG_H + 2 * 0.35 * EM + 0.5 * EM) + BTN_H;
    }
    x0 = cx - CARD_W_PX / 2;
    y0 = 240 - h / 2 - 0.25 * EM;

    if (draw) { /* .ov dim, then the card with its navy step */
        draw_rect(0, 0, 640, 480, 0x0608187a);
        ui_rrect(x0 + 6, y0 + 1.2 * EM, CARD_W_PX - 12, h, 1.25 * EM, 0x00000030, 0x00000000);
        ui_rrect(x0, y0 + 0.5 * EM, CARD_W_PX, h, 1.25 * EM, NAVY, NAVY);
        ui_rrect(x0, y0, CARD_W_PX, h, 1.25 * EM, 0xfffaf0ff, 0xfffaf0ff);
        ui_rrect_line(x0 + 0.095 * EM, y0 + 0.095 * EM, CARD_W_PX - 0.19 * EM, h - 0.19 * EM, 1.25 * EM, 0.19 * EM, NAVY);
    }
    y = y0 + 1.05 * EM;
    if (title) {
        if (draw) font_draw(fd, title, (float)cx, (float)(y + h2 * 0.55), font_width(fd, title, h2) > inner ? ui_fit(fd, title, h2, (float)inner) : h2, CJ_ALIGN_CENTER, NAVY);
        y += h2 * 1.05 + 0.25 * EM;
    }
    if (g->overlay == CJ_OV_DIALOG) {
        float fs = pg->title && strcmp(pg->title, "HELP YOURSELF") == 0 ? (float)(0.72 * EM) : (float)EM;
        double lh = fs * (fs < EM ? 1.7 : 1.4);
        for (i = 0; i < nl; i++) {
            if (draw) font_draw(ft, lines[i], (float)cx, (float)(y + lh / 2), fs, CJ_ALIGN_CENTER, fs < EM ? 0x6b5a48ff : 0x24180fff);
            y += lh;
        }
        if (nl) y += EM;
        {   /* the row: "1 / 3" and the button */
            const char *lab = ctl_label(g, C_OK, buf);
            double bw = font_width(fd, lab, (float)BTN_FS) + 2 * 1.2 * BTN_FS, cw = bw;
            char cnt[32] = "";
            if (g->npages > 1) {
                snprintf(cnt, sizeof cnt, "%d / %d", g->page + 1, g->npages);
                cw += font_width(ft, cnt, (float)(0.7 * EM)) + 0.8 * EM;
            }
            if (draw && cnt[0]) font_draw(ft, cnt, (float)(cx - cw / 2), (float)(y + BTN_H / 2), (float)(0.7 * EM), CJ_ALIGN_LEFT, 0x7a6650ff);
            ctl[n].x = cx + cw / 2 - bw; ctl[n].y = y; ctl[n].w = bw; ctl[n].h = BTN_H; ctl[n].id = C_OK; n++;
        }
    } else if (g->overlay == CJ_OV_PAUSE) {
        static const int IDS[] = {C_RESUME, C_SELECT, C_HELP, C_OPTS, C_TITLE, C_QUIT};
        y += 0.2 * EM;
        for (i = 0; i < 6; i++) {
            ctl[n].x = cx - inner / 2; ctl[n].y = y; ctl[n].w = inner; ctl[n].h = BTN_H; ctl[n].id = IDS[i]; n++;
            y += BTN_H + 0.4 * EM;
        }
        y += 0.55 * EM - 0.4 * EM;
        if (draw) font_draw(ft, keys, (float)cx, (float)(y + 0.72 * EM * 0.85), (float)(0.72 * EM), CJ_ALIGN_CENTER, 0x6b5a48ff);
    } else {
        /* Display | Vibration, then Sound with the volume, then Back */
        double lab_h = 0.78 * EM * 1.4, segp = 0.35 * EM, colw[2], cx0[2], vy;
        static const char *LAB[] = {"Display", "Vibration"};
        static const int SEGS[2][2] = {{C_WIN, C_FULL}, {C_RUM_ON, C_RUM_OFF}};
        int c, k;
        colw[0] = (inner - 0.6 * EM) * 1.9 / 2.9; colw[1] = inner - 0.6 * EM - colw[0];
        cx0[0] = cx - inner / 2; cx0[1] = cx0[0] + colw[0] + 0.6 * EM;
        for (c = 0; c < 2; c++) {
            double bx = cx0[c] + segp, bw = (colw[c] - 2 * segp - 0.25 * EM) / 2;
            if (draw) {
                font_draw(ft, LAB[c], (float)(cx0[c] + 0.4 * EM), (float)(y + lab_h / 2), (float)(0.78 * EM), CJ_ALIGN_LEFT, 0x6b5a48ff);
                ui_rrect(cx0[c], y + lab_h, colw[c], SEG_H + 2 * segp, 1.2 * EM, 0xefe5d3ff, 0xefe5d3ff);
                ui_rrect_line(cx0[c], y + lab_h, colw[c], SEG_H + 2 * segp, 1.2 * EM, 0.13 * EM, NAVY);
            }
            for (k = 0; k < 2; k++) {
                ctl[n].x = bx + k * (bw + 0.25 * EM); ctl[n].y = y + lab_h + segp; ctl[n].w = bw; ctl[n].h = SEG_H; ctl[n].id = SEGS[c][k]; n++;
            }
        }
        y += lab_h + SEG_H + 2 * segp + 0.5 * EM;
        if (draw) {
            font_draw(ft, "Sound", (float)(cx0[0] + 0.4 * EM), (float)(y + lab_h / 2), (float)(0.78 * EM), CJ_ALIGN_LEFT, 0x6b5a48ff);
            ui_rrect(cx - inner / 2, y + lab_h, inner, SEG_H + 2 * segp, 1.2 * EM, 0xefe5d3ff, 0xefe5d3ff);
            ui_rrect_line(cx - inner / 2, y + lab_h, inner, SEG_H + 2 * segp, 1.2 * EM, 0.13 * EM, NAVY);
        }
        vy = y + lab_h + segp;
        {   /* [On|Off] [−] ===o=== [+] 75% */
            double x = cx - inner / 2 + segp, sw = 52, gap = 0.45 * EM, pw = font_width(ft, "100%", (float)EM) , tx;
            if (draw) ui_rrect(x, vy, 2 * sw + 4, SEG_H, EM, 0xe2d5bdff, 0xe2d5bdff);
            for (k = 0; k < 2; k++) { ctl[n].x = x + 2 + k * sw; ctl[n].y = vy; ctl[n].w = sw; ctl[n].h = SEG_H; ctl[n].id = k ? C_SND_OFF : C_SND_ON; n++; }
            x += 2 * sw + 4 + gap;
            ctl[n].x = x; ctl[n].y = vy; ctl[n].w = SEG_H; ctl[n].h = SEG_H; ctl[n].id = C_VOL_DOWN; n++;
            tx = cx + inner / 2 - segp - pw;
            ctl[n].x = tx - gap - SEG_H; ctl[n].y = vy; ctl[n].w = SEG_H; ctl[n].h = SEG_H; ctl[n].id = C_VOL_UP; n++;
            if (draw) { /* the range: a track and its thumb */
                double t0 = x + SEG_H + gap, t1 = tx - 2 * gap - SEG_H, k2 = g->save.volume / 100.0, ty = vy + SEG_H / 2;
                char pc[16];
                ui_rrect(t0, ty - 3, t1 - t0, 6, 3, 0xc9b99fff, 0xc9b99fff);
                ui_rrect(t0, ty - 3, (t1 - t0) * k2, 6, 3, NAVY, NAVY);
                draw_ellipse(t0 + (t1 - t0) * k2, ty, 8, 8, NAVY, 0);
                draw_ellipse(t0 + (t1 - t0) * k2, ty, 5.5, 5.5, SUN, 0);
                snprintf(pc, sizeof pc, "%d%%", g->save.volume);
                font_draw(fd, pc, (float)(tx + pw / 2), (float)ty, (float)(0.92 * EM), CJ_ALIGN_CENTER, NAVY);
            }
        }
        y += lab_h + SEG_H + 2 * segp + 0.5 * EM;
        {
            double bw = font_width(fd, "Back", (float)BTN_FS) + 2 * 1.2 * BTN_FS;
            ctl[n].x = cx - bw / 2; ctl[n].y = y; ctl[n].w = bw; ctl[n].h = BTN_H; ctl[n].id = C_BACK; n++;
        }
    }
    if (g->ov_focus < 0 || g->ov_focus >= n) { /* the settings open on the first choice that is on */
        g->ov_focus = 0;
        for (i = 0; i < n; i++) if (ctl_checked(g, ctl[i].id)) { g->ov_focus = i; break; }
    }
    if (draw) {
        int show_focus = g->input.device != CJ_DEV_MOUSE;
        for (i = 0; i < n; i++) {
            const Ctl *c = &ctl[i];
            int foc = show_focus && i == g->ov_focus;
            if (c->id >= C_WIN && c->id <= C_SND_OFF) { /* a segment: sun when on */
                if (ctl_checked(g, c->id)) {
                    ui_rrect(c->x, c->y, c->w, c->h, EM, SUN, SUN);
                    ui_rrect_line(c->x + 1.15, c->y + 1.15, c->w - 2.3, c->h - 2.3, EM - 1.15, 0.13 * EM, NAVY);
                }
                font_draw(fd, ctl_label(g, c->id, buf), (float)(c->x + c->w / 2), (float)(c->y + c->h / 2 + 1), (float)(0.92 * EM), CJ_ALIGN_CENTER, NAVY);
                if (foc) ui_rrect_dash(c->x - 5, c->y - 5, c->w + 10, c->h + 10, EM + 5, 3, 6, 4, NAVY);
            } else if (c->id == C_VOL_DOWN || c->id == C_VOL_UP) {
                ui_rrect(c->x, c->y, c->w, c->h, EM, SUN, SUN);
                ui_rrect_line(c->x + 1.15, c->y + 1.15, c->w - 2.3, c->h - 2.3, EM - 1.15, 0.13 * EM, NAVY);
                draw_rect(c->x + c->w / 2 - 5.5, c->y + c->h / 2 - 1.3, 11, 2.6, NAVY); /* − and + */
                if (c->id == C_VOL_UP) draw_rect(c->x + c->w / 2 - 1.3, c->y + c->h / 2 - 5.5, 2.6, 11, NAVY);
                if (foc) ui_rrect_dash(c->x - 5, c->y - 5, c->w + 10, c->h + 10, EM + 5, 3, 6, 4, NAVY);
            } else card_button(g, c, c->id == C_OK || c->id == C_RESUME || c->id == C_BACK, foc);
        }
    }
    return n;
}

static void panel_act(CjGame *g, int id) {
    if (id != C_OK) sfx_play("click"); /* (the message's button clicks in dialog_next) */
    switch (id) {
    case C_OK: dialog_next(g); break;
    case C_RESUME: g->overlay = CJ_OV_NONE; break;
    case C_SELECT: g->overlay = CJ_OV_NONE; go_select(g); break;
    case C_HELP: menu_dialog(g, HELP, 1, "pause"); break;
    case C_OPTS: open_opts(g, 1); break;
    case C_TITLE: g->overlay = CJ_OV_NONE; game_go(g, "title", 0, 0, -1, -1); break;
    case C_QUIT: g->quit = 1; break;
    case C_WIN: case C_FULL:
        plat_set_fullscreen(id == C_FULL);
        g->save.fullscreen = id == C_FULL; game_persist(g); break;
    case C_RUM_ON: case C_RUM_OFF:
        g->save.rumble = id == C_RUM_ON; game_persist(g);
        if (id == C_RUM_ON) plat_rumble(0.4f, 0.6f, 160); /* a taste of it */
        break;
    case C_SND_ON: case C_SND_OFF: g->save.muted = id == C_SND_OFF; apply_sound(g); break;
    case C_VOL_DOWN: case C_VOL_UP: {
        int v = g->save.volume + (id == C_VOL_UP ? 5 : -5);
        g->save.volume = v < 0 ? 0 : v > 100 ? 100 : v;
        apply_sound(g);
        break;
    }
    case C_BACK: close_opts(g); break;
    default: break;
    }
}

/* navOverlay: the nearest control in that direction (0 left, 1 right, 2 up, 3 down) */
static void panel_nav(CjGame *g, const Ctl *ctl, int n, int dir) {
    const Ctl *cur;
    double cx, cy, best = 1e9;
    int i, pick = -1;
    if (g->ov_focus < 0 || g->ov_focus >= n) { g->ov_focus = 0; return; }
    cur = &ctl[g->ov_focus];
    cx = cur->x + cur->w / 2; cy = cur->y + cur->h / 2;
    for (i = 0; i < n; i++) {
        double dx, dy, d;
        int ok;
        if (i == g->ov_focus) continue;
        dx = ctl[i].x + ctl[i].w / 2 - cx; dy = ctl[i].y + ctl[i].h / 2 - cy;
        ok = dir == 0 ? dx < -2 && fabs(dy) < cur->h * 0.6 : dir == 1 ? dx > 2 && fabs(dy) < cur->h * 0.6 : dir == 2 ? dy < -4 : dy > 4;
        if (!ok) continue;
        d = dir < 2 ? fabs(dx) + fabs(dy) * 2 : fabs(dy) + fabs(dx) * 0.6;
        if (d < best) { best = d; pick = i; }
    }
    if (pick >= 0) { g->ov_focus = pick; sfx_play("click"); }
}

/* ---------- input ---------- */

/* one step per press, then auto-repeat while held (navTick): -1 none, else 0 left, 1 right, 2 up, 3 down */
static int pad_nav(CjGame *g, double dt) {
    uint32_t d = g->input.pad_dirs;
    int dir = d & CJ_P_DUP ? 2 : d & CJ_P_DDOWN ? 3 : d & CJ_P_DLEFT ? 0 : d & CJ_P_DRIGHT ? 1 : -1;
    if (dir < 0) { g->nav_dir = -1; return -1; }
    if (dir != g->nav_dir) { g->nav_dir = dir; g->nav_t = 0.4; return dir; }
    g->nav_t -= dt;
    if (g->nav_t <= 0) { g->nav_t = 0.12; return dir; }
    return -1;
}

static int key_dir(uint32_t k) {
    return k & CJ_K_LEFT ? 0 : k & CJ_K_RIGHT ? 1 : k & CJ_K_UP ? 2 : k & CJ_K_DOWN ? 3 : -1;
}

static void hud_rects(const CjGame *g, double r[2][4], int *ids) {
    int lvl = g->screen == CJ_SC_LEVEL;
    r[0][0] = 576; r[1][0] = 606;
    r[0][1] = r[1][1] = 8; r[0][2] = r[0][3] = r[1][2] = r[1][3] = 26;
    ids[0] = lvl ? 1 : 0; /* 0 the gear, 1 the sound, 2 pause */
    ids[1] = lvl ? 2 : 1;
}

static int iris_update(CjGame *g, double dt) {
    CjIris *ir = &g->iris;
    if (!ir->phase) return 0;
    ir->t += dt;
    if (ir->t < ir->dur) return ir->phase == 1;
    if (ir->phase == 1) {
        char next[16];
        const CjPage *pages = ir->pages;
        int np = ir->npages, restart = ir->restart;
        snprintf(next, sizeof next, "%s", ir->next);
        game_goto(g, next);
        if (!restart && g->screen == CJ_SC_LEVEL) { g->card_t = 0; g->state = CJ_GS_INTRO; }
        ir->phase = 2; ir->t = 0;
        if (g->loaded && g->world.has_player) {
            ir->x = g->world.player.x + g->world.player.w / 2;
            ir->y = g->world.player.y + g->world.player.h / 2;
        } else { ir->x = 320; ir->y = 240; }
        if (pages) menu_dialog(g, pages, np, NULL);
        ir->pages = NULL;
        return 1;
    }
    ir->phase = 0;
    return 0;
}

int menu_frame(CjGame *g, double dt) {
    CjInput *in = &g->input;
    uint32_t K = in->key_hit, P = in->pad_hit;
    int nd = pad_nav(g, dt), kd = key_dir(K);
    int click = in->click;

    iris_update(g, dt);

    if (g->overlay != CJ_OV_NONE) {
        Ctl ctl[MAX_CTL];
        int n = panel(g, ctl, 0), i;
        input_take(in);
        if (g->overlay == CJ_OV_DIALOG) {
            if ((K & (CJ_K_ENTER | CJ_K_SPACE | CJ_K_ESC)) || (P & (CJ_P_SOUTH | CJ_P_EAST | CJ_P_START | CJ_P_WEST)) || click)
                dialog_next(g);
            return 0;
        }
        if ((P & CJ_P_BACK)) { g->overlay = CJ_OV_NONE; g->opts_from_pause = 0; go_select(g); return 0; }
        if (g->overlay == CJ_OV_OPTS && ((K & (CJ_K_ESC | CJ_K_O)) || (P & (CJ_P_START | CJ_P_WEST)))) { close_opts(g); return 0; }
        if (g->overlay == CJ_OV_PAUSE && ((K & (CJ_K_ESC | CJ_K_P)) || (P & (CJ_P_START | CJ_P_WEST)))) { g->overlay = CJ_OV_NONE; return 0; }
        if (kd >= 0) panel_nav(g, ctl, n, kd);
        if (nd >= 0) panel_nav(g, ctl, n, nd);
        if ((K & (CJ_K_ENTER | CJ_K_SPACE)) || (P & (CJ_P_SOUTH | CJ_P_EAST))) { if (g->ov_focus >= 0 && g->ov_focus < n) panel_act(g, ctl[g->ov_focus].id); }
        else if (click)
            for (i = 0; i < n; i++)
                if (in->mx >= ctl[i].x && in->mx <= ctl[i].x + ctl[i].w && in->my >= ctl[i].y && in->my <= ctl[i].y + ctl[i].h) {
                    g->ov_focus = i; panel_act(g, ctl[i].id); break;
                }
        return 0;
    }

    if (g->state == CJ_GS_INTRO && (K || P || click)) g->skip = 1;
    if (g->iris.phase == 1) return 1;

    if (click) { /* the HUD's round buttons */
        double r[2][4];
        int ids[2], i;
        hud_rects(g, r, ids);
        for (i = 0; i < 2; i++)
            if (in->mx >= r[i][0] && in->mx <= r[i][0] + r[i][2] && in->my >= r[i][1] && in->my <= r[i][1] + r[i][3]) {
                if (ids[i] == 0) open_opts(g, 0);
                else if (ids[i] == 1) toggle_mute(g);
                else open_pause(g);
                return 1;
            }
    }

    if (K & CJ_K_M) toggle_mute(g);
    if (K & CJ_K_O) { open_opts(g, 0); return 0; }
    if (((K & CJ_K_H) || (P & CJ_P_BACK)) && g->screen != CJ_SC_SELECT) { go_select(g); return 1; }

    if (g->screen == CJ_SC_LEVEL) {
        if ((K & (CJ_K_P | CJ_K_ESC)) || ((P & CJ_P_START) && g->state != CJ_GS_INTRO)) { open_pause(g); return g->overlay == CJ_OV_NONE; }
        if ((K & CJ_K_R) && g->state == CJ_GS_PLAY) { game_go(g, g->level_id, 1, 1, -1, -1); return 1; }
        return 1;
    }

    if (g->screen == CJ_SC_SELECT) {
        int f = g->focus;
        if (kd >= 0) select_nav(g, kd);
        if (nd >= 0) select_nav(g, nd);
        if ((K & (CJ_K_ESC | CJ_K_P)) || (P & CJ_P_WEST)) { act(g, "title"); return 1; }
        if ((K & CJ_K_ENTER) || (P & (CJ_P_SOUTH | CJ_P_EAST | CJ_P_START))) { sel_pick(g, g->focus); return 1; }
        if (click) {
            int i;
            for (i = 0; i < 10; i++) {
                double x, y;
                card_pos(i, &x, &y);
                if (mouse_over(g, x, y, CARD_W, CARD_H)) { g->focus = i; sel_pick(g, i); return 1; }
            }
            if (mouse_over(g, BACK[0], BACK[1], BACK[2], BACK[3])) act(g, "title");
        }
        (void)f;
        return 1;
    }

    {   /* the title and end screens: he runs about; the buttons by mouse, controller or Enter */
        Btn b[8];
        int n = screen_buttons(g, b, 8), i;
        if ((nd == 2 || nd == 3) && n) { g->focus = (g->focus + (nd == 3 ? 1 : n - 1)) % n; sfx_play("click"); }
        if (K & CJ_K_ENTER) act(g, g->screen == CJ_SC_TITLE ? "play" : "select");
        else if ((P & (CJ_P_START | CJ_P_EAST)) && n) act(g, b[g->focus % n].action);
        else if ((K & (CJ_K_ESC | CJ_K_P)) && g->screen == CJ_SC_END) act(g, "title");
        else if ((P & CJ_P_WEST) && g->screen == CJ_SC_END) act(g, "title");
        else if (click)
            for (i = 0; i < n; i++)
                if (mouse_over(g, b[i].x, b[i].y, b[i].w, b[i].h)) { act(g, b[i].action); break; }
    }
    return g->overlay == CJ_OV_NONE;
}

/* ---------- drawing ---------- */

static void draw_title_word(const CjGame *g, double t, double cx, double cy) {
    static const char *WORD = "CRAZY JUMPER !";
    const CjFont *fd = &g->font_display;
    double widths[16], total = 0, x;
    float fs;
    int i, n = (int)strlen(WORD);
    for (fs = 56; fs > 20; fs -= 2) {
        char ch[2] = {0, 0};
        total = 0;
        for (i = 0; i < n; i++) { ch[0] = WORD[i]; widths[i] = WORD[i] == ' ' ? fs * 0.32 : font_width(fd, ch, fs) + 1; total += widths[i]; }
        if (total <= 560) break;
    }
    x = cx - total / 2;
    for (i = 0; i < n; i++) {
        if (WORD[i] != ' ') {
            char name[16];
            double y = cy + sin(t * 3 + i * 0.55) * 4, rot = sin(t * 2 + i) * 0.05;
            snprintf(name, sizeof name, "title_%d", WORD[i]);
            spr_draw_ex(spr("ui", name), x + widths[i] / 2, y, rot, 1, 1, 0xffffffff, 0);
        }
        x += widths[i];
    }
}

static void draw_icon(const char *name, double x, double y, int hover) {
    spr_draw(spr("ui", name), x, y, 0xffffffff);
    if (hover) draw_ellipse(x + 13, y + 13, 13, 13, 0xffffff2e, 0);
}

static void draw_hud(CjGame *g) {
    double r[2][4];
    int ids[2], i;
    hud_rects(g, r, ids);
    for (i = 0; i < 2; i++) {
        int hv = g->overlay == CJ_OV_NONE && mouse_over(g, r[i][0], r[i][1], r[i][2], r[i][3]);
        draw_icon(ids[i] == 0 ? "icon_gear" : ids[i] == 1 ? (g->save.muted ? "icon_muted" : "icon_sound") : "icon_pause", r[i][0], r[i][1], hv);
    }
    if (g->screen == CJ_SC_LEVEL) {
        const CjFont *fd = &g->font_display;
        char d[16];
        float tw = font_width(fd, g->def.name, 16), dw;
        double x;
        ui_pill(8, 8, tw + 24, 26);
        font_draw(fd, g->def.name, 20, 22, 16, CJ_ALIGN_LEFT, 0xffffffff);
        snprintf(d, sizeof d, "%d", g->save.deaths);
        dw = font_width(fd, d, 15);
        x = 568 - dw - 34;
        ui_pill(x, 8, dw + 34, 26);
        spr_draw(spr("ui", "skull"), x + 14, 21, 0xffffffff);
        font_draw(fd, d, (float)(x + 25), 22, 15, CJ_ALIGN_LEFT, 0xffffffff);
    }
}

/* the level's name dropping in from the top (drawCard) */
static void draw_card(CjGame *g) {
    double t = g->card_t, tin, tout, y, k;
    CjColor a, b;
    char up[48];
    int i;
    if (t < 0 || g->screen != CJ_SC_LEVEL) return;
    tin = fmin(1, t / 0.38);
    tout = t > 1.25 ? fmin(1, (t - 1.25) / 0.4) : 0;
    k = tin - 1;
    y = -70 + (1 + 2.6 * k * k * k + 1.6 * k * k) * 250 - tout * tout * 330;
    page_colors(g->def.theme, &a, &b);
    ui_rrect(320 - 150, y - 30, 300, 72, 22, 0x0a0a1e59, 0x0a0a1e59);
    /* the gradient runs from -36 to 36 over a box from -38 to 34 */
    ui_rrect(320 - 150, y - 38, 300, 72, 22, a, col_mix(a, b, 70.0 / 72));
    ui_rrect_line(320 - 150, y - 38, 300, 72, 22, 4, 0xffffffff);
    for (i = 0; g->def.name[i] && i < (int)sizeof up - 1; i++) up[i] = (char)(g->def.name[i] >= 'a' && g->def.name[i] <= 'z' ? g->def.name[i] - 32 : g->def.name[i]);
    up[i] = 0;
    ui_outlined(&g->font_display, up, 320, y - 2, 40, 0xffffffff, NAVY, 8, CJ_ALIGN_CENTER, 268);
}

static void draw_title_screen(CjGame *g) {
    const CjFont *ft = &g->font_text, *fd = &g->font_display;
    Btn b[8];
    int n = screen_buttons(g, b, 8), i, pf = pad_mode(g) && g->overlay == CJ_OV_NONE ? g->focus % (n ? n : 1) : -1;
    const char *hint = pad_mode(g) ? "← →  move    A  jump    ↑ ↓  choose    B  confirm    SELECT  levels"
                                   : "← →  move    Space  jump    H  levels    P  pause    O  settings    M  sound";
    float fs;
    if (g->screen == CJ_SC_TITLE) {
        draw_title_word(g, g->scene_t, 320, 52);
        ui_rrect(268, 86, 104, 20, 10, NAVY, NAVY);
        font_draw(fd, "Remastered", 320, 96.5f, 13, CJ_ALIGN_CENTER, SUN);
        for (fs = 11.5f; fs > 7; fs -= 0.5f) if (font_width(ft, hint, fs) < 600) break;
        font_draw(ft, hint, 320, 471, fs, CJ_ALIGN_CENTER, 0xfff5e1f2);
    } else {
        ui_outlined(fd, "You saved the princess!", 420, 36, 30, 0xffe45aff, 0x3b0d12ff, 7, CJ_ALIGN_CENTER, 380);
    }
    for (i = 0; i < n; i++) {
        int hv = g->overlay == CJ_OV_NONE && mouse_over(g, b[i].x, b[i].y, b[i].w, b[i].h);
        ui_button(fd, b[i].label, b[i].x, b[i].y, b[i].w, b[i].h, hv, hv && g->input.mouse_down, i == pf);
        if (g->screen == CJ_SC_TITLE && (strcmp(b[i].action, "speedrun") == 0 || strcmp(b[i].action, "wardrobe") == 0))
            spr_draw(spr("ui", i == pf ? "locked_focus" : "locked"), b[i].x, b[i].y, 0xffffffff); /* until the game is finished */
    }
    if (pf >= 0 && n) { /* the controller's START tag by the focused button */
        double bx = b[pf].x + b[pf].w + 10, by = b[pf].y + b[pf].h / 2;
        ui_rrect(bx, by - 10, 50, 20, 10, NAVY, NAVY);
        ui_rrect_line(bx, by - 10, 50, 20, 10, 1.5, SUN);
        font_draw(fd, "START", (float)(bx + 25), (float)(by + 1), ui_fit(fd, "START", 11, 40), CJ_ALIGN_CENTER, 0xffffffff);
    }
}

static void draw_select_screen(CjGame *g) {
    const CjFont *fd = &g->font_display, *ft = &g->font_text;
    char txt[48];
    float w;
    int i, done = 0;
    ui_outlined(fd, "Select a level", 320, 50, 38, 0xffffffff, NAVY, 8, CJ_ALIGN_CENTER, 520);
    w = font_width(ft, "World 1", 14);
    ui_rrect(320 - w / 2 - 14, 76, w + 28, 22, 11, 0x1a2b52d1, 0x1a2b52d1);
    font_draw(ft, "World 1", 320, 87.5f, 14, CJ_ALIGN_CENTER, 0xffffffff);
    for (i = 0; i < 10; i++) {
        double x, y;
        char name[24];
        int hv;
        card_pos(i, &x, &y);
        hv = g->overlay == CJ_OV_NONE && mouse_over(g, x, y, CARD_W, CARD_H);
        snprintf(name, sizeof name, g->focus == i ? "card_%s_focus" : "card_%s", LEVELS[i]);
        if (hv) y -= 3;
        spr_draw(spr("ui", name), x, y, 0xffffffff);
        if (save_done(&g->save, LEVELS[i])) { spr_draw(spr("ui", "card_done"), x, y, 0xffffffff); done++; }
    }
    {
        int hv = g->overlay == CJ_OV_NONE && mouse_over(g, BACK[0], BACK[1], BACK[2], BACK[3]);
        ui_button(fd, "Back", BACK[0], BACK[1], BACK[2], BACK[3], hv, hv && g->input.mouse_down, g->focus == 11);
    }
    snprintf(txt, sizeof txt, "%d / 10 levels cleared", done);
    w = font_width(ft, txt, 13);
    ui_rrect(616 - w - 24, 426, w + 24, 28, 14, 0x1a2b52d1, 0x1a2b52d1);
    font_draw(ft, txt, 604, 440.5f, 13, CJ_ALIGN_RIGHT, 0xffffffff);
}

void menu_draw(CjGame *g) {
    if (g->screen == CJ_SC_TITLE || g->screen == CJ_SC_END) draw_title_screen(g);
    else if (g->screen == CJ_SC_SELECT) draw_select_screen(g);
    draw_hud(g);
    draw_card(g);
    if (g->iris.phase) {
        double k = fmin(1, g->iris.t / g->iris.dur), e = g->iris.phase == 1 ? 1 - ease(k) : ease(k);
        ui_iris(g->iris.x, g->iris.y, fmax(0.01, e * 820));
    }
    if (g->overlay != CJ_OV_NONE) { /* the HTML panels sit above the canvas */
        Ctl ctl[MAX_CTL];
        panel(g, ctl, 1);
    }
}
