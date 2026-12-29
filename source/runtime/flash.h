/* flash.h: the Flash 8 / AVM1 subset A Koopa's Revenge 2 needs — the movie's
 * data as tools/gen.py emits it, AVM1 values and objects, display objects, and
 * the VM the recompiled scripts call into. */
#ifndef FLASH_H
#define FLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ movie data */

enum { CH_NONE, CH_SHAPE, CH_MORPH, CH_SPRITE, CH_BUTTON, CH_TEXT, CH_SOUND };

typedef struct { float a, b, c, d, tx, ty; } FlMatrix;        /* tx, ty in stage pixels */
typedef struct { int16_t mul[4], add[4]; } FlCxform;           /* Flash 8.8: 256 = 1.0 */
typedef struct { int32_t xmin, xmax, ymin, ymax; } FlRect;     /* twips */

/* clip events (onClipEvent) */
enum {
    EV_LOAD = 1, EV_ENTERFRAME = 2, EV_ROLLOVER = 4, EV_UNLOAD = 8, EV_CONSTRUCT = 16,
    EV_MOUSEDOWN = 32, EV_MOUSEUP = 64, EV_MOUSEMOVE = 128, EV_KEYDOWN = 256, EV_KEYUP = 512,
    EV_PRESS = 1024, EV_RELEASE = 2048, EV_ROLLOUT = 4096, EV_RELEASEOUTSIDE = 8192,
};

typedef struct {
    uint16_t mask;     /* EV_* */
    uint16_t script;   /* index into g_scripts */
} FlEvent;

enum { OP_PLACE = 1, OP_MOVE = 2, OP_REMOVE = 3 };
enum { PF_CHAR = 1, PF_MATRIX = 2, PF_CXFORM = 4, PF_RATIO = 8, PF_NAME = 16, PF_CLIP = 32, PF_FX = 64,
       PF_EVENTS = 128 };

/* One PlaceObject/RemoveObject tag, decoded from g_opstream (op_decode). */
typedef struct {
    uint8_t type, flags;
    uint16_t depth;     /* SWF depth (1..) */
    uint16_t ch;        /* character id */
    uint16_t ratio;
    uint16_t clipdepth; /* SWF depth */
    uint16_t name;      /* string index, 0 = none */
    uint16_t cxform;    /* index into g_cxforms */
    uint8_t fx;         /* index into g_fx */
    uint8_t ev_count;
    uint16_t ev_first;
    FlMatrix m;
} FlOp;

const uint8_t *op_decode(const uint8_t *p, FlOp *op);

typedef struct {
    uint16_t sound;     /* character id */
    uint8_t stop, nomultiple;
    uint16_t loops;
} FlSoundStart;

typedef struct {
    uint32_t op_off;    /* byte offset in g_opstream */
    uint16_t op_count;
    uint16_t act_op;    /* the frame's actions come after this many of its ops */
    uint16_t label;     /* string index, 0 = none */
    uint16_t act_first, act_count;   /* into g_frame_actions */
    uint16_t snd_first, snd_count;   /* into g_sound_starts */
} FlFrame;

typedef struct {
    uint32_t frame_first;
    uint16_t nframes;
} FlSprite;

typedef struct {
    uint8_t states;     /* 1 up, 2 over, 4 down, 8 hit */
    uint16_t ch, depth;
    uint16_t matrix, cxform;
    uint32_t edge_first;    /* hit shapes: outline in g_hit_edges */
    uint16_t edge_count;
} FlButtonRec;

typedef struct {
    uint16_t cond;      /* BUTTON_CONDS bits */
    uint16_t script;
} FlButtonAct;

typedef struct {
    uint16_t rec_first, rec_count;
    uint16_t act_first, act_count;
} FlButton;

enum { FONT_SANS, FONT_SERIF, FONT_MONO };
enum { TF_MULTILINE = 1, TF_WORDWRAP = 2, TF_HTML = 4, TF_BORDER = 8, TF_BOLD = 16 };

typedef struct {
    FlRect bounds;
    uint8_t font, flags, align;
    uint16_t height;    /* twips */
    uint32_t color;     /* 0xRRGGBBAA */
    int16_t leading;    /* twips */
    uint16_t var;       /* string index of the variable name, 0 = none */
    uint16_t text;      /* string index of the initial text (plain) */
} FlText;

