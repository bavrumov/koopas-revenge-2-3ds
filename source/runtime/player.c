/* player.c: the frame loop.
 *
 * Each tick runs the sprites in AVM1's execution order: newest first, by when
 * each was made (Clip.exec_order), not by depth. A sprite's construct and load
 * events are queued when it is made; each pass then queues its enterFrame
 * (clip events, then an onEnterFrame handler a script set) and advances it a
 * frame (one made this tick waits for the next). The queued actions (frame
 * scripts, clip events, button actions, handlers) run after the pass, in
 * order, including those queued while running. Matched tick for tick against
 * Ruffle with tools/instrument_swf.py (docs/reference-traces.md).
 *
 * Objects are collected at the start of a tick, when no script runs; clips
 * removed during a tick are freed at its end. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flash.h"

Player P;

typedef struct {
    uint16_t idx, gen;  /* the clip, as a handle: it may be gone when the item runs */
    int32_t script;     /* -1: call fn with the clip as `this` */
    Value fn;
} QItem;

#define QMAX 8192
static QItem queue[QMAX];
static int qhead, qtail;

static Str *k_onEnterFrame, *k_onPress, *k_onRelease, *k_onRollOver, *k_onRollOut,
    *k_onReleaseOutside, *k_onLoad, *k_onMouseDown, *k_onMouseUp;

static void enqueue(Clip *c, int script, Value fn)
{
    int next = (qtail + 1) % QMAX;
    if (next == qhead) {
        plat_log("action queue full");
        return;
    }
    queue[qtail].idx = c->idx;
    queue[qtail].gen = c->gen;
    queue[qtail].script = script;
    queue[qtail].fn = fn;
    qtail = next;
}

void player_queue_script(Clip *c, int script) { enqueue(c, script, v_undef()); }
void player_queue_call(Clip *c, Value fn) { enqueue(c, -1, fn); }

void player_run_queue(void)
{
    int guard = 0;
    while (qhead != qtail && guard++ < 200000) {
        QItem it = queue[qhead];
        qhead = (qhead + 1) % QMAX;
        Clip *c = P.pool[it.idx];
        /* the clip may have been removed by an earlier action */
        if (!c || c->gen != it.gen || !c->alive)
            continue;
        if (it.script >= 0)
            vm_run(it.script, c);
        else {
            g_gc_locked = true;
            vm_call(it.fn, v_clip(c), 0, NULL);
            g_gc_locked = false;
        }
    }
}

void player_gc_roots(void (*mark)(Value))
{
    for (int i = qhead; i != qtail; i = (i + 1) % QMAX)
        mark(queue[i].fn);
}

static void queue_events(Clip *c, int mask)
{
#ifdef KOOPA_HOST
    static int evlog = -1;
    if (evlog < 0)
        evlog = getenv("KOOPA_EVLOG") ? atoi(getenv("KOOPA_EVLOG")) : 0;
    if (evlog && c->ch == evlog && mask != EV_ENTERFRAME)
        fprintf(stderr, "[%u] events %d on ch %d idx %d (has %d, ev_count %d)\n", P.frame_counter, mask, c->ch, c->idx,
                c->ev_mask, c->ev_count);
#endif
    if (!(c->ev_mask & mask))
        return;
    for (int i = 0; i < c->ev_count; i++) {
        const FlEvent *e = &g_events[c->ev_first + i];
        if (e->mask & mask)
            player_queue_script(c, e->script);
    }
}

/* a handler a script set on the clip (onEnterFrame = function...) */
static void queue_handler(Clip *c, Str *name)
{
    if (!c->vars.n)
        return;
    Value *v = props_get(&c->vars, name);
    if (v && v->t == V_OBJ && (v->u.o->kind == OBJ_FUNC || v->u.o->kind == OBJ_NATIVE))
        player_queue_call(c, *v);
}

void player_clip_made(Clip *c)
{
    c->loaded = true;
    queue_events(c, EV_CONSTRUCT);
    queue_events(c, EV_LOAD);
}

static void run_sprite(Clip *c)
{
    if (!c->loaded) {
        c->loaded = true;
        queue_events(c, EV_LOAD);
    } else {
        queue_events(c, EV_ENTERFRAME);
        queue_handler(c, k_onEnterFrame);
    }
    if (c->born != P.frame_counter)
        clip_advance(c);
}

typedef struct {
    uint32_t order;
    Value h;
} ExecEnt;

static ExecEnt *exec_list;
static int exec_n, exec_cap;

