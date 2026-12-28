/* port.h: what the 3DS port adds around the movie — the top screen's view,
 * game state for the bottom screen, saves, and menu navigation. Shared by the
 * 3DS build and the Mac host build. */
#ifndef PORT_H
#define PORT_H

#include <stdio.h>

#include "../runtime/flash.h"

#define TOP_W 400
#define TOP_H 240
#define VIEW_SCALE 0.6f

typedef struct {
    FlMatrix view;          /* stage -> top screen pixels */
    bool widescreen;        /* in a level: show the level beyond the stage's sides */
    float clip_x0, clip_y0, clip_x1, clip_y1;   /* otherwise: the stage on screen */
} PortView;

typedef enum { SCENE_MENU, SCENE_LEVEL } Scene;

typedef struct {
    Scene scene;
    int root_frame;
    const char *label;      /* nearest root label at or before the frame */
    const char *level_name; /* "Baby Steps", or "" */
    const char *world;      /* "World 1-1", or "" */
    int lives, coins, starcoins;
    int koopalings;         /* rescued, of 7 */
    int nbuttons;           /* the movie's buttons on screen (in a level: a dialog is up) */
    bool paused;            /* the game's own pause (P) is up */
} GameState;

/* the levels, in the game's order: label, "World n-m", name */
typedef struct {
    const char *label, *world, *name;
} PortLevel;
extern const PortLevel port_levels[];
extern const int port_nlevels;
/* the level's progress flags as the game keeps them (_root.w1l1 = 10000ab:
 * a = a normal exit, b = the secret one); -1 for the hub */
int port_level_flags(int i);
bool port_level_open(int i);    /* beaten, or the hub: the level list may jump there */

void port_init(void);
/* hand-written stand-ins for the hottest scripts (fast_scripts.c) */
void fast_scripts_init(void);
void port_top_view(PortView *pv);
void port_set_top_filter(bool on);
void port_state(GameState *gs);
void port_debug_dump(FILE *f);
/* The movie's buttons on the stage (centres, stage px); returns how many. */
int port_buttons(float *xy, int max);
/* Moves (x, y) to the nearest button in a direction: 0 left, 1 right, 2 up, 3 down. */
void port_snap(int dir, float *x, float *y);

/* Widescreen extras drawn before the movie (top screen). */
void port_draw_under(void);
bool port_room_edges(const PortView *pv, float *sx0, float *sx1);
/* Jump to a root label (a level, the map), leaving the current level properly. */
bool port_goto_label(const char *label);
void port_frame(void);   /* once a frame, before the ticks: finishes a port_goto_label */

/* the Newgrounds medals, kept by the port */
#define PORT_NMEDALS 20
extern const char *const port_medal_names[PORT_NMEDALS];
bool port_medal(int i);
int port_medal_count(void);
int port_medal_recent(void);   /* -1 none */

#endif
