/* bottom.c: the bottom screen.
 *
 *   menus     the stage, scaled to the screen: touch it to use the menus
 *   in a level the game's status: the level, lives, coins, star coins, the
 *             item box, Koopalings rescued, medals; a dialog up in a level
 *             goes back to the touch copy
 *   paused    (START) resume, save / load state, level select, medals,
 *             music, exit
 *
 * Save / load state is the port's suspend: one slot, anywhere in the game
 * (state.c). It leaves the game's own three save files alone. The level list
 * jumps to the levels already beaten, as the hubs' doors would.
 */
#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "bottom.h"
#include "gpu.h"
#include "../runtime/flash.h"
#include "../runtime/render.h"

#define BW 320
#define BH 240

#define C_BG 0x1d2a44ffu
#define C_PANEL 0x2c3f66ffu
#define C_PANEL_HI 0x4a66a3ffu
#define C_TEXT 0xf4f1dcffu
#define C_DIM 0xa6b0c8ffu
#define C_LOCK 0x7b8296ffu
#define C_LOCKED_PANEL 0x222c40ffu
#define C_ACCENT 0xf7c531ffu
#define C_GREEN 0x58c15affu
#define C_RED 0xd9453affu
#define C_HEAD 0x111a2effu

enum { PAGE_NONE, PAGE_PAUSE, PAGE_LEVELS, PAGE_MEDALS };
static int page;
static int pause_sel;
static int level_sel, level_scroll;
static int medal_scroll;
static uint32_t pending_down;
static bool touch_down_prev;

bool bottom_take_esc(void) { return false; }

typedef struct { float x0, y0, x1, y1; } Rect;

static bool in_rect(const Rect *r, int x, int y)
{
    return x >= r->x0 && x < r->x1 && y >= r->y0 && y < r->y1;
}

/* the suspend slot: what it holds, and a message on the top screen */
#define STATE_FILE "suspend.state"
#define STATE_INFO "suspend.txt"
static char state_info[64];     /* "" when there is no state */
static char toast[80];
static int toast_left;          /* top-screen frames left to show it */

static void show_toast(const char *msg)
{
    snprintf(toast, sizeof toast, "%s", msg);
    toast_left = 60;    /* about two seconds */
}

void bottom_init(void)
{
    size_t len = 0;
    if (plat_save_read(STATE_INFO, state_info, sizeof state_info - 1, &len))
        state_info[len] = 0;
    else
        state_info[0] = 0;
}

bool bottom_paused(void) { return page != PAGE_NONE; }

void bottom_input_only(uint32_t down, uint32_t held)
{
    (void)held;
    pending_down |= down;
}

/* ------------------------------------------------------------------ helpers */

static const FlMatrix ID = {1, 0, 0, 1, 0, 0};

static float text(float x, float y, float px, uint32_t col, const char *s)
{
    return text_line(FONT_SANS, false, px, x, y, col, s, &ID);
}

static float textb(float x, float y, float px, uint32_t col, const char *s)
{
    return text_line(FONT_SANS, true, px, x, y, col, s, &ID);
}

static void text_center(float cx, float y, float px, uint32_t col, const char *s, bool bold)
{
    float w = text_width(FONT_SANS, bold, px, s);
    text_line(FONT_SANS, bold, px, cx - w / 2, y, col, s, &ID);
}

static void panel(const Rect *r, uint32_t col)
{
    gpu_rect(r->x0, r->y0, r->x1, r->y1, col);
}

static void header(const char *title)
{
    gpu_rect(0, 0, BW, 24, C_HEAD);
    textb(8, 5, 13, C_ACCENT, title);
}

/* ------------------------------------------------------------------ touch */

static float mirror_s, mirror_ox, mirror_oy;
#define MIRROR_TOP 22

/* the menus' copy: under a header, as large as fits, centred */
static void mirror_layout(void)
{
    float sx = BW / g_stage_w, sy = (BH - MIRROR_TOP) / g_stage_h;
    mirror_s = sx < sy ? sx : sy;
    mirror_ox = (BW - g_stage_w * mirror_s) / 2;
    mirror_oy = MIRROR_TOP + (BH - MIRROR_TOP - g_stage_h * mirror_s) / 2;
}

static bool mirror_scene(const GameState *gs)
{
    if (gs->scene == SCENE_LEVEL)
        return gs->nbuttons > 0 || gs->paused;   /* a dialog or the game's pause menu */
    return true;
}

