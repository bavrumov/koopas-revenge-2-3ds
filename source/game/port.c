/* port.c: the port's view of the running movie. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "../runtime/render.h"

static Str *s_level, *s_player;
static bool widescreen_now;
static Str *s_wipes;
static int ch_cover, ch_cover2, ch_border;

/* characters of the sequel the port treats specially (checked at start-up
 * against what they should be, so another build of the SWF fails safe) */
static void find_chars(void)
{
    /* the off-stage cover: a shape over 2000 px wide with a stage-sized hole */
    for (int ch = 1; ch < g_nchars; ch++) {
        if (g_chars[ch].kind != CH_SHAPE)
            continue;
        const FlRect *b = &g_shapes[g_chars[ch].idx].bounds;
        if (b->xmax - b->xmin > 40000) {
            if (!ch_cover)
                ch_cover = ch;
            else if (!ch_cover2)
                ch_cover2 = ch;
        }
    }
    ch_border = 7149;   /* the world-coloured outline of the stage */
    if (ch_border >= g_nchars || g_chars[ch_border].kind != CH_SPRITE)
        ch_border = 0;
}

void port_init(void)
{
    s_level = str_c("level");
    s_player = str_c("player");
    find_chars();
    fast_scripts_init();
}

static const char *root_label(int *frame_out)
{
    Clip *r = P.root;
    const char *lab = NULL;
    for (int i = r->frame; i >= 1; i--) {
        int l = g_frames[r->spr->frame_first + i - 1].label;
        if (l) {
            lab = g_str[l]->s;
            break;
        }
    }
    if (frame_out)
        *frame_out = r->frame;
    return lab ? lab : "";
}

/* the level: attached by the game's makelevel (the menus' "level" clip is
 * the timeline's own) */
static Clip *game_level(void)
{
    Clip *lv = clip_child_by_name(P.root, s_level);
    return lv && (lv->cflags & CF_DYNAMIC) ? lv : NULL;
}

void port_top_view(PortView *pv)
{
    float sw = g_stage_w * VIEW_SCALE;   /* 330 */
    float sh = g_stage_h * VIEW_SCALE;   /* 240 */
    float ox = (TOP_W - sw) / 2;
    float oy = (TOP_H - sh) / 2;
    pv->view = (FlMatrix){VIEW_SCALE, 0, 0, VIEW_SCALE, ox, oy};
    pv->widescreen = game_level() != NULL;
    pv->clip_x0 = ox;
    pv->clip_y0 = oy;
    pv->clip_x1 = ox + sw;
    pv->clip_y1 = oy + sh;
}


static bool top_filter(void *ctx, Clip *c)
{
    (void)ctx;
#ifdef KOOPA_HOST
    static int hide[8], nhide = -1;
    if (nhide < 0) {
        nhide = 0;
        const char *e = getenv("KOOPA_HIDE");
        while (e && *e && nhide < 8) {
            hide[nhide++] = atoi(e);
            e = strchr(e, ',');
            if (e)
                e++;
        }
    }
    for (int i = 0; i < nhide; i++)
        if (c->ch == hide[i])
            return false;
#endif
    /* widescreen: the game covers what is outside its stage with a black
     * frame (a button's shape) and outlines the stage; neither is wanted when
     * the level goes on past the stage's sides */
    if (widescreen_now) {
        if (c->ch == ch_cover || c->ch == ch_cover2 || c->ch == ch_border)
            return false;
        /* the game parks helpers just off the stage (light effects, the
         * level's place holder, wipes): still out of sight */
        if (c->parent == P.root && !(c->cflags & CF_DYNAMIC)) {
            float x0, y0, x1, y1;
            if (clip_bounds(c, &c->m, &x0, &y0, &x1, &y1) &&
                (x1 <= 0.5f || y1 <= 0.5f || x0 >= g_stage_w - 0.5f || y0 >= g_stage_h - 0.5f))
                return false;
        }
    }
    return true;
}

