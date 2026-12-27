/* main.c: A Koopa's Revenge 2 on the 3DS.
 *
 * The movie runs at its own 30 frames a second on the top screen; when a frame
 * takes too long the next tick runs without drawing, so the game keeps its
 * speed. Buttons map to the keys the game reads (its "Type 1" controls:
 * arrows, S jump, A attack, F item box, P pause); its menus take the keys too,
 * and the touch screen and a cursor work for the mouse ones. The bottom screen
 * is the port's own: a touch copy of the menus, the game's status in levels,
 * the pause menu, level select, medals, savestates. */
#include <3ds.h>
#include <malloc.h>
#include <math.h>
#include <unistd.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../include/stb_image_write.h"

#include "audio.h"
#include "bottom.h"
#include "gpu.h"
#include "../game/port.h"
#include "../runtime/flash.h"
#include "../runtime/pak.h"
#include "../runtime/render.h"

#define SAVE_DIR "sdmc:/3ds/koopas_revenge_2_3ds"

static FILE *log_file;

/* the scripts' times from vm.c's sampling (one frame in eight), per frame:
 * the top ten, in the log every 300 frames */
static unsigned sprof_frames;
static void sprof_report(void)
{
    extern uint32_t *g_sprof_t, *g_sprof_n;
    if (!g_sprof_t || !sprof_frames)
        return;
    char buf[512];
    int len = 0;
    double k = sprof_frames * (double)CPU_TICKS_PER_MSEC;
    double total = 0;
    for (int i = 0; i <= g_nscripts; i++)
        total += g_sprof_t[i];
    len += snprintf(buf + len, sizeof buf - len, "scripts by time, ms a frame (all %.1f):", total / k);
    for (int r = 0; r < 10; r++) {
        int best = -1;
        for (int i = 0; i <= g_nscripts; i++)
            if (g_sprof_t[i] && (best < 0 || g_sprof_t[i] > g_sprof_t[best]))
                best = i;
        if (best < 0)
            break;
        if (best == g_nscripts)
            len += snprintf(buf + len, sizeof buf - len, " fn %.2f x%u", g_sprof_t[best] / k, (unsigned)(g_sprof_n[best] / sprof_frames));
        else
            len += snprintf(buf + len, sizeof buf - len, " s%d %.2f x%u", best, g_sprof_t[best] / k, (unsigned)(g_sprof_n[best] / sprof_frames));
        g_sprof_t[best] = 0;
        if (len >= (int)sizeof buf - 40)
            break;
    }
    plat_log("%s", buf);
    memset(g_sprof_t, 0, sizeof *g_sprof_t * (g_nscripts + 1));
    memset(g_sprof_n, 0, sizeof *g_sprof_n * (g_nscripts + 1));
    sprof_frames = 0;
}

void plat_log(const char *fmt, ...)
{
    if (!log_file)
        return;
    va_list ap;
    va_start(ap, fmt);
    fprintf(log_file, "[%lu] ", (unsigned long)P.frame_counter);
    vfprintf(log_file, fmt, ap);
    fputc('\n', log_file);
    fflush(log_file);
    va_end(ap);
}

/* the size of a saved file, 0 if there is none */
size_t plat_save_size(const char *name)
{
    char p[256];
    snprintf(p, sizeof p, SAVE_DIR "/%s", name);
    FILE *f = fopen(p, "rb");
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n > 0 ? (size_t)n : 0;
}

bool plat_save_read(const char *name, char *buf, size_t cap, size_t *len)
{
    char p[256];
    snprintf(p, sizeof p, SAVE_DIR "/%s", name);
    FILE *f = fopen(p, "rb");
    if (!f)
        return false;
    *len = fread(buf, 1, cap, f);
    fclose(f);
    return true;
}

/* Writes go through the FS service: the file gets its final size first and the
 * data in one write. Through stdio, the 139 KB of a savestate took 2 s on an
 * Old 3DS, the file growing piece by piece. A .tmp is renamed over the old file. */