bool bottom_touch_stage(const GameState *gs, float *x, float *y)
{
    if (page != PAGE_NONE || !mirror_scene(gs) || !(hidKeysHeld() & KEY_TOUCH))
        return false;
    touchPosition t;
    hidTouchRead(&t);
    if (t.py < MIRROR_TOP)
        return false;
    mirror_layout();
    *x = (t.px - mirror_ox) / mirror_s;
    *y = (t.py - mirror_oy) / mirror_s;
    return true;
}

/* ------------------------------------------------------------------ pages */

enum { PM_RESUME, PM_SAVESTATE, PM_LOADSTATE, PM_LEVELS, PM_MEDALS, PM_MUSIC, PM_EXIT, PM_COUNT };

static Rect pause_item(int i)
{
    float y = 28 + i * 29;
    return (Rect){40, y, 280, y + 26};
}

#define LEVEL_ROWS 7
static Rect level_row(int k)
{
    float y = 28 + k * 26;
    return (Rect){8, y, 302, y + 23};
}

/* a list's scroll bar, right of its rows: the track, and a thumb as long as
 * the share of the list in view, where the view is */
static void scroll_bar(int first, int total)
{
    if (total <= LEVEL_ROWS)
        return;
    const float x0 = 306, x1 = 312, y0 = level_row(0).y0, y1 = level_row(LEVEL_ROWS - 1).y1;
    gpu_rect(x0, y0, x1, y1, C_LOCKED_PANEL);
    float h = (y1 - y0) * LEVEL_ROWS / total, t = y0 + (y1 - y0) * first / total;
    gpu_rect(x0, t, x1, t + h, C_DIM);
}

static const Rect BACK_BTN = {8, 212, 100, 236};
static const Rect UP_BTN = {214, 212, 260, 236};
static const Rect DOWN_BTN = {266, 212, 312, 236};

static void do_save_state(const GameState *gs)
{
    int loops, si = audio_music(&loops);
    if (state_save(STATE_FILE, si, loops)) {
        const char *where = gs->level_name[0] ? gs->level_name : gs->scene == SCENE_LEVEL ? "a level" : "the menus";
        snprintf(state_info, sizeof state_info, "%s, %d lives", where, gs->lives);
        plat_save_write(STATE_INFO, state_info, strlen(state_info));
        show_toast("State saved");
    } else {
        show_toast("Could not save the state");
    }
}

static void do_load_state(void)
{
    int32_t si, loops;
    if (!state_info[0])
        show_toast("No saved state yet");
    else if (state_load(STATE_FILE, &si, &loops)) {
        audio_music_restart(si, loops);
        show_toast("State loaded");
    } else {
        show_toast(g_state_error);
    }
}

static void clamp_level_scroll(void)
{
    if (level_sel < 0)
        level_sel = 0;
    if (level_sel >= port_nlevels)
        level_sel = port_nlevels - 1;
    if (level_sel < level_scroll)
        level_scroll = level_sel;
    if (level_sel >= level_scroll + LEVEL_ROWS)
        level_scroll = level_sel - LEVEL_ROWS + 1;
}

static bool go_level(int i, const GameState *gs)
{
    if (gs->scene != SCENE_LEVEL) {
        show_toast("Load a save file first");
        return false;
    }
    if (!port_level_open(i)) {
        show_toast("Beat this level first");
        return false;
    }
    if (!port_goto_label(port_levels[i].label)) {
        show_toast("You're already here");
        return false;
    }
    page = PAGE_NONE;
    return true;
}

