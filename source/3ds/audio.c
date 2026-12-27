/* audio.c: the movie's sounds on the DSP (ndsp; needs /3ds/dspfirm.cdc).
 * Channel 0 streams the music (Ogg Vorbis, decoded with stb_vorbis as it plays,
 * looping as the movie asks); channels 1-15 play the effects, which are loaded
 * into linear memory once. Flash's event sounds keep playing when their clip
 * goes away; stopAllSounds() stops everything.
 *
 * The music is decoded on the system core (core 1) when the system lends it:
 * Vorbis costs ~1.5 ms a frame, which the game's core can use. Every use of
 * the decoder holds mlock. Without core 1, audio_update decodes as before. */
#include <3ds.h>
#include <stdlib.h>
#include <string.h>

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "../../include/stb_vorbis.c"

#include "audio.h"
#include "../runtime/flash.h"
#include "../runtime/pak.h"

#define MUSIC_CH 0
#define SFX_FIRST 1
#define SFX_LAST 15
#define MBUF_SAMPLES 4096
#define NMBUF 3

static bool ok;
static int16_t **sfx;           /* per sound index, PCM in linear memory, or NULL */
static int next_ch = SFX_FIRST;
static int ch_sound[24];        /* which sound a channel plays */
static ndspWaveBuf sfx_wb[24];

static stb_vorbis *music_vorb;
static uint8_t *ogg;
static int music_sound = -1;
static int music_loops;
static ndspWaveBuf mwb[NMBUF];
static int16_t *mbuf;
static bool music_on = true;
static float volume_music = 1.0f, volume_sfx = 1.0f;

static LightLock mlock;
static Thread dec_thread;
static volatile bool dec_run;

static void refill(void);

/* the decoder thread: tops up the music buffers the DSP has played. Three
 * buffers of 4096 samples hold ~0.25 s, so waking every 20 ms is plenty */
static void music_thread(void *arg)
{
    (void)arg;
    while (dec_run) {
        LightLock_Lock(&mlock);
        refill();
        LightLock_Unlock(&mlock);
        svcSleepThread(20 * 1000000LL);
    }
}

static void start_music_thread(void)
{
    /* Old 3DS: core 1 belongs to the system until the app asks for a share */
    if (R_FAILED(APT_SetAppCpuTimeLimit(30)))
        return;
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    dec_run = true;
    /* above the main thread, so a refill is never late; it sleeps between */
    dec_thread = threadCreate(music_thread, NULL, 64 * 1024, prio > 0x18 ? prio - 1 : prio, 1, false);
    if (!dec_thread)
        dec_run = false;
    plat_log("music decoding on %s", dec_thread ? "core 1" : "core 0 (core 1 unavailable)");
}

bool audio_init(void)
{
    if (R_FAILED(ndspInit()))
        return false;
    ok = true;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    int n = 0;
    for (int i = 0; i < g_nchars; i++)
        if (g_chars[i].kind == CH_SOUND && g_chars[i].idx + 1 > n)
            n = g_chars[i].idx + 1;
    sfx = calloc(n ? n : 1, sizeof *sfx);
    for (int i = 0; i < n; i++) {
        const FlSound *s = &g_sounds[i];
        if (s->music || !s->len)
            continue;
        sfx[i] = linearAlloc(s->len);
        if (sfx[i]) {
            pak_sound(i, 0, sfx[i], s->len);
            DSP_FlushDataCache(sfx[i], s->len);
        }
    }
    mbuf = linearAlloc(MBUF_SAMPLES * 2 * NMBUF);
    for (int c = 0; c <= SFX_LAST; c++) {
        ndspChnReset(c);
        ndspChnSetInterp(c, NDSP_INTERP_LINEAR);
        ndspChnSetFormat(c, NDSP_FORMAT_MONO_PCM16);
        ch_sound[c] = -1;
    }
    LightLock_Init(&mlock);
    start_music_thread();
    return true;
}

void audio_exit(void)
{
    if (!ok)
        return;
    if (dec_thread) {
        dec_run = false;
        threadJoin(dec_thread, U64_MAX);
        threadFree(dec_thread);
        dec_thread = NULL;
    }
    ndspExit();
    if (music_vorb)
        stb_vorbis_close(music_vorb);
    free(ogg);
}

static void set_mix(int ch, float vol)
{
    float mix[12] = {0};
    mix[0] = mix[1] = vol;
    ndspChnSetMix(ch, mix);
}

static void music_stop(void)
{
    ndspChnWaveBufClear(MUSIC_CH);
    if (music_vorb) {
        stb_vorbis_close(music_vorb);
        music_vorb = NULL;
    }
    free(ogg);
    ogg = NULL;
    music_sound = -1;
}