/* the sprites on the execution list (only_new: those that have not run yet) */
static void collect(Clip *c, bool only_new)
{
    if (c->type == DO_SPRITE && c->exec_order && (!only_new || !c->loaded)) {
        if (exec_n == exec_cap) {
            exec_cap = exec_cap ? exec_cap * 2 : 2048;
            exec_list = realloc(exec_list, sizeof *exec_list * exec_cap);
        }
        exec_list[exec_n].order = c->exec_order;
        exec_list[exec_n].h = v_clip(c);
        exec_n++;
    }
    if (c->type == DO_SPRITE || c->type == DO_BUTTON)
        for (int i = 0; i < c->nkids; i++)
            collect(c->kids[i], only_new);
}

static int newest_first(const void *a, const void *b)
{
    uint32_t x = ((const ExecEnt *)a)->order, y = ((const ExecEnt *)b)->order;
    return x < y ? 1 : x > y ? -1 : 0;
}

static ExecEnt *snap;
static int snap_cap;

static void run_pass(bool only_new)
{
    exec_n = 0;
    collect(P.root, only_new);
    qsort(exec_list, exec_n, sizeof *exec_list, newest_first);
    /* run by handle: a sprite's actions can remove others */
    int n = exec_n;
    if (n > snap_cap) {
        snap_cap = n;
        snap = realloc(snap, sizeof *snap * snap_cap);
    }
    memcpy(snap, exec_list, sizeof *snap * n);
    for (int i = 0; i < n; i++) {
        Clip *c = to_clip(snap[i].h);
        if (c && (!only_new || !c->loaded))
            run_sprite(c);
    }
}

static bool any_new(Clip *c)
{
    if (c->type == DO_SPRITE && c->exec_order && !c->loaded)
        return true;
    if (c->type == DO_SPRITE || c->type == DO_BUTTON)
        for (int i = 0; i < c->nkids; i++)
            if (any_new(c->kids[i]))
                return true;
    return false;
}

static void visit_all(void)
{
    run_pass(false);
    /* sprites made during the pass (placed by a frame advance) get their load
     * event in this tick too */
    for (int guard = 0; guard < 32 && any_new(P.root); guard++)
        run_pass(true);
}

/* ------------------------------------------------------------------ mouse */

static Value hover;        /* button or clip with mouse events under the mouse (a handle) */
static bool was_down;
static float last_mx, last_my;

static bool has_handler(Clip *c, Str *name)
{
    if (!c->vars.n)
        return false;
    Value *v = props_get(&c->vars, name);
    return v && v->t == V_OBJ;
}

static bool is_mouse_clip(Clip *c)
{
    if (c->ev_mask & (EV_ROLLOVER | EV_PRESS | EV_RELEASE | EV_ROLLOUT | EV_RELEASEOUTSIDE))
        return true;
    return has_handler(c, k_onRelease) || has_handler(c, k_onPress) || has_handler(c, k_onRollOver);
}

static void run_button_cond(Clip *b, uint16_t cond)
{
    if (b->type == DO_BUTTON) {
        const FlButton *bt = &g_buttons[g_chars[b->ch].idx];
        for (int i = 0; i < bt->act_count; i++) {
            const FlButtonAct *a = &g_button_acts[bt->act_first + i];
            if (a->cond & cond)
                player_queue_script(b->parent ? b->parent : b, a->script);
        }
        return;
    }
    /* a clip acting as a button: its on(...) clip events and handlers */
    if (cond & 0x0001) {
        queue_events(b, EV_ROLLOVER);
        queue_handler(b, k_onRollOver);
    }
    if (cond & 0x0002) {
        queue_events(b, EV_ROLLOUT);
        queue_handler(b, k_onRollOut);
    }
    if (cond & 0x0004) {
        queue_events(b, EV_PRESS);
        queue_handler(b, k_onPress);
    }
    if (cond & 0x0008) {
        queue_events(b, EV_RELEASE);
        queue_handler(b, k_onRelease);
    }
    if (cond & 0x0040) {
        queue_events(b, EV_RELEASEOUTSIDE);
        queue_handler(b, k_onReleaseOutside);
    }
}

/* topmost button (or mouse clip) under the mouse; children drawn later are on top */
static Clip *pick(Clip *c, const FlMatrix *pm)
{
    if (!c->visible)
        return NULL;
    FlMatrix m;
    mat_mul(&c->m, pm, &m);
    if (c->type == DO_BUTTON) {
        return button_hit_point(c, &m, P.mouse_x, P.mouse_y) ? c : NULL;
    }
    if (c->type != DO_SPRITE)
        return NULL;
    if (is_mouse_clip(c)) {
        float x0, y0, x1, y1;
        if (clip_bounds(c, &m, &x0, &y0, &x1, &y1) &&
            P.mouse_x >= x0 && P.mouse_x <= x1 && P.mouse_y >= y0 && P.mouse_y <= y1)
            return c;
        return NULL;
    }
    for (int i = c->nkids - 1; i >= 0; i--) {
        Clip *hit = pick(c->kids[i], &m);
        if (hit)
            return hit;
    }
    return NULL;
}