BottomAction bottom_update(uint32_t down, uint32_t held, const GameState *gs)
{
    down |= pending_down;
    pending_down = 0;
    bool touch = (held & KEY_TOUCH) != 0;
    touchPosition t = {0, 0};
    if (touch)
        hidTouchRead(&t);
    bool tap = touch && !touch_down_prev;
    touch_down_prev = touch;

    if (down & KEY_START) {
        page = page == PAGE_NONE ? PAGE_PAUSE : PAGE_NONE;
        pause_sel = 0;
        return BA_NONE;
    }
    if (page == PAGE_NONE)
        return BA_NONE;

    if (page == PAGE_LEVELS || page == PAGE_MEDALS) {
        bool back = (down & KEY_B) || (tap && in_rect(&BACK_BTN, t.px, t.py));
        int dy = 0;
        if (down & KEY_DUP) dy = -1;
        if (down & KEY_DDOWN) dy = 1;
        if (down & KEY_DLEFT) dy = -LEVEL_ROWS;
        if (down & KEY_DRIGHT) dy = LEVEL_ROWS;
        if (tap && in_rect(&UP_BTN, t.px, t.py)) dy = -LEVEL_ROWS;
        if (tap && in_rect(&DOWN_BTN, t.px, t.py)) dy = LEVEL_ROWS;
        if (back) {
            page = PAGE_PAUSE;
            return BA_NONE;
        }
        if (page == PAGE_MEDALS) {
            medal_scroll += dy;
            if (medal_scroll > PORT_NMEDALS - LEVEL_ROWS)
                medal_scroll = PORT_NMEDALS - LEVEL_ROWS;
            if (medal_scroll < 0)
                medal_scroll = 0;
            return BA_NONE;
        }
        level_sel += dy;
        clamp_level_scroll();
        if (down & KEY_A)
            go_level(level_sel, gs);
        else if (tap)
            for (int k = 0; k < LEVEL_ROWS; k++) {
                Rect r = level_row(k);
                int i = level_scroll + k;
                if (i < port_nlevels && in_rect(&r, t.px, t.py)) {
                    level_sel = i;
                    go_level(i, gs);
                }
            }
        return BA_NONE;
    }

    /* the pause menu */
    if (down & KEY_DUP)
        pause_sel = (pause_sel + PM_COUNT - 1) % PM_COUNT;
    if (down & KEY_DDOWN)
        pause_sel = (pause_sel + 1) % PM_COUNT;
    int choose = -1;
    if (down & KEY_A)
        choose = pause_sel;
    if (down & KEY_B)
        choose = PM_RESUME;
    if (tap)
        for (int i = 0; i < PM_COUNT; i++) {
            Rect r = pause_item(i);
            if (in_rect(&r, t.px, t.py))
                choose = i;
        }
    switch (choose) {
    case PM_RESUME:
        page = PAGE_NONE;
        break;
    case PM_SAVESTATE:
        do_save_state(gs);
        page = PAGE_NONE;
        break;
    case PM_LOADSTATE:
        do_load_state();
        page = PAGE_NONE;
        break;
    case PM_LEVELS:
        page = PAGE_LEVELS;
        for (int i = 0; i < port_nlevels; i++)
            if (!strcmp(gs->label, port_levels[i].label))
                level_sel = i;
        clamp_level_scroll();
        break;
    case PM_MEDALS:
        page = PAGE_MEDALS;
        break;
    case PM_MUSIC: {
        Value *mv = props_get(&P.root->vars, str_c("musicon"));
        bool on = !(mv && to_bool(*mv));
        props_set(&P.root->vars, str_c("musicon"), v_bool(on));
        audio_set_music(on);
        break;
    }
    case PM_EXIT:
        return BA_QUIT;
    default:
        break;
    }
    return BA_NONE;
}

/* ------------------------------------------------------------------ drawing */

static float cur_fps;

/* the frame rate, always in the top right corner (the movie's own rate is 30) */
static void fps_badge(void)
{
    char v[24];
    snprintf(v, sizeof v, "%.0f fps", cur_fps);
    float w = text_width(FONT_SANS, true, 10, v);
    gpu_rect(BW - w - 12, 4, BW - 4, 20, 0x000000a0u);
    textb(BW - w - 8, 6, 10, cur_fps >= 29.0f || cur_fps == 0 ? C_DIM : C_RED, v);
}

static void stat_card(float x, float y, uint32_t dot, const char *label, int value)
{
    Rect r = {x, y, x + 96, y + 54};
    panel(&r, C_PANEL);
    gpu_rect(x + 8, y + 10, x + 14, y + 44, dot);
    char num[16];
    snprintf(num, sizeof num, "%d", value);
    textb(x + 22, y + 8, 22, C_TEXT, num);
    text(x + 22, y + 36, 10, C_DIM, label);
}

/* one of the game's own HUD clips (the item box), drawn larger */
static void draw_root_clip(const char *name, float x, float y, float scale)
{
    Clip *c = clip_child_by_name(P.root, str_c(name));
    if (!c || !c->visible)
        return;
    float x0, y0, x1, y1;
    if (!clip_bounds(c, &c->m, &x0, &y0, &x1, &y1))
        return;
    FlMatrix v = {scale, 0, 0, scale, x - x0 * scale, y - y0 * scale};
    render_clip(c, &v);
}