void port_set_top_filter(bool on)
{
    render_set_filter(on ? top_filter : NULL, NULL);
    /* levels hold thousands of objects: skip the shapes off the top screen
     * (in stage coordinates, with a margin for glows) */
    PortView pv;
    port_top_view(&pv);
    widescreen_now = pv.widescreen;
    float x0 = -pv.view.tx / pv.view.a, x1 = (TOP_W - pv.view.tx) / pv.view.a;
    float y0 = -pv.view.ty / pv.view.d, y1 = (TOP_H - pv.view.ty) / pv.view.d;
    render_set_cull(on, x0 - 8, y0 - 8, x1 + 8, y1 + 8);
    /* widescreen: the game's wipe (the triangles between the map and a level)
     * covers its 550 px stage; stretched sideways it covers the whole top
     * screen, as it covers the whole window in Flash */
    Clip *w = on && widescreen_now ? clip_child_by_name(P.root, s_wipes ? s_wipes : (s_wipes = str_c("wipes"))) : NULL;
    if (w && w->type == DO_SPRITE) {
        float sx = (x1 - x0) / g_stage_w;
        FlMatrix st = {sx, 0, 0, 1, x0, 0};
        render_set_stretch(w, &st);
    } else
        render_set_stretch(NULL, NULL);
    /* and the backdrops' rows of copies (the water's surface, cloud bands)
     * made for the stage go on to the screen's edges (render.c) */
    render_set_widen(on && widescreen_now, x0, x1);
}

static int var_int(Clip *c, const char *name, int dflt)
{
    Value *v = props_get(&c->vars, str_c(name));
    if (!v)
        return dflt;
    double d = to_num(*v);
    return isnan(d) ? dflt : (int)d;
}

static bool var_bool(Clip *c, const char *name)
{
    Value *v = props_get(&c->vars, str_c(name));
    return v && to_bool(*v);
}

const PortLevel port_levels[] = {
    {"w1l0", "World 1", "Crashed Airship"},
    {"w1l1", "World 1-1", "Baby Steps"},
    {"w1l2", "World 1-2", "Fungi Beetles' Domain"},
    {"w1l3", "World 1-3", "'Shroom Tops"},
    {"w1l4", "World 1-4", "Yellow Block Road"},
    {"w1l5", "World 1-5", "Donovan Orville Nutt Bridge"},
    {"w1l6", "World 1-6", "Mario's Villa"},
    {"w1l7", "World 1-7", "Mushroom Way"},
    {"w1sp", "World 1-!", "Yellow Switch Palace"},
    {"w2l1", "World 2-1", "Sand and Brick"},
    {"w2l2", "World 2-2", "Garden Oasis"},
    {"w2l3", "World 2-3", "I Ain't Afraid o' No Ghosts"},
    {"w2l4", "World 2-4", "The Sun HATES You"},
    {"w2l5", "World 2-5", "Forsaken Pyramid"},
    {"w2la", "World 2-A", "Secret 'Shrooms"},
    {"w2sp", "World 2-!", "Green Switch Palace"},
    {"w0l1", "World 0-1", "Retro"},
    {"w3l1", "World 3-1", "Razor Reef"},
    {"w3l2", "World 3-2", "Falling Water"},
    {"w3l3", "World 3-3", "Confining Currents"},
    {"w3l4", "World 3-4", "My Name is Jonah"},
    {"w3sp", "World 3-!", "Red Switch Palace"},
    {"w4l1", "World 4-1", "Thunder Woods"},
    {"w4l2", "World 4-2", "House of Deception"},
    {"w4l3", "World 4-3", "Snow Day"},
    {"w4l4", "World 4-4", "Cave Column"},
    {"w4l5", "World 4-5", "Jolly Toy Factory"},
    {"w4sp", "World 4-!", "Blue Switch Palace"},
    {"w5l1", "World 5-1", "Reach for the Sky"},
    {"w5l2", "World 5-2", "Mario's Doomship"},
    {"w5l3", "World 5-3", "Castle Mario"},
    {"w5l4", "World 5-4", "Final Confrontation"},
};
const int port_nlevels = (int)(sizeof port_levels / sizeof port_levels[0]);

int port_level_flags(int i)
{
    if (i <= 0 || i >= port_nlevels)
        return -1;
    int v = var_int(P.root, port_levels[i].label, 1000000);
    return v >= 1000000 ? v - 1000000 : 0;
}

