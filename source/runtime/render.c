/* render.c: walks the display tree and hands each visible shape image, glyph run
 * and mask to the platform. Matrices given to the platform map image pixels to
 * stage pixels; the platform adds its own view (scale and scroll). */
#include <math.h>
#include <string.h>

#include "flash.h"
#include "render.h"

static RenderFilter filter;
static void *filter_ctx;
static Clip *stretch_c;
static FlMatrix stretch_m;
static bool cull_on;
static float cull_x0, cull_y0, cull_x1, cull_y1;
static int cur_cmat = -1;
#ifdef KOOPA_HOST
#include <stdlib.h>
long g_rc_draw, g_rc_vis, g_rc_shape, g_rc_cull, g_rc_spr, g_rc_boxcull, g_rc_recomp;
#define RC(x) (x)++
#else
#define RC(x)
#endif

void render_set_cull(bool on, float x0, float y0, float x1, float y1)
{
    cull_on = on;
    cull_x0 = x0;
    cull_y0 = y0;
    cull_x1 = x1;
    cull_y1 = y1;
}

static bool offscreen(const FlRect *r, const FlMatrix *m)
{
    if (!cull_on)
        return false;
    float xs[4], ys[4];
    float ax = r->xmin / 20.0f, bx = r->xmax / 20.0f, ay = r->ymin / 20.0f, by = r->ymax / 20.0f;
    mat_apply(m, ax, ay, &xs[0], &ys[0]);
    mat_apply(m, bx, ay, &xs[1], &ys[1]);
    mat_apply(m, ax, by, &xs[2], &ys[2]);
    mat_apply(m, bx, by, &xs[3], &ys[3]);
    float x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
    for (int i = 1; i < 4; i++) {
        if (xs[i] < x0) x0 = xs[i];
        if (xs[i] > x1) x1 = xs[i];
        if (ys[i] < y0) y0 = ys[i];
        if (ys[i] > y1) y1 = ys[i];
    }
    return x1 < cull_x0 || x0 > cull_x1 || y1 < cull_y0 || y0 > cull_y1;
}

static bool box_offscreen(const float b[4], const FlMatrix *m)
{
    float xs[4], ys[4];
    mat_apply(m, b[0], b[1], &xs[0], &ys[0]);
    mat_apply(m, b[2], b[1], &xs[1], &ys[1]);
    mat_apply(m, b[0], b[3], &xs[2], &ys[2]);
    mat_apply(m, b[2], b[3], &xs[3], &ys[3]);
    float x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
    for (int i = 1; i < 4; i++) {
        if (xs[i] < x0) x0 = xs[i];
        if (xs[i] > x1) x1 = xs[i];
        if (ys[i] < y0) y0 = ys[i];
        if (ys[i] > y1) y1 = ys[i];
    }
    return x1 < cull_x0 || x0 > cull_x1 || y1 < cull_y0 || y0 > cull_y1;
}

/* a sprite wholly off the screen: nothing below it would be drawn (each
 * shape's own test would fail), so pass over it. Not for a level's big
 * containers, whose boxes change every frame */
static bool sprite_offscreen(Clip *c, const FlMatrix *m)
{
#ifdef KOOPA_HOST
    static int off = -1;
    if (off < 0)
        off = getenv("KOOPA_NOBOX") != NULL;
    if (off)
        return false;
#endif
    if (c->nkids > 64 || (c->fx && g_fx[c->fx].glow && g_fx[c->fx].glow_r > 0))
        return false;
    float b[4];
    int r = clip_sub_bounds(c, b);
    if (r < 0)
        return false;
    return r == 0 || box_offscreen(b, m);
}

void render_set_filter(RenderFilter f, void *ctx)
{
    filter = f;
    filter_ctx = ctx;
    if (!f)
        stretch_c = NULL;
}

void render_set_stretch(Clip *c, const FlMatrix *m)
{
    stretch_c = c && m ? c : NULL;
    if (stretch_c)
        stretch_m = *m;
}

static void draw_shape_index(int si, const FlMatrix *m, const FlCxform *cx)
{
    const FlShape *s = &g_shapes[si];
    RC(g_rc_shape);
    if (offscreen(&s->bounds, m)) {
        RC(g_rc_cull);
        return;
    }
    for (int i = 0; i < s->img_count; i++) {
        int ii = s->img_first + i;
        const FlImage *im = &g_images[ii];
        if (s->img_count > 1 && cull_on) {
            FlRect tr = {(int32_t)(im->ox * 20), (int32_t)((im->ox + im->w * im->px) * 20),
                         (int32_t)(im->oy * 20), (int32_t)((im->oy + im->h * im->px) * 20)};
            if (offscreen(&tr, m))
                continue;
        }
        /* image pixel -> shape space (stage px) -> global */
        FlMatrix pm = {im->px, 0, 0, im->px, im->ox, im->oy};
        FlMatrix g;
        mat_mul(&pm, m, &g);
        plat_draw_image(ii, im->in_l, im->in_t, im->w - im->in_r, im->h - im->in_b, &g, cx);
    }
}