Clip *player_pick(void)
{
    return pick(P.root, &M_IDENT);
}

void player_mouse(float x, float y, bool down)
{
    P.mouse_x = x;
    P.mouse_y = y;
    P.mouse_down = down;
}

static void broadcast(Clip *c, int mask)
{
    if (c->ev_mask & mask)
        queue_events(c, mask);
    for (int i = 0; i < c->nkids; i++)
        broadcast(c->kids[i], mask);
}

static void update_mouse(void)
{
    Clip *h = to_clip(hover);
    Clip *now = player_pick();
#ifdef KOOPA_HOST
    if (getenv("KOOPA_PICK") && P.mouse_down != was_down)
        fprintf(stderr, "pick at %.0f,%.0f down=%d: %s ch %d\n", P.mouse_x, P.mouse_y, P.mouse_down,
                now ? (now->type == DO_BUTTON ? "button" : "clip") : "nothing", now ? now->ch : -1);
#endif
    bool down = P.mouse_down;
    if (down && !was_down)
        broadcast(P.root, EV_MOUSEDOWN);
    if (!down && was_down)
        broadcast(P.root, EV_MOUSEUP);
    if (P.mouse_x != last_mx || P.mouse_y != last_my)
        broadcast(P.root, EV_MOUSEMOVE);
    last_mx = P.mouse_x;
    last_my = P.mouse_y;
    /* the move first (as if the button state had not changed), then the press
     * or release: a tap on the touch screen is a move and a press at once */
    if (now != h) {
        if (h) {
            if (h->type == DO_BUTTON)
                clip_button_state(h, 0);
            run_button_cond(h, was_down ? 0x0010 : 0x0002);
        }
        if (now) {
            if (now->type == DO_BUTTON)
                clip_button_state(now, was_down ? 2 : 1);
            run_button_cond(now, was_down ? 0x0080 : 0x0001);
        }
        hover = v_clip(now);
    }
    if (now) {
        if (down && !was_down) {
            if (now->type == DO_BUTTON)
                clip_button_state(now, 2);
            run_button_cond(now, 0x0004);
        } else if (!down && was_down) {
            if (now->type == DO_BUTTON)
                clip_button_state(now, 1);
            run_button_cond(now, 0x0008);
        }
    } else if (h && !down && was_down) {
        run_button_cond(h, 0x0040);   /* releaseOutside */
    }
    was_down = down;
}

/* ------------------------------------------------------------------ main loop */

void player_init(void)
{
    memset(&P, 0, sizeof P);
    g_str = malloc(sizeof(Str *) * g_nstrings);
    for (int i = 0; i < g_nstrings; i++)
        g_str[i] = str_c(g_strings[i]);
    k_onEnterFrame = str_c("onEnterFrame");
    k_onPress = str_c("onPress");
    k_onRelease = str_c("onRelease");
    k_onRollOver = str_c("onRollOver");
    k_onRollOut = str_c("onRollOut");
    k_onReleaseOutside = str_c("onReleaseOutside");
    k_onLoad = str_c("onLoad");
    k_onMouseDown = str_c("onMouseDown");
    k_onMouseUp = str_c("onMouseUp");
    builtins_init();
    P.rng = 0x1234567u;
    P.mouse_shown = true;
    P.frame_counter = 1;
    P.ms = 0;
    P.root = clip_new(DO_SPRITE, 0, NULL);
    P.root->frame = 1;
    P.root->loaded = true;
    /* frame 1 of the root */
    clip_goto_first(P.root);
    player_run_queue();
    clip_reap();
}

void player_tick(void)
{
    gc_maybe();
    P.ms = (uint32_t)(P.frame_counter * 1000.0 / g_fps);
    /* input is handled between frames, as in Flash: what a click makes runs
     * and advances in the frame that follows */
    update_mouse();
    player_run_queue();
    P.frame_counter++;
    visit_all();
    player_run_queue();
    clip_reap();
}

void player_stop_sounds(void)
{
    plat_sound_stop_all();
}

void player_state_reset(void)
{
    qhead = qtail = 0;
    hover = v_undef();
    was_down = false;
}