bool port_level_open(int i)
{
    if (i == 0)
        return var_int(P.root, "lives", 0) > 0;   /* the hub, once a file is loaded */
    /* the switch palaces keep no progress number: their block is the record */
    static const char *const sp[][2] = {{"w1sp", "yellowblock"}, {"w2sp", "greenblock"}, {"w3sp", "redblock"},
                                        {"w4sp", "blueblock"}};
    for (int k = 0; k < 4; k++)
        if (!strcmp(port_levels[i].label, sp[k][0]))
            return var_bool(P.root, sp[k][1]);
    int f = port_level_flags(i);
    return f > 0;
}

static bool any_button(void);

void port_state(GameState *gs)
{
    memset(gs, 0, sizeof *gs);
    gs->label = root_label(&gs->root_frame);
    gs->level_name = "";
    gs->world = "";
    gs->nbuttons = any_button();   /* only whether there are any is wanted */
#ifdef KOOPA_HOST
    if (getenv("KOOPA_BTNCHECK")) {
        float xy[128];
        int n = port_buttons(xy, 64);
        if ((n > 0) != gs->nbuttons)
            fprintf(stderr, "BTNCHECK MISMATCH f%lu: walk %d, list %d\n", (unsigned long)P.frame_counter, n, gs->nbuttons);
        static int seen;
        if (n > 0 && !seen++)
            fprintf(stderr, "BTNCHECK buttons on stage at f%lu\n", (unsigned long)P.frame_counter);
    }
#endif
    Clip *r = P.root;
    gs->lives = var_int(r, "lives", 0);
    gs->coins = var_int(r, "coins", 0);
    gs->starcoins = var_int(r, "starcoins", 0);
    static const char *const kl[7] = {"larry", "morton", "wendy", "iggy", "roy", "lemmy", "ludwig"};
    for (int i = 0; i < 7; i++)
        gs->koopalings += var_bool(r, kl[i]);
    gs->paused = var_bool(r, "gamepause");
    gs->scene = game_level() ? SCENE_LEVEL : SCENE_MENU;
    if (gs->scene == SCENE_LEVEL)
        for (int i = 0; i < port_nlevels; i++)
            if (!strcmp(gs->label, port_levels[i].label)) {
                gs->level_name = port_levels[i].name;
                gs->world = port_levels[i].world;
            }
}

/* Widescreen: the levels' backdrop (the root's lowest clip) is only as wide
 * as the stage. Before the movie is drawn, draw it mirrored at both sides so
 * the screen's edges continue it. */
void port_draw_under(void)
{
    if (!game_level() || !P.root->nkids)
        return;
    Clip *b = P.root->kids[0];
    float x0, y0, x1, y1;
    if (!b->visible || !clip_bounds(b, &b->m, &x0, &y0, &x1, &y1))
        return;
    if (x0 > 1 || x1 < g_stage_w - 1 || x1 > g_stage_w + 40)
        return;     /* not a stage-sized backdrop */
    const FlMatrix left = {-1, 0, 0, 1, 2 * x0, 0}, right = {-1, 0, 0, 1, 2 * x1, 0};
    render_clip(b, &left);
    render_clip(b, &right);
}

/* Widescreen: the room's sides, in top-screen pixels. The game stops its
 * camera where the stage's edge meets level.left - 5 (or level.right + 5),
 * so the original never shows past them; the wider screen would, showing
 * the art beyond a wall (the next room, a box out of reach). The sides are
 * kept to the screen's margins: what the stage shows is never covered. */