typedef struct {
    uint16_t w, h;      /* pixels */
    float ox, oy;       /* shape-space position of pixel (0,0), stage pixels */
    float px;           /* stage pixels per image pixel */
    uint32_t off, len;  /* zlib data in shapes.pak */
    uint8_t in_l, in_t, in_r, in_b;   /* a tile draws only its inner part (pixels) */
} FlImage;

typedef struct {
    FlRect bounds;
    uint16_t img_first, img_count;   /* tiles */
} FlShape;

typedef struct {
    uint16_t ratio;
    uint16_t shape;     /* index into g_shapes (a rendered state) */
} FlMorphState;

typedef struct {
    FlRect bounds;
    uint16_t st_first, st_count;
} FlMorph;

typedef struct {
    uint32_t off, len;  /* in sounds.pak */
    uint32_t rate;
    uint32_t samples;
    uint8_t music;      /* 1: ogg vorbis stream; 0: PCM16 mono */
} FlSound;

typedef struct {
    uint8_t kind;
    uint16_t idx;       /* into the table of its kind */
} FlChar;

typedef struct {
    int16_t x, y, w, h;     /* atlas rect, pixels */
    int16_t left, top;      /* rect offset from the pen on the baseline */
    float adv;
} FlGlyph;

typedef struct {
    uint8_t face, bold;
    uint16_t px;            /* em size in screen pixels */
    uint16_t img;           /* atlas image */
    int16_t ascent, descent;
    uint16_t glyph_first;   /* glyphs for chars 32..126 then 160..255 */
} FlFont;

/* placement effects: PlaceObject3 filters the port can show */
typedef struct {
    uint32_t glow;          /* 0xRRGGBBAA, 0 = none */
    float glow_r;           /* blur radius, stage px */
    float glow_strength;
    int16_t cmat;           /* index into g_cmats, -1 = none */
} FlFx;

typedef struct {
    uint16_t name;          /* linkage name (string index) */
    uint16_t ch;
} FlExport;

/* a DefineFunction / DefineFunction2 */
typedef struct {
    uint16_t script;        /* the body */
    uint16_t name;          /* string index, 0 = anonymous */
    uint8_t df2;
    uint8_t nregs;
    uint16_t flags;         /* DefineFunction2 preload/suppress flags */
    uint16_t param_first;
    uint8_t nparams;
    uint8_t uses_args;
} FlFunc;

typedef struct {
    uint16_t name;
    uint8_t reg;            /* 0: a local variable */
} FlParam;

typedef struct Vm Vm;
typedef void (*FlScript)(Vm *);

extern const FlChar g_chars[];
extern const int g_nchars;
extern const FlMatrix g_matrices[];
extern const float g_abcd[][4];
extern const FlCxform g_cxforms[];
extern const FlEvent g_events[];
extern const uint8_t g_opstream[];
extern const uint32_t g_opstream_len;
extern const FlFrame g_frames[];
extern const uint16_t g_frame_actions[];
extern const FlSoundStart g_sound_starts[];
extern const FlSprite g_sprites[];        /* [0] is the root timeline */
extern const FlButtonRec g_button_recs[];
extern const float g_hit_edges[][4];

extern const FlButtonAct g_button_acts[];
extern const FlButton g_buttons[];
extern const FlText g_texts[];
extern const FlImage g_images[];
extern const int g_nimages;
extern const FlShape g_shapes[];
extern const FlMorphState g_morph_states[];
extern const FlMorph g_morphs[];
extern const FlSound g_sounds[];
extern const FlFont g_fonts[];
extern const int g_nfonts;
extern const FlGlyph g_glyphs[];
extern const char *const g_strings[];
extern const int g_nstrings;
extern const FlScript g_scripts[];
extern const int g_nscripts;
extern const FlFx g_fx[];
extern const float g_cmats[][20];
extern const int g_ncmats;
extern const int g_max_depth;
extern const FlExport g_exports[];
extern const int g_nexports;
extern const FlFunc g_funcs[];
extern const int g_nfuncs;
extern const FlParam g_params[];
extern const float g_stage_w, g_stage_h, g_fps;
extern const uint32_t g_bgcolor;

/* ------------------------------------------------------------------ strings */

/* Interned strings. SWF 7+ names are case-sensitive, so the interned pointer is
 * the identity. Strings made at run time are collected with the objects;
 * str_c() strings (the movie's, and the runtime's own) are permanent. */