static void draw_level(const GameState *gs)
{
    header(gs->level_name[0] ? gs->level_name : "In the game");
    if (gs->world[0]) {
        float w = text_width(FONT_SANS, false, 10, gs->world);
        text(BW - w - 70, 8, 10, C_DIM, gs->world);
    }
    stat_card(8, 30, C_GREEN, "LIVES", gs->lives);
    stat_card(112, 30, C_ACCENT, "COINS", gs->coins);
    stat_card(216, 30, 0xf08a2affu, "STAR COINS", gs->starcoins);

    Rect ib = {8, 90, 100, 172};
    panel(&ib, C_PANEL);
    text(16, 94, 10, C_DIM, "ITEM BOX");
    draw_root_clip("sparebox", 32, 110, 1.0f);

    Rect kp = {108, 90, 312, 128};
    panel(&kp, C_PANEL);
    char line[64];
    snprintf(line, sizeof line, "Koopalings rescued: %d / 7", gs->koopalings);
    textb(118, 100, 12, C_TEXT, line);
    Rect md = {108, 134, 312, 172};
    panel(&md, C_PANEL);
    snprintf(line, sizeof line, "Medals: %d / %d", port_medal_count(), PORT_NMEDALS);
    textb(118, 144, 12, C_TEXT, line);

    text(8, 180, 10, C_DIM, "A/B  jump      X/Y  attack (hold to dash)");
    text(8, 196, 10, C_DIM, "L/R  item box      SELECT  game menu");
    text(8, 212, 10, C_DIM, "START  pause, savestates, levels, medals");
}

/* the game's control setup (the main menu's, or the pause box's): its key
 * schemes are for a keyboard. On the 3DS every scheme plays the same */
static bool controls_screen(void)
{
    for (int i = 0; i < P.root->nkids; i++) {
        Clip *k = P.root->kids[i];
        if ((k->ch == 6258 && k->frame == 5) || (k->ch == 7543 && k->frame == 111))
            return k->visible;
    }
    return false;
}

static void draw_mirror(const GameState *gs)
{
    mirror_layout();
    FlMatrix v = {mirror_s, 0, 0, mirror_s, mirror_ox, mirror_oy};
    gpu_set_view(&v);
    gpu_rect(0, 0, g_stage_w, g_stage_h, g_bgcolor);
    /* only the stage shows here: skip what is off it (a level's other rooms,
     * a menu's pages waiting off stage), or it would all be uploaded */
    render_set_cull(true, -8, -8, g_stage_w + 8, g_stage_h + 8);
    render_clip(P.root, &M_IDENT);
    render_set_cull(false, 0, 0, 0, 0);
    gpu_set_view(&ID);
    /* cover what the movie drew outside the stage */
    gpu_rect(0, MIRROR_TOP, mirror_ox, BH, C_BG);
    gpu_rect(BW - mirror_ox, MIRROR_TOP, BW, BH, C_BG);
    gpu_rect(0, 0, BW, MIRROR_TOP, C_HEAD);
    if (controls_screen()) {
        /* the scheme only moves keyboard keys: the buttons stay put */
        textb(8, 5, 11, C_ACCENT, "Any scheme:");
        text(76, 6, 10, C_TEXT, "A/B jump, X/Y attack, L/R item box");
    } else if (gs->label && !strcmp(gs->label, "mapscreen")) {
        /* the game's own hints name keyboard keys ("press P to save") */
        textb(8, 5, 11, C_ACCENT, "Map:");
        text(40, 6, 10, C_TEXT, "A enter   SELECT = P (save)   START pause");
    } else if (gs->scene == SCENE_LEVEL && gs->paused) {
        textb(8, 5, 11, C_ACCENT, "Game menu:");
        text(74, 6, 10, C_TEXT, "D-Pad + A choose   SELECT = P");
    } else {
        textb(8, 5, 11, C_ACCENT, "Touch screen");
        text(84, 6, 10, C_DIM, "tap here, or D-Pad and A on top");
    }
}

static void draw_pause(void)
{
    gpu_rect(0, 0, BW, BH, 0x000000c0u);
    header("Paused");
    Value *mv = props_get(&P.root->vars, str_c("musicon"));
    bool music = mv && to_bool(*mv);
    char load_label[96], medals[32];
    snprintf(load_label, sizeof load_label, state_info[0] ? "Load state: %s" : "Load state (none)", state_info);
    snprintf(medals, sizeof medals, "Medals (%d / %d)", port_medal_count(), PORT_NMEDALS);
    const char *labels[PM_COUNT] = {"Resume", "Save state", load_label, "Level select", medals,
                                    music ? "Music: On" : "Music: Off", "Exit to HOME Menu"};
    for (int i = 0; i < PM_COUNT; i++) {
        Rect r = pause_item(i);
        panel(&r, i == pause_sel ? C_PANEL_HI : C_PANEL);
        text_center((r.x0 + r.x1) / 2, r.y0 + 7, 12, i == PM_LOADSTATE && !state_info[0] ? C_DIM : C_TEXT,
                    labels[i], true);
    }
    text_center(BW / 2, 228, 10, C_DIM, "A choose   B resume   Y screenshot", false);
}