static void music_fill(ndspWaveBuf *wb, int16_t *pcm)
{
    int got = 0;
    while (got < MBUF_SAMPLES && music_vorb) {
        int n = stb_vorbis_get_samples_short_interleaved(music_vorb, 1, pcm + got, MBUF_SAMPLES - got);
        if (n <= 0) {
            if (music_loops > 1) {
                music_loops--;
                stb_vorbis_seek_start(music_vorb);
                continue;
            }
            break;
        }
        got += n;
    }
    if (got == 0)
        return;
    memset(wb, 0, sizeof *wb);
    wb->data_vaddr = pcm;
    wb->nsamples = got;
    DSP_FlushDataCache(pcm, got * 2);
    ndspChnWaveBufAdd(MUSIC_CH, wb);
}

static void music_start(int si, int loops)
{
    music_stop();
    const FlSound *s = &g_sounds[si];
    ogg = malloc(s->len);
    if (!ogg || pak_sound(si, 0, ogg, s->len) != s->len)
        return;
    int err;
    music_vorb = stb_vorbis_open_memory(ogg, (int)s->len, &err, NULL);
    if (!music_vorb)
        return;
    music_sound = si;
    music_loops = loops > 0 ? loops : 1;
    ndspChnSetRate(MUSIC_CH, (float)s->rate);
    set_mix(MUSIC_CH, music_on ? volume_music : 0);
    for (int i = 0; i < NMBUF; i++)
        music_fill(&mwb[i], mbuf + i * MBUF_SAMPLES);
}

static void refill(void)
{
    if (!music_vorb)
        return;
    for (int i = 0; i < NMBUF; i++)
        if (mwb[i].status == NDSP_WBUF_DONE)
            music_fill(&mwb[i], mbuf + i * MBUF_SAMPLES);
}

void audio_update(void)
{
    if (!ok || dec_thread)
        return;
    refill();
}

void plat_sound_start(int ch, const FlSoundStart *st)
{
    if (!ok || g_chars[ch].kind != CH_SOUND)
        return;
    int si = g_chars[ch].idx;
    const FlSound *s = &g_sounds[si];
    if (st->stop) {
        if (si == music_sound) {
            LightLock_Lock(&mlock);
            music_stop();
            LightLock_Unlock(&mlock);
        }
        for (int c = SFX_FIRST; c <= SFX_LAST; c++)
            if (ch_sound[c] == si) {
                ndspChnWaveBufClear(c);
                ch_sound[c] = -1;
            }
        return;
    }
    if (s->music) {
        LightLock_Lock(&mlock);
        music_start(si, st->loops);
        LightLock_Unlock(&mlock);
        return;
    }
    if (!sfx[si])
        return;
    if (st->nomultiple)
        for (int c = SFX_FIRST; c <= SFX_LAST; c++)
            if (ch_sound[c] == si && ndspChnIsPlaying(c))
                return;
    int c = next_ch;
    next_ch = next_ch == SFX_LAST ? SFX_FIRST : next_ch + 1;
    ndspChnWaveBufClear(c);
    ndspChnSetRate(c, (float)s->rate);
    set_mix(c, volume_sfx);
    ndspWaveBuf *wb = &sfx_wb[c];
    memset(wb, 0, sizeof *wb);
    wb->data_vaddr = sfx[si];
    wb->nsamples = s->len / 2;
    wb->looping = false;
    ch_sound[c] = si;
    ndspChnWaveBufAdd(c, wb);
}

void plat_sound_stop_all(void)
{
    if (!ok)
        return;
    LightLock_Lock(&mlock);
    music_stop();
    LightLock_Unlock(&mlock);
    for (int c = SFX_FIRST; c <= SFX_LAST; c++) {
        ndspChnWaveBufClear(c);
        ch_sound[c] = -1;
    }
}

int audio_music(int *loops)
{
    if (!ok) {
        *loops = 0;
        return -1;
    }
    LightLock_Lock(&mlock);
    *loops = music_loops;
    int si = music_vorb ? music_sound : -1;
    LightLock_Unlock(&mlock);
    return si;
}

void audio_music_restart(int si, int loops)
{
    if (!ok)
        return;
    LightLock_Lock(&mlock);
    music_stop();
    if (si >= 0 && g_sounds[si].music)   /* si comes from this build: the state checks it */
        music_start(si, loops);
    LightLock_Unlock(&mlock);
}

void audio_set_music(bool on)
{
    music_on = on;
    if (ok)
        set_mix(MUSIC_CH, on ? volume_music : 0);
}

bool audio_ok(void) { return ok; }