static int morph_state(Clip *c)
{
    const FlMorph *mo = &g_morphs[g_chars[c->ch].idx];
    int best = mo->st_first;
    int bestd = 1 << 30;
    for (int i = 0; i < mo->st_count; i++) {
        int d = g_morph_states[mo->st_first + i].ratio - c->ratio;
        if (d < 0)
            d = -d;
        if (d < bestd) {
            bestd = d;
            best = mo->st_first + i;
        }
    }
    return g_morph_states[best].shape;
}

static void draw(Clip *c, const FlMatrix *pm, const FlCxform *pcx, int depth_level);

static void draw_kids(Clip *c, const FlMatrix *m, const FlCxform *cx, int level)
{
    for (int i = 0; i < c->nkids; i++) {
        Clip *k = c->kids[i];
        if (k->clipdepth) {
            /* k masks the siblings above it up to clipdepth */
            int end = k->clipdepth;
            if (k->visible || true) {
                FlMatrix km;
                mat_mul(&k->m, m, &km);
                plat_mask_begin();
                draw(k, m, &CX_IDENT, level + 1);
                plat_mask_end();
            }
            int j = i + 1;
            for (; j < c->nkids && c->kids[j]->depth <= TIMELINE_DEPTH(end); j++)
                draw(c->kids[j], m, cx, level + 1);
            plat_mask_pop();
            i = j - 1;
            continue;
        }
        draw(k, m, cx, level + 1);
    }
}

static void draw_content(Clip *c, const FlMatrix *m, const FlCxform *cx, int level);

static void draw(Clip *c, const FlMatrix *pm, const FlCxform *pcx, int level)
{
    RC(g_rc_draw);
    if (!c->visible)
        return;
    if (filter && !filter(filter_ctx, c))
        return;
    RC(g_rc_vis);
    if (c->type == DO_SPRITE)
        RC(g_rc_spr);
    FlCxform cx;
    cx_mul(&c->cx, pcx, &cx);
    if (cx.mul[3] <= 0 && cx.add[3] <= 0 && !plat_in_mask())
        return;     /* invisible hit boxes */
    FlMatrix m;
    if (c == stretch_c) {
        FlMatrix t;
        mat_mul(&c->m, &stretch_m, &t);
        mat_mul(&t, pm, &m);
    } else
        mat_mul(&c->m, pm, &m);
    if (cull_on && c->type == DO_SPRITE && sprite_offscreen(c, &m)) {
        RC(g_rc_boxcull);
        return;
    }
    if (c->fx && !plat_in_mask()) {
        const FlFx *fx = &g_fx[c->fx];
        int saved = cur_cmat;
        if (fx->glow && fx->glow_r > 0) {
            /* an outer glow: the clip in the glow's colour, drawn around itself */
            float k = sqrtf(fabsf(m.a * m.d - m.b * m.c));
            float r = fx->glow_r * 0.5f * k;
            if (r < 0.75f)
                r = 0.75f;
            float a = (fx->glow & 255) / 255.0f * fminf(1.0f, fx->glow_strength * 0.4f);
            FlCxform g = {{0, 0, 0, (int16_t)(cx.mul[3] * a)},
                          {(int16_t)(fx->glow >> 24), (int16_t)((fx->glow >> 16) & 255), (int16_t)((fx->glow >> 8) & 255), 0}};
            static const float dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f}};
            for (int i = 0; i < 8; i++) {
                FlMatrix om = m;
                om.tx += dirs[i][0] * r;
                om.ty += dirs[i][1] * r;
                draw_content(c, &om, &g, level);
            }
        }
        if (fx->cmat >= 0 && cur_cmat < 0) {
            cur_cmat = fx->cmat;
            plat_set_cmat(cur_cmat);
        }
        draw_content(c, &m, &cx, level);
        if (cur_cmat != saved) {
            cur_cmat = saved;
            plat_set_cmat(cur_cmat);
        }
        return;
    }
    draw_content(c, &m, &cx, level);
}

static void draw_content(Clip *c, const FlMatrix *mp, const FlCxform *cxp, int level)
{
    FlMatrix m = *mp;
    FlCxform cx = *cxp;
    switch (c->type) {
    case DO_SHAPE:
        draw_shape_index(g_chars[c->ch].idx, &m, &cx);
        break;
    case DO_MORPH:
        draw_shape_index(morph_state(c), &m, &cx);
        break;
    case DO_TEXT:
        text_draw(c, &m, &cx);
        break;
    case DO_SPRITE:
    case DO_BUTTON:
        draw_kids(c, &m, &cx, level);
        break;
    }
}

void render_clip(Clip *c, const FlMatrix *view)
{
    FlMatrix m = *view;
    /* c's own matrix is applied in draw(); start from its parent's space */
    if (c->parent) {
        FlMatrix g;
        clip_global_matrix(c->parent, &g);
        mat_mul(&g, view, &m);
    }
    draw(c, &m, &CX_IDENT, 0);
}

void render_shape(int ch, const FlMatrix *m, const FlCxform *cx)
{
    if (ch <= 0 || ch >= g_nchars)
        return;
    if (g_chars[ch].kind == CH_SHAPE)
        draw_shape_index(g_chars[ch].idx, m, cx ? cx : &CX_IDENT);
}