static void nav_buttons(void)
{
    panel(&BACK_BTN, C_PANEL_HI);
    text_center((BACK_BTN.x0 + BACK_BTN.x1) / 2, BACK_BTN.y0 + 6, 11, C_TEXT, "B  Back", true);
    panel(&UP_BTN, C_PANEL);
    text_center((UP_BTN.x0 + UP_BTN.x1) / 2, UP_BTN.y0 + 6, 11, C_TEXT, "Up", true);
    panel(&DOWN_BTN, C_PANEL);
    text_center((DOWN_BTN.x0 + DOWN_BTN.x1) / 2, DOWN_BTN.y0 + 6, 11, C_TEXT, "Down", true);
}

static void draw_levels(const GameState *gs)
{
    gpu_rect(0, 0, BW, BH, C_BG);
    header("Level select");
    for (int k = 0; k < LEVEL_ROWS; k++) {
        int i = level_scroll + k;
        if (i >= port_nlevels)
            break;
        Rect r = level_row(k);
        bool open = port_level_open(i);
        panel(&r, i == level_sel ? C_PANEL_HI : open ? C_PANEL : C_LOCKED_PANEL);
        if (!strcmp(gs->label, port_levels[i].label))
            gpu_rect(r.x0, r.y0, r.x0 + 3, r.y1, C_ACCENT);
        text(r.x0 + 8, r.y0 + 5, 10, open ? C_DIM : C_LOCK, port_levels[i].world);
        text(r.x0 + 74, r.y0 + 4, 12, open ? C_TEXT : C_LOCK, port_levels[i].name);
        int f = port_level_flags(i);
        if (f > 0)
            textb(r.x1 - 18, r.y0 + 4, 12, C_GREEN, "+");
    }
    scroll_bar(level_scroll, port_nlevels);
    nav_buttons();
    text(108, 218, 10, C_DIM, "A go");
}

static void draw_medals(void)
{
    gpu_rect(0, 0, BW, BH, C_BG);
    char title[48];
    snprintf(title, sizeof title, "Medals  %d / %d", port_medal_count(), PORT_NMEDALS);
    header(title);
    for (int k = 0; k < LEVEL_ROWS; k++) {
        int i = medal_scroll + k;
        if (i >= PORT_NMEDALS)
            break;
        Rect r = level_row(k);
        bool got = port_medal(i);
        panel(&r, got ? C_PANEL : C_LOCKED_PANEL);
        gpu_rect(r.x0 + 6, r.y0 + 6, r.x0 + 17, r.y0 + 17, got ? C_ACCENT : 0x3a4560ffu);
        text(r.x0 + 26, r.y0 + 4, 12, got ? C_TEXT : C_LOCK, got ? port_medal_names[i] : "? ? ?");
    }
    scroll_bar(medal_scroll, PORT_NMEDALS);
    nav_buttons();
}

/* the in-level page only changes with its numbers, the fps badge and the
 * item box: a signature of those. While it holds, the bottom screen is not
 * drawn at all (1.8 ms a frame on the Old 3DS) and keeps showing its last
 * image. A change is drawn two frames running, so both framebuffers hold it. */
static uint32_t sig_mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

static uint32_t clip_sig(uint32_t h, const Clip *c, int lvl)
{
    h = sig_mix(h, c->ch);
    h = sig_mix(h, (uint32_t)c->frame);
    h = sig_mix(h, c->visible);
    h = sig_mix(h, (uint32_t)(int32_t)(c->m.tx * 4));
    h = sig_mix(h, (uint32_t)(int32_t)(c->m.ty * 4));
    h = sig_mix(h, (uint32_t)(int32_t)(c->m.a * 256));
    if (lvl < 4)
        for (int i = 0; i < c->nkids; i++)
            h = clip_sig(h, c->kids[i], lvl + 1);
    return h;
}