bool port_room_edges(const PortView *pv, float *sx0, float *sx1)
{
    Clip *lv = game_level();
    if (!lv || !pv->widescreen)
        return false;
    /* the world map: past its sides is only more sea, and it looks right */
    static Str *s_map;
    if (!s_map)
        s_map = str_c("mapscreen");
    if (P.root->frame == clip_find_label(P.root, s_map))
        return false;
    Value *l = props_get(&lv->vars, str_c("left")), *r = props_get(&lv->vars, str_c("right"));
    if (!l || !r)
        return false;
    double left = to_num(*l), right = to_num(*r);
    if (isnan(left) || isnan(right) || right <= left)
        return false;
    /* the level is the root's child: its matrix is level -> stage */
    float x0 = (float)(lv->m.a * (left - 5) + lv->m.tx), x1 = (float)(lv->m.a * (right + 5) + lv->m.tx);
    x0 = pv->view.a * x0 + pv->view.tx;
    x1 = pv->view.a * x1 + pv->view.tx;
    *sx0 = x0 < pv->clip_x0 ? x0 : pv->clip_x0;
    *sx1 = x1 > pv->clip_x1 ? x1 : pv->clip_x1;
    return true;
}

/* Jump to a level, as the bottom screen's level list does, by the game's own
 * two routes: out of the current level as its exits leave (the wipe's "exit":
 * deletelevel, then the map screen), then in from the map as the map enters
 * one (stopAllSounds; wipes.goto = the level; wipes.gotoAndPlay(2)). The game
 * never goes from one level straight to another: doing that (deletelevel and
 * a jump to the label) also unloaded `levelplace`, the placeholder the next
 * level swaps into, and the airship came up without the player, a soft lock.
 * port_frame makes the second step once the map has run a few frames. */
static char goto_pending[24];
static int goto_wait;

static bool map_enter(const char *label)
{
    Clip *w = clip_child_by_name(P.root, str_c("wipes"));
    if (!w || w->type != DO_SPRITE)
        return false;
    player_stop_sounds();
    Str *g = str_c("goto");
    str_onclip(g);
    props_set(&w->vars, g, v_str(str_c(label)));
    Value two = v_num(2);
    g_gc_locked = true;
    vm_call_method(v_clip(w), str_c("gotoAndPlay"), 1, &two);
    g_gc_locked = false;
    player_run_queue();
    return true;
}

bool port_goto_label(const char *label)
{
    int fr = clip_find_label(P.root, str_c(label));
    if (!fr || fr == P.root->frame || goto_pending[0])
        return false;   /* (to the frame it is on: Flash would do nothing either) */
    int map = clip_find_label(P.root, str_c("mapscreen"));
    if (map && P.root->frame == map && map_enter(label))
        return true;    /* on the map already (its level clip is the last one, emptied) */
    Value *dl = props_get(&P.root->vars, str_c("deletelevel"));
    if (map && dl && dl->t == V_OBJ && clip_child_by_name(P.root, s_level)) {
        g_gc_locked = true;
        vm_call(*dl, v_clip(P.root), 0, NULL);
        g_gc_locked = false;
        player_stop_sounds();
        clip_goto(P.root, map, false);
        player_run_queue();
        snprintf(goto_pending, sizeof goto_pending, "%s", label);
        goto_wait = 3;
        return true;
    }
    player_stop_sounds();
    clip_goto(P.root, fr, false);
    player_run_queue();
    return true;
}

void port_frame(void)
{
    if (!goto_pending[0] || --goto_wait > 0)
        return;
    int map = clip_find_label(P.root, str_c("mapscreen"));
    if (P.root->frame == map && !map_enter(goto_pending)) {
        int fr = clip_find_label(P.root, str_c(goto_pending));
        if (fr)
            clip_goto(P.root, fr, false);
    }
    goto_pending[0] = 0;
}

static void dump_tree(FILE *f, Clip *c, int ind)
{
    if (ind > 4)
        return;
    for (int i = 0; i < c->nkids; i++) {
        Clip *k = c->kids[i];
        if (k->type != DO_SPRITE && !k->name)
            continue;
        fprintf(f, "%*s%d: ch %d %s frame %d/%d%s x=%.1f y=%.1f%s%s\n", ind * 2, "", (int)k->depth, k->ch,
                k->name ? k->name->s : "-", k->frame, k->nframes, k->playing ? " playing" : "", k->m.tx, k->m.ty,
                k->visible ? "" : " hidden", k->vars.n ? " vars" : "");
        dump_tree(f, k, ind + 1);
    }
}