static bool fs_write(const char *path, const char *buf, size_t len)
{
    FS_Archive sd;
    if (R_FAILED(FSUSER_OpenArchive(&sd, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""))))
        return false;
    Handle h;
    bool ok = false;
    FSUSER_DeleteFile(sd, fsMakePath(PATH_ASCII, path));
    if (R_SUCCEEDED(FSUSER_OpenFile(&h, sd, fsMakePath(PATH_ASCII, path), FS_OPEN_WRITE | FS_OPEN_CREATE, 0))) {
        u32 written = 0;
        ok = R_SUCCEEDED(FSFILE_SetSize(h, len)) &&
             R_SUCCEEDED(FSFILE_Write(h, &written, 0, buf, (u32)len, FS_WRITE_FLUSH)) && written == len;
        FSFILE_Close(h);
    }
    FSUSER_CloseArchive(sd);
    return ok;
}

void plat_save_write(const char *name, const char *buf, size_t len)
{
    /* SAVE_DIR without its "sdmc:" device prefix, for the FS service */
    const char *dir = strchr(SAVE_DIR, ':') ? strchr(SAVE_DIR, ':') + 1 : SAVE_DIR;
    char p[256], tmp[260], sp[256];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    snprintf(sp, sizeof sp, SAVE_DIR "/%s", name);
    u64 t0 = svcGetSystemTick();
    if (!fs_write(tmp, buf, len)) {
        plat_log("could not write %s", name);
        return;
    }
    char stmp[264];
    snprintf(stmp, sizeof stmp, "%s.tmp", sp);
    remove(sp);
    rename(stmp, sp);
    if (len > 16384)
        plat_log("wrote %s: %u KB in %u ms", name, (unsigned)(len >> 10),
                 (unsigned)((svcGetSystemTick() - t0) / CPU_TICKS_PER_MSEC));
}

/* ------------------------------------------------------------------ screenshots */

/* Both screens as PNGs in the save folder (Y while paused), to check the port
 * without a camera. The framebuffers are BGR, stored column by column from the
 * bottom of each column. */
static void screenshot(void)
{
    static int n;
    const gfxScreen_t scr[2] = {GFX_TOP, GFX_BOTTOM};
    const char *name[2] = {"top", "bottom"};
    for (int s = 0; s < 2; s++) {
        u16 fw, fh;
        u8 *fb = gfxGetFramebuffer(scr[s], GFX_LEFT, &fw, &fh);   /* fw = 240, fh = width */
        int w = fh, h = fw;
        u8 *rgb = malloc((size_t)w * h * 3);
        if (!rgb)
            return;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const u8 *p = fb + ((size_t)x * h + (h - 1 - y)) * 3;
                u8 *o = rgb + ((size_t)y * w + x) * 3;
                o[0] = p[2];
                o[1] = p[1];
                o[2] = p[0];
            }
        char path[128];
        snprintf(path, sizeof path, SAVE_DIR "/shot_%02d_%s.png", n, name[s]);
        stbi_write_png(path, w, h, 3, rgb, w * 3);
        free(rgb);
    }
    plat_log("screenshot %d", n);
    n++;
}

/* ------------------------------------------------------------------ input */

static float cur_x = -1000, cur_y = -1000;  /* the mouse, stage coordinates: off the stage until touched */
static bool touch_was;
static bool was_paused, input_gate;   /* see the main loop */

/* The game's control schemes (its Controls screen cycles them): which keys
 * move, jump, attack and use the item box. The buttons stay the same whatever
 * scheme is picked: they press that scheme's keys. */
typedef struct {
    bool wasd;
    uint8_t jump, attack, spare;
} Scheme;
static const Scheme schemes[8] = {
    {false, 83, 65, 70},   /* (unset: as 1) */
    {false, 83, 65, 70},   /* 1: arrows, S jump, A attack, F item */
    {false, 65, 83, 70},   /* 2: arrows, A jump, S attack */
    {true, 37, 40, 16},    /* 3: WASD, Left jump, Down attack, Shift item */
    {true, 40, 37, 16},    /* 4: WASD, Down jump, Left attack */
    {true, 75, 76, 72},    /* 5: WASD, K jump, L attack, H item */
    {true, 76, 75, 72},    /* 6: WASD, L jump, K attack */
    {false, 32, 17, 16},   /* 7: arrows, Space jump, Ctrl attack, Shift item */
};