static uint32_t level_sig(const GameState *gs, float fps)
{
    uint32_t h = 2166136261u;
    h = sig_mix(h, (uint32_t)gs->lives);
    h = sig_mix(h, (uint32_t)gs->coins);
    h = sig_mix(h, (uint32_t)gs->starcoins);
    h = sig_mix(h, (uint32_t)gs->koopalings);
    h = sig_mix(h, (uint32_t)(uintptr_t)gs->level_name);
    h = sig_mix(h, (uint32_t)(uintptr_t)gs->world);
    h = sig_mix(h, (uint32_t)port_medal_count());
    char v[24];
    snprintf(v, sizeof v, "%.0f", fps);
    for (const char *q = v; *q; q++)
        h = sig_mix(h, (uint8_t)*q);
    h = sig_mix(h, fps >= 29.0f || fps == 0);
    Clip *sb = clip_child_by_name(P.root, str_c("sparebox"));
    if (sb)
        h = clip_sig(h, sb, 0);
    return h;
}

void bottom_draw(const GameState *gs, unsigned cpu_ms, float fps)
{
    static uint32_t last_sig;
    static int fresh;   /* frames still to draw after a change */
    if (page == PAGE_NONE && !mirror_scene(gs)) {
        uint32_t sg = level_sig(gs, fps);
        if (sg != last_sig) {
            last_sig = sg;
            fresh = 2;
        }
        if (fresh <= 0)
            return;
        fresh--;
    } else {
        last_sig = 0;   /* another page: draw it, and the level page again after */
    }
    cur_fps = fps;
    render_set_cull(false, 0, 0, 0, 0);     /* the top screen's: this one shows other parts */
    gpu_begin_screen(1, C_BG, &ID);
    if (page == PAGE_LEVELS)
        draw_levels(gs);
    else if (page == PAGE_MEDALS)
        draw_medals();
    else {
        if (mirror_scene(gs))
            draw_mirror(gs);
        else
            draw_level(gs);
        if (page == PAGE_PAUSE)
            draw_pause();
    }
    fps_badge();
    if (page == PAGE_PAUSE) {
        /* diagnostics, while paused: frame time, textures, root frame */
        char dbg[64];
        int nt;
        unsigned tb;
        gpu_stats(&nt, &tb);
        snprintf(dbg, sizeof dbg, "%u ms  %d tex  %u KB  f%d", cpu_ms, nt, tb >> 10, gs->root_frame);
        text(70, 8, 9, C_DIM, dbg);
    }
}

void bottom_draw_cursor(float x, float y)
{
    /* a small arrow */
    gpu_rect(x - 1, y - 1, x + 2, y + 12, 0x000000ffu);
    gpu_rect(x - 1, y - 1, x + 9, y + 2, 0x000000ffu);
    gpu_rect(x, y, x + 1, y + 11, 0xffffffffu);
    gpu_rect(x, y, x + 8, y + 1, 0xffffffffu);
    for (int i = 0; i < 7; i++)
        gpu_rect(x + i, y + i, x + i + 2, y + i + 2, i < 6 ? 0xffffffffu : 0x000000ffu);
}

void bottom_draw_top_overlay(const GameState *gs)
{
    (void)gs;
    /* a medal just unlocked */
    int m = port_medal_recent();
    if (m >= 0 && toast_left <= 0) {
        char msg[80];
        snprintf(msg, sizeof msg, "Medal: %s", port_medal_names[m]);
        float w = text_width(FONT_SANS, true, 13, msg);
        float x = (TOP_W - w) / 2;
        gpu_rect(x - 10, TOP_H - 32, x + w + 10, TOP_H - 8, 0x000000c0u);
        gpu_rect(x - 10, TOP_H - 32, x - 6, TOP_H - 8, C_ACCENT);
        text_line(FONT_SANS, true, 13, x, TOP_H - 27, 0xffffffffu, msg, &ID);
    }
    if (toast_left > 0) {
        toast_left--;
        float w = text_width(FONT_SANS, true, 14, toast);
        float x = (TOP_W - w) / 2;
        gpu_rect(x - 10, 8, x + w + 10, 30, 0x000000c0u);
        text_line(FONT_SANS, true, 14, x, 12, 0xffffffffu, toast, &ID);
    }
    if (page != PAGE_NONE) {
        gpu_rect(0, 0, TOP_W, TOP_H, 0x00000080u);
        float w = text_width(FONT_SANS, true, 22, "PAUSED");
        text_line(FONT_SANS, true, 22, (TOP_W - w) / 2, 104, 0xffffffffu, "PAUSED", &ID);
    }
}
