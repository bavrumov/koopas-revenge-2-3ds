/* render.h: what the runtime's renderer and text layout need from a platform. */
#ifndef RENDER_H
#define RENDER_H

#include "flash.h"

/* Draws the part (u0,v0)-(u1,v1) (pixels) of image `img`; m maps image pixels to
 * stage pixels. Images are premultiplied RGBA. */
void plat_draw_image(int img, float u0, float v0, float u1, float v1, const FlMatrix *m, const FlCxform *cx);

/* Masks: between begin and end, draws only mark the mask; the content drawn until
 * pop is clipped to it. Masks may nest. */
void plat_mask_begin(void);
void plat_mask_end(void);
void plat_mask_pop(void);
bool plat_in_mask(void);

/* A colour matrix (g_cmats index, -1 none) for the images drawn from now on. */
void plat_set_cmat(int cmat);
/* Skip shapes entirely outside this rectangle (screen pixels, after the view). */
void render_set_cull(bool on, float x0, float y0, float x1, float y1);

/* Return false to skip a clip (and its children). */
typedef bool (*RenderFilter)(void *ctx, Clip *c);
void render_set_filter(RenderFilter f, void *ctx);
/* Draw one clip with an extra matrix after its own (in its parent's space),
 * in its usual place among the others; NULL for none. Cleared by
 * render_set_filter(NULL, ...), as a top-screen pass ends. */
void render_set_stretch(Clip *c, const FlMatrix *m);
/* Widescreen: the stage x range in view (stage px). Rows of copies in sprites
 * moved by scripts that span the stage go on to it (see render.c). Cleared
 * with the stretch. */
void render_set_widen(bool on, float x0, float x1);
void render_clip(Clip *c, const FlMatrix *view);
/* A shape character on its own (icons for the bottom screen). */
void render_shape(int ch, const FlMatrix *m, const FlCxform *cx);

void text_draw(Clip *c, const FlMatrix *m, const FlCxform *cx);
Str *text_value(Clip *c);
/* Plain text drawing with the movie's fonts, for the 3DS's own screens. */
float text_line(int face, bool bold, float px, float x, float y, uint32_t rgba, const char *s, const FlMatrix *view);
float text_width(int face, bool bold, float px, const char *s);

#endif