typedef struct Str {
    struct Str *next;   /* intern chain */
    uint32_t hash;
    uint32_t len;
    uint8_t perm, mark;
    int16_t bid;        /* builtin name id (B_*), -1 none */
    int8_t pid;         /* display property index, -1 none */
    uint8_t onclip;     /* once a clip variable or a child's instance name: until then a
                         * clip lookup of it cannot find a variable or a child */
    char s[];
} Str;

static inline void str_onclip(struct Str *s) { if (s) s->onclip = 1; }
Str *str_intern(const char *s, size_t len);   /* collectable */
Str *str_c(const char *s);                     /* permanent */
extern Str **g_str;     /* g_strings, interned */

/* ------------------------------------------------------------------ values */

typedef enum { V_UNDEF, V_NULL, V_BOOL, V_NUM, V_STR, V_OBJ, V_CLIP } VType;

typedef struct Obj Obj;
typedef struct Clip Clip;

typedef struct {
    uint8_t t;
    union {
        double n;
        bool b;
        Str *s;
        Obj *o;
        struct { uint16_t idx; uint16_t gen; } c;
    } u;
} Value;

static inline Value v_undef(void) { Value v; v.t = V_UNDEF; v.u.n = 0; return v; }
static inline Value v_null(void) { Value v; v.t = V_NULL; v.u.n = 0; return v; }
static inline Value v_num(double n) { Value v; v.t = V_NUM; v.u.n = n; return v; }
static inline Value v_bool(bool b) { Value v; v.t = V_BOOL; v.u.n = 0; v.u.b = b; return v; }
static inline Value v_str(Str *s) { Value v; v.t = V_STR; v.u.s = s; return v; }
Value v_clip(Clip *c);
Value v_obj(Obj *o);

double to_num_slow(Value v);
static inline double to_num(Value v) { return v.t == V_NUM ? v.u.n : to_num_slow(v); }
Str *to_str(Value v);
bool to_bool(Value v);
int32_t to_int32(Value v);
Clip *to_clip(Value v);   /* NULL unless a live clip */
bool abstract_eq(Value a, Value b);
bool strict_eq(Value a, Value b);
Value abstract_less(Value a, Value b);   /* bool or undefined */
Str *num_to_str(double n);
Str *str_cat(Str *a, Str *b);

/* ------------------------------------------------------------------ objects */

typedef struct {
    Str *name;
    Value v;
} Prop;

typedef struct {
    Prop *p;
    int n, cap;
    int32_t *ht;        /* hash index once a table grows */
    int htcap;
} Props;

Value *props_get(Props *ps, Str *name);
void props_set(Props *ps, Str *name, Value v);
bool props_del(Props *ps, Str *name);
void props_clear(Props *ps);

enum {
    OBJ_PLAIN, OBJ_ARRAY, OBJ_FUNC, OBJ_NATIVE, OBJ_ACT, OBJ_KEY, OBJ_MOUSE, OBJ_SO_CLASS,
    OBJ_SO, OBJ_MATH, OBJ_COLOR, OBJ_BOXED, OBJ_STAGE, OBJ_GLOBAL, OBJ_NGAPI, OBJ_SYSTEM,
};

struct Obj {
    uint8_t kind;
    uint8_t mark;
    uint8_t perm;
    Obj *gc_next;
    Obj *proto;         /* __proto__ */
    Props props;
    union {
        struct { Value *v; int n, cap; } arr;
        struct { uint16_t fi; uint16_t base_idx, base_gen; Obj *scope; } fn;
        struct { int16_t id; } nat;                 /* builtin id (B_*) */
        struct { Obj *parent; } act;                /* a function activation's locals */
        Str *so_name;
        struct { uint16_t idx, gen; } clip;         /* Color's target */
        Value boxed;
    } u;
};

Obj *obj_new(int kind);
Obj *arr_new(int n);
void arr_push(Obj *a, Value v);
Value obj_get(Obj *o, Str *name);
void obj_set(Obj *o, Str *name, Value v);
void gc_collect(void);
void gc_maybe(void);
extern bool g_gc_locked;    /* scripts are running: no collection */

/* ------------------------------------------------------------------ display */

enum { DO_SPRITE, DO_SHAPE, DO_MORPH, DO_BUTTON, DO_TEXT };

