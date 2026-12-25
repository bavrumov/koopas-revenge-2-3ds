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
#include <math.h>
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
    float fps = 0;
    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown(), held = hidKeysHeld(), up = hidKeysUp();
        (void)up;
        if ((held & (KEY_L | KEY_R | KEY_START)) == (KEY_L | KEY_R | KEY_START))
            break;
        if (bottom_paused() && (down & KEY_Y))
            screenshot();
        audio_update();
        u64 now0 = svcGetSystemTick();
        if (now0 < next_tick) {
            /* not yet time for the next movie frame */
            bottom_input_only(down, held);
            gspWaitForVBlank();
            continue;
        }
        /* how many movie frames are due: one, or two when the last frame ran
         * long (the extra one is not drawn). Further behind than that, the
         * game slows down rather than skip more. */
        int ticks = now0 >= next_tick + tick_len ? 2 : 1;
        next_tick += tick_len * ticks;
        if (now0 > next_tick + tick_len)
            next_tick = now0;
        u64 t0 = svcGetSystemTick();
        unsigned script_ms = 0;

        GameState gs;
        port_state(&gs);
        /* playing: buttons are the game's keys. Its menus take them too; the
         * cursor is for the mouse ones and the touch screen */
        BottomAction act = bottom_update(down, held, &gs);
        if (act == BA_QUIT)
            break;
        if (!bottom_paused()) {
            map_keys(held);
            /* the mouse: the bottom screen's copy of the menus. The game's
             * menus all take the keys; only its first screen ("click anywhere")
             * wants a click, which A gives there */
            float tx, ty;
            bool touching = bottom_touch_stage(&gs, &tx, &ty);
            if (touching) {
                cur_x = tx;
                cur_y = ty;
            }
            bool start_tap = !touching && !strcmp(gs.label, "preloader") && (held & (KEY_A | KEY_B));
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
            u64 ts = svcGetSystemTick();
            for (int k = 0; k < ticks; k++)
                player_tick();
            script_ms = (unsigned)((svcGetSystemTick() - ts) / CPU_TICKS_PER_MSEC);
            if (ticks > 1)
                port_state(&gs);
        }

        gpu_begin_frame();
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
        render_clip(P.root, &M_IDENT);
        render_set_filter(NULL, NULL);
        {
            FlMatrix id = {1, 0, 0, 1, 0, 0};
            gpu_set_view(&id);
            if (!pv.widescreen) {
                /* pillarbox: cover what the movie drew outside the stage */
                gpu_rect(0, 0, pv.clip_x0, TOP_H, 0x101010ffu);
                gpu_rect(pv.clip_x1, 0, TOP_W, TOP_H, 0x101010ffu);
            }
            bottom_draw_top_overlay(&gs);
        }
        bottom_draw(&gs, cpu_ms, fps);
        gpu_end_frame();

        u64 now = svcGetSystemTick();
        cpu_ms = (unsigned)((now - t0) / CPU_TICKS_PER_MSEC);
        {
            /* a frame over 50 ms (the budget is 33): say where the time went */
            unsigned ub, inf, sw;
            gpu_upload_stats(&ub, &inf, &sw);
            if (cpu_ms > 50)
                plat_log("slow frame %lu: %u ms; scripts %u ms, uploads %u KB (inflate %u ms, swizzle %u ms), root frame %d",
                         (unsigned long)P.frame_counter, cpu_ms, script_ms, ub >> 10, inf, sw, P.root->frame);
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
            plat_log("frame %lu: %.1f fps, %u ms, %d textures, %u KB, linear free %lu KB", (unsigned long)P.frame_counter,
                     fps, cpu_ms, nt, tb >> 10, (unsigned long)(linearSpaceFree() >> 10));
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