static void dump_masks(FILE *f, Clip *c, int lvl)
{
    for (int i = 0; i < c->nkids; i++) {
        Clip *k = c->kids[i];
        if (k->clipdepth) {
            FlMatrix g;
            float x0, y0, x1, y1;
            clip_global_matrix(k, &g);
            if (clip_bounds(k, &g, &x0, &y0, &x1, &y1))
                fprintf(f, "  mask lvl %d: ch %d (in ch %d) depth %d..%d global %.0f,%.0f-%.0f,%.0f\n", lvl, k->ch, c->ch,
                        (int)k->depth, k->clipdepth, x0, y0, x1, y1);
        }
        if (lvl < 3)
            dump_masks(f, k, lvl + 1);
    }
}

void port_debug_dump(FILE *f)
{
    if (getenv("KOOPA_MASKS"))
        dump_masks(f, P.root, 0);
    int fr;
    const char *lab = root_label(&fr);
    fprintf(f, "root frame %d (%s) %s\n", fr, lab, P.root->playing ? "playing" : "stopped");
    for (int i = 0; i < P.root->vars.n; i++)
        fprintf(f, "  %s = %s\n", P.root->vars.p[i].name->s, to_str(P.root->vars.p[i].v)->s);
    if (getenv("KOOPA_TREE"))
        dump_tree(f, P.root, 1);
    if (getenv("KOOPA_ROOTKIDS"))
        for (int i = 0; i < P.root->nkids; i++) {
            Clip *k = P.root->kids[i];
            float x0, y0, x1, y1;
            bool b = clip_bounds(k, &k->m, &x0, &y0, &x1, &y1);
            fprintf(f, "  root kid %d: type %d ch %d %s bounds %s%.0f,%.0f-%.0f,%.0f%s clip %d\n", (int)k->depth, k->type, k->ch,
                    k->name ? k->name->s : "-", b ? "" : "(none) ", x0, y0, x1, y1, k->visible ? "" : " hidden", k->clipdepth);
        }
}

/* ------------------------------------------------------------------ menu navigation */

typedef struct { float x, y; } Pt;

static void collect(Clip *c, const FlMatrix *pm, Pt *out, int *n, int max)
{
    if (!c->visible || *n >= max)
        return;
    FlMatrix m;
    mat_mul(&c->m, pm, &m);
    if (c->type == DO_BUTTON) {
        float x0, y0, x1, y1;
        if (button_hit_bounds(c, &m, &x0, &y0, &x1, &y1)) {
            /* only buttons on the stage */
            float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
            bool huge = x1 - x0 > g_stage_w * 1.5f;   /* a click blocker around the stage */
            if (!huge && cx >= 0 && cy >= 0 && cx <= g_stage_w && cy <= g_stage_h) {
                out[*n].x = cx;
                out[*n].y = cy;
                (*n)++;
            }
        }
        return;
    }
    if (c->type != DO_SPRITE)
        return;
    for (int i = 0; i < c->nkids; i++)
        collect(c->kids[i], &m, out, n, max);
}

/* is any button on the stage? What collect would find, from the buttons up:
 * a level holds thousands of clips and few or no buttons */
static bool any_button(void)
{
    for (int i = 0; i < g_nbuttons; i++) {
        Clip *b = g_live_buttons[i];
        FlMatrix m = b->m;
        bool ok = b->visible;
        Clip *c = b->parent;
        for (; ok && c; c = c->parent) {
            if (!c->visible || c->type != DO_SPRITE) {
                ok = false;
                break;
            }
            FlMatrix t;
            mat_mul(&m, &c->m, &t);
            m = t;
            if (c == P.root)
                break;
        }
        if (!ok || c != P.root)
            continue;
        float x0, y0, x1, y1;
        if (button_hit_bounds(b, &m, &x0, &y0, &x1, &y1)) {
            float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
            bool huge = x1 - x0 > g_stage_w * 1.5f;
            if (!huge && cx >= 0 && cy >= 0 && cx <= g_stage_w && cy <= g_stage_h)
                return true;
        }
    }
    return false;
}