/* depths are Flash's internal ones: timeline depth d is d - 16384 (negative);
 * clips made by scripts live at 0 and above */
#define TIMELINE_DEPTH(d) ((int32_t)(d) - 16384)

enum { CF_DYNAMIC = 1, CF_DETACHED = 2 };

struct Clip {
    /* Laid out for the 3DS's 32-byte cache lines: what every tick's walks over
     * all clips read (the execution list, the frame advance, the renderer) is
     * in the first two lines; the cold rest after. The size is what it was
     * before the reordering, so savestates are unchanged. */
    uint8_t type;       /* DO_* */
    bool alive;
    bool visible;
    bool loaded;        /* load event dispatched */
    bool playing;
    uint8_t fx;
    uint8_t cflags;     /* CF_* */
    uint8_t bstate;     /* buttons: 0 up, 1 over, 2 down */
    uint16_t gen;       /* pool generation, for Value references */
    uint16_t idx;
    uint16_t ch;        /* character id (0 = root) */
    uint16_t ev_mask;   /* events it has */
    Clip **kids;        /* sorted by depth */
    int nkids;
    uint32_t exec_order;
    uint32_t born;      /* tick it was made in: it starts advancing on the next */
    /* line 2 */
    int frame;          /* 1-based current frame */
    int nframes;
    Props vars;
    Clip *parent;
    /* line 3 */
    FlMatrix m;
    FlCxform cx;
    /* cold */
    const FlSprite *spr;
    Str *name;
    int32_t depth;
    int capkids;
    uint16_t clipdepth; /* SWF depth this mask reaches, 0 = not a mask */
    uint16_t ratio;
    uint16_t place_frame;   /* the parent frame whose PlaceObject made it */
    uint16_t ev_first, ev_count;
    bool script_moved;  /* _x etc. set by a script: the timeline no longer moves it */
    bool have_cached;
    /* text */
    Str *text;
    Clip *grave_next;   /* removed clips wait here until the tick ends */
    double xscale, yscale, rotation;   /* cached, as Flash keeps them */
    double skew;                       /* the y axis's own angle (Flash's yrotation): a mirror lives here */
    uint8_t keep_size_[8];  /* the 3DS size stays 176 (savestates check it) */
};

Clip *clip_new(int type, int ch, Clip *parent);
void clip_free(Clip *c);
void clip_remove(Clip *c);        /* take it off the display list (freed at the end of the tick) */
void clip_reap(void);             /* free the removed clips */
Clip *clip_child_by_name(Clip *c, Str *name);
void clip_rename(Clip *c, Str *name);
extern bool g_sprite_made;
extern int g_nbuttons;
/* the live buttons (g_nbuttons of them), in no order */
extern bool g_exec_dirty;     /* player.c rebuilds its execution list from the tree */
void player_note_insert(Clip *c);   /* a sprite or button was put in the tree */
extern Clip **g_live_buttons;
void buttons_rebuild(void);
/* sprites' boxes for the renderer (clip.c) */
void clip_bounds_stale(Clip *c);
void clip_bounds_reset(void);
int clip_sub_bounds(Clip *c, float out[4]);
void clip_name_index_reset(void);
Clip *clip_child_at(Clip *c, int32_t depth);
void clip_goto(Clip *c, int frame, bool play);
void clip_goto_first(Clip *c);
void clip_advance(Clip *c);
void clip_button_state(Clip *c, int state);
bool button_hit_point(Clip *c, const FlMatrix *m, float x, float y);
bool button_hit_bounds(Clip *c, const FlMatrix *m, float *x0, float *y0, float *x1, float *y1);
const FlRect *clip_shape_rect(Clip *c);
int clip_find_label(Clip *c, Str *label);   /* 0 = none */
bool clip_hittest(Clip *a, Clip *b);
bool clip_world_bounds(Clip *c, float b[4]);
void clip_skew_from_matrix(Clip *c);
bool clip_hittest_point(Clip *c, float x, float y, bool shape);
void clip_global_matrix(Clip *c, FlMatrix *out);
bool clip_bounds(Clip *c, const FlMatrix *m, float *x0, float *y0, float *x1, float *y1);
void clip_get_prop(Clip *c, int prop, Value *out);
void clip_set_prop(Clip *c, int prop, Value v);
int clip_prop_index(Str *name);    /* -1 if not a property */
Str *clip_target_path(Clip *c);    /* slash syntax, "/a/b" */
Str *clip_dot_path(Clip *c);       /* "_level0.a.b" */
Clip *clip_attach(Clip *p, Str *linkage, Str *name, int32_t depth, Obj *init);
void clip_swap_depths(Clip *c, int32_t depth);
int32_t clip_next_depth(Clip *c);
Clip *clip_duplicate(Clip *c, Str *name, int32_t depth, Obj *init);
Clip *clip_create_empty(Clip *p, Str *name, int32_t depth);