static void map_keys(u32 held)
{
    memset(P.keys, 0, sizeof P.keys);
    Value *cs = props_get(&P.root->vars, str_c("controlstyle"));
    int style = cs ? (int)to_num(*cs) : 1;
    const Scheme *sc = &schemes[style >= 1 && style <= 7 ? style : 1];
    bool left = (held & (KEY_DLEFT | KEY_CPAD_LEFT)) != 0, right = (held & (KEY_DRIGHT | KEY_CPAD_RIGHT)) != 0;
    bool up = (held & (KEY_DUP | KEY_CPAD_UP)) != 0, down = (held & (KEY_DDOWN | KEY_CPAD_DOWN)) != 0;
    bool jump = (held & (KEY_A | KEY_B)) != 0;
    bool attack = (held & (KEY_X | KEY_Y)) != 0;
    bool spare = (held & (KEY_L | KEY_R | KEY_ZL | KEY_ZR)) != 0;
    P.keys[13] = jump;      /* Enter: the name entry, and the few places that read it */
    if (sc->wasd) {
        P.keys[65] = left;
        P.keys[68] = right;
        P.keys[87] = up;
        P.keys[83] = down;
    } else {
        P.keys[37] = left;
        P.keys[39] = right;
        P.keys[38] = up;
        P.keys[40] = down;
    }
    P.keys[sc->jump] |= jump;
    P.keys[sc->attack] |= attack;
    P.keys[sc->spare] |= spare;
    P.keys[80] = (held & KEY_SELECT) != 0;           /* P: the game's pause menu */
    /* the original's X + Y cheat (lives): L + R + SELECT together, so it
     * can't fire by accident */
    const u32 cheat = KEY_L | KEY_R | KEY_SELECT;
    if ((held & cheat) == cheat) {
        P.keys[88] = P.keys[89] = true;
        P.keys[80] = P.keys[sc->spare] = false;
    }
}

/* ------------------------------------------------------------------ main */

/* the interpreter recurses (scripts calling functions calling scripts) */
u32 __stacksize__ = 512 * 1024;

/* the log's averages (main loop) */
static u64 sum[7], walk_t;
static unsigned nsum, nt_sum;