int port_buttons(float *xy, int max)
{
    Pt pts[64];
    int n = 0;
    if (g_nbuttons <= 0)
        return 0;   /* none anywhere: skip the walk (a level has thousands of clips) */
    collect(P.root, &M_IDENT, pts, &n, max < 64 ? max : 64);
    for (int i = 0; i < n; i++) {
        xy[2 * i] = pts[i].x;
        xy[2 * i + 1] = pts[i].y;
    }
    return n;
}

void port_snap(int dir, float *x, float *y)
{
    float xy[128];
    int n = port_buttons(xy, 64);
    float best = 1e9f;
    int bi = -1;
    for (int i = 0; i < n; i++) {
        float dx = xy[2 * i] - *x, dy = xy[2 * i + 1] - *y;
        float along, perp;
        switch (dir) {
        case 0: along = -dx; perp = dy; break;
        case 1: along = dx; perp = dy; break;
        case 2: along = -dy; perp = dx; break;
        default: along = dy; perp = dx; break;
        }
        if (along < 4)
            continue;
        float score = along + 2.5f * fabsf(perp);
        if (score < best) {
            best = score;
            bi = i;
        }
    }
    if (bi < 0 && n > 0 && (*x < 0 || *y < 0)) {
        bi = 0;
    }
    if (bi >= 0) {
        *x = xy[2 * bi];
        *y = xy[2 * bi + 1];
    }
}

/* ------------------------------------------------------------------ medals */

/* The game unlocks Newgrounds medals; on the 3DS they are kept on the SD card
 * and shown on the bottom screen. The list is the game's own, in its order. */
const char *const port_medal_names[PORT_NMEDALS] = {
    "One of Seven", "Complete Septet", "Baby Crusher", "Compulsive Gardener", "Destructo Jump",
    "Dizzy Jump", "Donut Plains Ghost House", "Happy Faic", "Looks Familiar", "Projectile Power",
    "Reference Q. Moneybags", "Robot Dog or Prog Rock", "SML2: Seventy-Five Silver Coins",
    "Switch Master", "Switzerland", "Tanooki Proxy", "The Bloodening", "Tuna!", "96*", "THE END",
};

static bool medals[PORT_NMEDALS];
static bool medals_loaded;
static int medal_new = -1;
static uint32_t medal_new_tick;

static void medals_load(void)
{
    if (medals_loaded)
        return;
    medals_loaded = true;
    char buf[2048];
    size_t len;
    if (!plat_save_read("medals.txt", buf, sizeof buf - 1, &len))
        return;
    buf[len] = 0;
    for (char *line = buf; line && *line;) {
        char *nl = strchr(line, '\n');
        if (nl)
            *nl = 0;
        for (int i = 0; i < PORT_NMEDALS; i++)
            if (!strcmp(line, port_medal_names[i]))
                medals[i] = true;
        line = nl ? nl + 1 : NULL;
    }
}

bool port_medal(int i)
{
    medals_load();
    return i >= 0 && i < PORT_NMEDALS && medals[i];
}

int port_medal_count(void)
{
    medals_load();
    int n = 0;
    for (int i = 0; i < PORT_NMEDALS; i++)
        n += medals[i];
    return n;
}

int port_medal_recent(void)
{
    /* the medal unlocked in the last few seconds, for a toast */
    if (medal_new >= 0 && P.frame_counter - medal_new_tick < 120)
        return medal_new;
    return -1;
}

void port_ng_call(Str *method, int nargs, const Value *args)
{
    if (strcmp(method->s, "unlockMedal") || nargs < 1)
        return;
    medals_load();
    Str *name = to_str(args[0]);
    for (int i = 0; i < PORT_NMEDALS; i++)
        if (!strcmp(name->s, port_medal_names[i])) {
            if (medals[i])
                return;
            medals[i] = true;
            medal_new = i;
            medal_new_tick = P.frame_counter;
            plat_log("medal: %s", name->s);
            char buf[2048];
            size_t len = 0;
            for (int k = 0; k < PORT_NMEDALS; k++)
                if (medals[k])
                    len += (size_t)snprintf(buf + len, sizeof buf - len, "%s\n", port_medal_names[k]);
            plat_save_write("medals.txt", buf, len);
            return;
        }
    plat_log("medal not in the list: %s", name->s);
}