void mat_mul(const FlMatrix *a, const FlMatrix *b, FlMatrix *out);   /* out = a then b */
void mat_apply(const FlMatrix *m, float x, float y, float *ox, float *oy);
bool mat_invert(const FlMatrix *m, FlMatrix *out);
void cx_mul(const FlCxform *a, const FlCxform *b, FlCxform *out);
extern const FlCxform CX_IDENT;
extern const FlMatrix M_IDENT;
extern const FlSprite g_empty_sprite;   /* createEmptyMovieClip's */

/* ------------------------------------------------------------------ player */

#define POOL_N 16384

typedef struct {
    Clip *root;
    Clip *pool[POOL_N];
    uint16_t gens[POOL_N];
    int pool_hint;
    uint32_t exec_counter;
    uint32_t frame_counter;
    bool keys[256];
    int last_key;
    float mouse_x, mouse_y;      /* stage coordinates */
    bool mouse_down, mouse_shown;
    Obj *global;                 /* _global: the builtin classes and functions */
    Obj *global_key, *global_mouse, *global_so, *global_math, *global_stage, *global_ng;
    Obj *shared[8];
    int nshared;
    unsigned rng;
    uint32_t ms;                 /* getTimer() */
} Player;

extern Player P;

void player_init(void);
void player_tick(void);
void player_queue_script(Clip *c, int script);
void player_queue_call(Clip *c, Value fn);
void player_run_queue(void);
void player_clip_made(Clip *c);   /* queues a new sprite's construct and load events */
void player_state_reset(void);    /* forget input and queue state (a state was loaded) */
void player_gc_roots(void (*mark)(Value));

/* savestates (state.c), between ticks. extra0/1 carry the platform's own state
 * (the 3DS: which music plays). */
bool state_save(const char *name, int32_t extra0, int32_t extra1);
bool state_load(const char *name, int32_t *extra0, int32_t *extra1);
/* why the last state_load failed, for the player */
extern const char *g_state_error;
void player_mouse(float x, float y, bool down);
void player_stop_sounds(void);
Clip *player_pick(void);
Obj *so_get(Str *name);
void so_flush(Obj *so);

/* the port's hooks into the game's Newgrounds API calls (medals) */
void port_ng_call(Str *method, int nargs, const Value *args);

/* ------------------------------------------------------------------ VM */

#define VM_STACK 48

struct Vm {
    Value thisv;
    Clip *target;       /* current target (tellTarget changes it) */
    Clip *orig;         /* the base clip: the timeline the code belongs to */
    Obj *act;           /* this call's local variables (made when needed) */
    Obj *scope;         /* the enclosing activations, for closures */
    const FlFunc *fn;   /* NULL for timeline code */
    const Value *args;
    int nargs;
    Value ret;
    int sp;
    Value stack[VM_STACK];
    Value regs[8];
};

void vm_run(int script, Clip *self);
Value vm_call(Value fn, Value thisv, int nargs, const Value *args);
Value vm_call_method(Value obj, Str *name, int nargs, const Value *args);
/* native stand-ins for scripts, and what they need (vm.c) */
void vm_set_native(int script, FlScript f);
Value vm_get_var(Vm *vm, Str *name);
Value vm_get_mem(Value o, Str *name);
int *vm_call_depth(void);   /* vm_call's nesting count */
void vm_set_var(Vm *vm, Str *name, Value v);
void vm_set_mem(Value o, Str *name, Value v);
Value vm_less(Value a, Value b);
bool vm_eq(Value a, Value b);
Value vm_add2(Value a, Value b);
Value vm_method(Value o, Str *name, int n, const Value *a);