int main(void)
{
    osSetSpeedupEnable(true);
    gfxInitDefault();
    romfsInit();
    mkdir("sdmc:/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    /* keep the previous run's log: reopening the game must not lose it */
    remove(SAVE_DIR "/log.prev.txt");
    rename(SAVE_DIR "/log.txt", SAVE_DIR "/log.prev.txt");
    log_file = fopen(SAVE_DIR "/log.txt", "w");
    plat_log("A Koopa's Revenge 2 3DS " APP_VERSION " (" BUILD_COMMIT ")");
    {
        bool n3ds = false;
        APT_CheckNew3DS(&n3ds);
        plat_log("%s 3DS", n3ds ? "New" : "Old");
    }
    gpu_init();
    if (!pak_open("romfs:")) {
        consoleInit(GFX_BOTTOM, NULL);
        printf("romfs:/shapes.pak is missing\n");
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START)
                break;
            gspWaitForVBlank();
        }
        return 0;
    }
    bool snd = audio_init();
    plat_log("sound %s", snd ? "on" : "off (no /3ds/dspfirm.cdc?)");
    hidScanInput();
    if (hidKeysHeld() & KEY_L)
        gpu_bench();
    player_init();
    port_init();
    bottom_init();

    const u64 tick_len = SYSCLOCK_ARM11 / 30;      /* the movie's 30 fps */
    u64 next_tick = svcGetSystemTick();
    u64 fps_t0 = svcGetSystemTick();
    unsigned cpu_ms = 0, fps_ticks = 0;
    u64 last_frame_t = 0, audio_t = 0;
    float fps = 0;
    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown(), held = hidKeysHeld(), up = hidKeysUp();
        (void)up;
        if ((held & (KEY_L | KEY_R | KEY_START)) == (KEY_L | KEY_R | KEY_START))
            break;
        if (bottom_paused() && (down & KEY_Y))
            screenshot();
        u64 ta0 = svcGetSystemTick();
        audio_update();
        u64 now0 = svcGetSystemTick();
        audio_t += now0 - ta0;
        if (now0 < next_tick) {
            /* not yet time for the next movie frame */
            bottom_input_only(down, held);
            gspWaitForVBlank();
            continue;
        }
        /* One movie frame each time, as Flash Player plays: when frames run
         * long the game slows a little instead of catching up. Catching up
         * (two ticks after a fast frame) made 66 ms frames in busy parts of
         * the levels, the stutter that pulled the counter to 20-26 fps. */
        int ticks = 1;
        (void)last_frame_t;
        next_tick += tick_len;
        if (now0 > next_tick)
            next_tick = now0;
        u64 t0 = svcGetSystemTick();
        unsigned script_ms = 0;
        u64 script_t = 0;

        GameState gs;
        port_state(&gs);
        /* playing: buttons are the game's keys. Its menus take them too; the
         * cursor is for the mouse ones and the touch screen */
        BottomAction act = bottom_update(down, held, &gs);
        if (act == BA_QUIT)
            break;
        /* The press or touch that closed the pause menu is still down on
         * the next frame: the game would take it (A on the map starts the
         * level under the cursor, a touch scrolls it). After the menu
         * closes, the game gets no buttons and no touch until all are let
         * go (the circle pad's position aside). */
        bool paused_now = bottom_paused();
        if (was_paused && !paused_now)
            input_gate = true;
        was_paused = paused_now;
        if (input_gate && !(held & ~(u32)(KEY_CPAD_RIGHT | KEY_CPAD_LEFT | KEY_CPAD_UP | KEY_CPAD_DOWN |
                                          KEY_CSTICK_RIGHT | KEY_CSTICK_LEFT | KEY_CSTICK_UP | KEY_CSTICK_DOWN)))
            input_gate = false;
        if (!paused_now) {
            const u32 held_g = input_gate ? 0 : held;
            map_keys(held_g);
            /* the mouse: the bottom screen's copy of the menus. The game's
             * menus all take the keys; only its first screen ("click anywhere")
             * wants a click, which A gives there */
            float tx, ty;
            bool touching = !input_gate && bottom_touch_stage(&gs, &tx, &ty);
            if (touching) {
                cur_x = tx;
                cur_y = ty;
            }
            bool start_tap = !touching && !strcmp(gs.label, "preloader") && (held_g & (KEY_A | KEY_B));
            if (start_tap) {
                /* the first screen's "click to play": the buttons do it too */
                cur_x = g_stage_w / 2;
                cur_y = g_stage_h / 2;
            }
            bool click = touching || start_tap;
            /* the stylus lifted last frame (the release went where it was):
             * now take the pointer off the stage, or the game's menus, which
             * select whatever the mouse is over, would fight the D-Pad */
            if (!touching && !touch_was && !click) {
                cur_x = -1000;
                cur_y = -1000;
            }
            player_mouse(cur_x, cur_y, click);
            touch_was = touching;
            extern bool g_sprof_on;
            g_sprof_on = (P.frame_counter & 7) == 0;
            sprof_frames += g_sprof_on;
            port_frame();
            u64 ts = svcGetSystemTick();
            for (int k = 0; k < ticks; k++)
                player_tick();
            script_t = svcGetSystemTick() - ts;
            g_sprof_on = false;
            script_ms = (unsigned)(script_t / CPU_TICKS_PER_MSEC);
            if (ticks > 1)
                port_state(&gs);
        }

        u64 t_ticks = svcGetSystemTick();
        gpu_begin_frame();
        u64 t_begin = svcGetSystemTick();
        PortView pv;
        port_top_view(&pv);
        gpu_begin_screen(0, pv.widescreen ? g_bgcolor : 0x101010ffu, &pv.view);
        if (!pv.widescreen) {
            FlMatrix id = {1, 0, 0, 1, 0, 0};
            gpu_set_view(&id);
            gpu_rect(pv.clip_x0, pv.clip_y0, pv.clip_x1, pv.clip_y1, g_bgcolor);
            gpu_set_view(&pv.view);
        }
        port_set_top_filter(true);
        if (pv.widescreen)
            port_draw_under();
        if (nsum == 149) {
            /* once a log line: the walk over the clips alone, nothing drawn */
            g_gpu_dry = true;
            u64 w0 = svcGetSystemTick();
            render_clip(P.root, &M_IDENT);
            walk_t = svcGetSystemTick() - w0;
            g_gpu_dry = false;
        }
        render_clip(P.root, &M_IDENT);
        render_set_filter(NULL, NULL);
        {
            FlMatrix id = {1, 0, 0, 1, 0, 0};
            gpu_set_view(&id);
            if (!pv.widescreen) {
                /* pillarbox: cover what the movie drew outside the stage */
                gpu_rect(0, 0, pv.clip_x0, TOP_H, 0x101010ffu);
                gpu_rect(pv.clip_x1, 0, TOP_W, TOP_H, 0x101010ffu);
            } else {
                /* at a room's side: cover what lies past its wall */
                float e0, e1;
                if (port_room_edges(&pv, &e0, &e1)) {
                    if (e0 > 0)
                        gpu_rect(0, 0, e0, TOP_H, 0x101010ffu);
                    if (e1 < TOP_W)
                        gpu_rect(e1, 0, TOP_W, TOP_H, 0x101010ffu);
                }
            }
            bottom_draw_top_overlay(&gs);
        }
        u64 t_top = svcGetSystemTick();
        bottom_draw(&gs, cpu_ms, fps);
        u64 t_bot = svcGetSystemTick();
        gpu_end_frame();

        u64 now = svcGetSystemTick();
        cpu_ms = (unsigned)((now - t0) / CPU_TICKS_PER_MSEC);
        last_frame_t = now - t0;
        {
            /* a frame over 50 ms (the budget is 33): say where the time went */
            unsigned ub, inf, sw;
            gpu_upload_stats(&ub, &inf, &sw);
            /* where a frame's time goes: before the scripts (input, state),
             * scripts, waiting for the GPU's last frame, the top screen's
             * walk and draws, the bottom screen's, the frame's end */
#define MS(a, b) ((unsigned)(((b) - (a)) / CPU_TICKS_PER_MSEC))
            unsigned pre = MS(t0, t_ticks) - script_ms, wait = MS(t_ticks, t_begin), top = MS(t_begin, t_top),
                     bot = MS(t_top, t_bot), end = MS(t_bot, now);
            sum[0] += t_ticks - t0 - script_t;
            sum[1] += script_t;
            sum[2] += t_begin - t_ticks;
            sum[3] += t_top - t_begin;
            sum[4] += t_bot - t_top;
            sum[5] += now - t_bot;
            sum[6] += audio_t;
            audio_t = 0;
            nsum++;
            nt_sum += (unsigned)ticks;
            if (nsum == 150) {
                double k = 150.0 * CPU_TICKS_PER_MSEC;
                plat_log("avg of 150 frames (%u ticks): pre %.1f, scripts %.1f, wait %.1f, top %.1f (walk alone %.1f), bottom %.1f, end %.1f, audio %.1f ms; "
                         "root frame %d",
                         nt_sum, sum[0] / k, sum[1] / k, sum[2] / k, sum[3] / k, walk_t / (double)CPU_TICKS_PER_MSEC, sum[4] / k, sum[5] / k,
                         sum[6] / k, P.root->frame);
                memset(sum, 0, sizeof sum);
                nsum = nt_sum = 0;
            }
            if (cpu_ms > 50)
                plat_log("slow frame %lu: %u ms; pre %u, scripts %u (%d ticks), wait %u, top %u, bottom %u, end %u; "
                         "uploads %u KB (inflate %u ms, swizzle %u ms)%s, root frame %d",
                         (unsigned long)P.frame_counter, cpu_ms, pre, script_ms, ticks, wait, top, bot, end, ub >> 10, inf, sw,
                         gpu_upload_names(), P.root->frame);
        }
        fps_ticks++;
        if (now - fps_t0 >= (u64)SYSCLOCK_ARM11) {
            fps = fps_ticks * (float)SYSCLOCK_ARM11 / (float)(now - fps_t0);
            fps_ticks = 0;
            fps_t0 = now;
        }
        if ((P.frame_counter % 300) < (unsigned)ticks) {
            int nt;
            unsigned tb;
            gpu_stats(&nt, &tb);
            /* the heap: never handed to malloc yet, and free inside it */
            extern char *fake_heap_end;
            struct mallinfo mi = mallinfo();
            unsigned long untouched = (unsigned long)(fake_heap_end - (char *)sbrk(0));
            plat_log("frame %lu: %.1f fps, %u ms, %d textures, %u KB, linear free %lu KB, heap free %lu+%lu KB",
                     (unsigned long)P.frame_counter, fps, cpu_ms, nt, tb >> 10,
                     (unsigned long)(linearSpaceFree() >> 10), untouched >> 10, (unsigned long)(mi.fordblks >> 10));
            sprof_report();
        }
    }
    plat_log("exit");
    audio_exit();
    pak_close();
    gpu_exit();
    if (log_file) {
        fclose(log_file);
        log_file = NULL;
    }
    romfsExit();
    gfxExit();
    return 0;
}