void vm_push_num(Vm *vm, double n);
void vm_push_str(Vm *vm, int s);
void vm_push_bool(Vm *vm, bool b);
void vm_push_undef(Vm *vm);
void vm_push_null(Vm *vm);
void vm_push_reg(Vm *vm, int r);
void vm_store_reg(Vm *vm, int r);
bool vm_pop_bool(Vm *vm);

void vm_GetVariable(Vm *vm);
void vm_SetVariable(Vm *vm);
void vm_GetMember(Vm *vm);
void vm_getvar_s(Vm *vm, int s);
void vm_getmem_s(Vm *vm, int s);
void vm_getmem_rs(Vm *vm, int r, int s);
void vm_callmethod_s(Vm *vm, int s);
void vm_callfunc_s(Vm *vm, int s);
/* more fused sequences (tools/gen.py peephole) */
void vm_callmethod_ngs(Vm *vm, int n, int a, int s);
void vm_callfunc_ns(Vm *vm, int n, int s);
bool vm_callmethod_ngs_p(Vm *vm, int n, int a, int s);
bool vm_callmethod_s_p(Vm *vm, int s);
void vm_getvm_ss(Vm *vm, int a, int b);
void vm_getmem_ss(Vm *vm, int a, int b);
bool vm_and_b(Vm *vm);
bool vm_or_b(Vm *vm);
bool vm_Less2_b(Vm *vm);
bool vm_Greater_b(Vm *vm);
bool vm_Equals2_b(Vm *vm);
bool vm_StrictEquals_b(Vm *vm);
void vm_Less2_n(Vm *vm, double k);
void vm_Greater_n(Vm *vm, double k);
void vm_Equals2_n(Vm *vm, double k);
void vm_StrictEquals_n(Vm *vm, double k);
bool vm_Less2_nb(Vm *vm, double k);
bool vm_Greater_nb(Vm *vm, double k);
bool vm_Equals2_nb(Vm *vm, double k);
bool vm_StrictEquals_nb(Vm *vm, double k);
void vm_Add2_n(Vm *vm, double k);
void vm_Subtract_n(Vm *vm, double k);
void vm_Multiply_n(Vm *vm, double k);
void vm_SetMember(Vm *vm);
void vm_CallMethod(Vm *vm);
void vm_CallFunction(Vm *vm);
void vm_GetProperty(Vm *vm);
void vm_SetProperty(Vm *vm);
void vm_Pop(Vm *vm);
void vm_Trace(Vm *vm);
void vm_Not(Vm *vm);
void vm_Equals2(Vm *vm);
void vm_Less2(Vm *vm);
void vm_Greater(Vm *vm);
void vm_Add2(Vm *vm);
void vm_Subtract(Vm *vm);
void vm_Multiply(Vm *vm);
void vm_Divide(Vm *vm);
void vm_Modulo(Vm *vm);
void vm_Increment(Vm *vm);
void vm_Decrement(Vm *vm);
void vm_ToInteger(Vm *vm);
void vm_RandomNumber(Vm *vm);
void vm_StopSounds(Vm *vm);
void vm_Play(Vm *vm);
void vm_Stop(Vm *vm);
void vm_NextFrame(Vm *vm);
void vm_PrevFrame(Vm *vm);
void vm_GotoFrame(Vm *vm, int frame);
void vm_GoToLabel(Vm *vm, int label);
void vm_GotoFrame2(Vm *vm, bool play, int bias);
void vm_SetTarget(Vm *vm, int path);
void vm_SetTarget2(Vm *vm);
void vm_GetURL(Vm *vm, int url, int target);
void vm_unimpl(Vm *vm, const char *what);
void vm_DefineFunction(Vm *vm, int fi);
void vm_Return(Vm *vm);
void vm_PushDuplicate(Vm *vm);
void vm_StackSwap(Vm *vm);
void vm_NewObject(Vm *vm);
void vm_NewMethod(Vm *vm);
void vm_InitObject(Vm *vm);
void vm_InitArray(Vm *vm);
void vm_StrictEquals(Vm *vm);
void vm_CastOp(Vm *vm);
void vm_InstanceOf(Vm *vm);
void vm_TypeOf(Vm *vm);
void vm_ToNumber(Vm *vm);
void vm_ToString(Vm *vm);
void vm_GetTime(Vm *vm);
void vm_Enumerate(Vm *vm);
void vm_Enumerate2(Vm *vm);
void vm_Delete(Vm *vm);
void vm_Delete2(Vm *vm);
void vm_DefineLocal(Vm *vm);
void vm_DefineLocal2(Vm *vm);
void vm_BitAnd(Vm *vm);
void vm_BitOr(Vm *vm);
void vm_BitXor(Vm *vm);
void vm_BitLShift(Vm *vm);
void vm_BitRShift(Vm *vm);
void vm_BitURShift(Vm *vm);
void vm_StringAdd(Vm *vm);
void vm_StringEquals(Vm *vm);
void vm_StringLess(Vm *vm);
void vm_StringGreater(Vm *vm);
void vm_StringLength(Vm *vm);
void vm_StringExtract(Vm *vm);
void vm_MBStringLength(Vm *vm);
void vm_MBStringExtract(Vm *vm);
void vm_CharToAscii(Vm *vm);
void vm_AsciiToChar(Vm *vm);
void vm_MBCharToAscii(Vm *vm);
void vm_MBAsciiToChar(Vm *vm);
void vm_Or(Vm *vm);
void vm_And(Vm *vm);
void vm_Extends(Vm *vm);
void vm_ImplementsOp(Vm *vm);
void vm_Throw(Vm *vm);
void vm_TargetPath(Vm *vm);
void vm_CloneSprite(Vm *vm);
void vm_RemoveSprite(Vm *vm);
void vm_StartDrag(Vm *vm);
void vm_EndDrag(Vm *vm);
void vm_GetURL2(Vm *vm);
void vm_Call(Vm *vm);
void vm_ToggleQuality(Vm *vm);

/* builtins.c: the classes and functions the movie uses */
void builtins_init(void);
Value builtin_call(int id, Value thisv, int nargs, const Value *args, bool *handled);
Value builtin_get(Value obj, Str *name, bool *found);   /* constants and methods as values */
Value builtin_construct(Str *cls, int nargs, const Value *args, bool *handled);
Value clip_method(Clip *c, int id, int nargs, const Value *args, bool *handled);
bool builtin_instanceof(Value v, Value ctor);
Value native_fn(int id);

/* ------------------------------------------------------------------ platform hooks */

void plat_log(const char *fmt, ...);
void plat_sound_start(int ch, const FlSoundStart *st);
void plat_sound_stop_all(void);
extern bool g_state_any_build;
bool plat_save_read(const char *name, char *buf, size_t cap, size_t *len);
size_t plat_save_size(const char *name);
void plat_save_write(const char *name, const char *buf, size_t len);
uint32_t plat_ms(void);


/* The generated scripts call these simplest ops hundreds of thousands of
 * times (vm_push_str alone ~100k sites). Inlining them there was tried and is
 * off: scripts.c grew by 8 MB and the 3DS ran the airship's ticks ~20% slower
 * (its instruction cache), so the calls stay calls. KOOPA_VM_INLINE turns it on. */
#if defined(KOOPA_VM_INLINE) && !defined(VM_IMPL)
static inline void vmi_push(Vm *vm, Value v)
{
    if (vm->sp < VM_STACK)
        vm->stack[vm->sp++] = v;
}
static inline Value vmi_pop(Vm *vm)
{
    if (vm->sp == 0)
        return v_undef();
    return vm->stack[--vm->sp];
}
static inline bool vmi_truth(Value v)
{
    if (v.t == V_BOOL)
        return v.u.b;
    return to_bool(v);
}
#define vm_push_num(vm, n) vmi_push((vm), v_num(n))
#define vm_push_str(vm, s) vmi_push((vm), v_str(g_str[(s)]))
#define vm_push_bool(vm, b) vmi_push((vm), v_bool(b))
#define vm_push_undef(vm) vmi_push((vm), v_undef())
#define vm_push_null(vm) vmi_push((vm), v_null())
#define vm_push_reg(vm, r) vmi_push((vm), (r) < 8 ? (vm)->regs[(r)] : v_undef())
#define vm_pop_bool(vm) vmi_truth(vmi_pop(vm))
#define vm_Pop(vm) ((void)vmi_pop(vm))
#define vm_Not(vm) vmi_push((vm), v_bool(!vmi_truth(vmi_pop(vm))))
#define vm_PushDuplicate(vm) vmi_push((vm), (vm)->sp ? (vm)->stack[(vm)->sp - 1] : v_undef())
#endif

#endif
