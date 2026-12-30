/* Windows front end: window, keyboard and mouse (Raw Input), sound,
 * frame pacing. Settings (keys, sensitivity, video) come from resurv.ini
 * next to the exe (see config.c for the defaults).
 *
 * The game sees a digital pad in port 1 and a PlayStation Mouse in port 2.
 * While the player is in control the mouse aims (left click fires); in
 * menus, the inventory, the title and cutscenes it moves the cursor
 * instead (left click = OK, right click = cancel).
 * Esc releases the mouse; F11 or Alt+Enter toggles fullscreen; F1 opens the
 * settings panel (the game pauses while it's open); F5 saves the game to
 * the current slot, F9 loads it, F6/F7 pick the slot (saves/ next to the exe).
 */
#include <windows.h>          /* before rt.h: its R macro clashes with winnt.h */
#include <commdlg.h>
#include <shellapi.h>
#include <xinput.h>
#include <winhttp.h>

#include "rt.h"
#include "logbook.h"
#include "config.h"
#include "lang.h"
#include "render.h"
#include "render_gpu.h"
#include "smooth.h"
#include "audio_out.h"
#include "texpack.h"
#include "savestate.h"
#include "capture.h"
#include "captions.h"
#include "ra_popup.h"
#include "shell.h"
#include "inv.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>

int rt_boot(const char *disc_path);
void rt_set_log(FILE *f);

static HWND hwnd;
static uint32_t *frame_buf;        /* up to 2560 x 1920 */
static int frame_w = 320, frame_h = 240;
static int captured, fullscreen, quit;
static char ini_path[MAX_PATH];
extern volatile int g_reload_request, g_weapon_request, g_give_all_request;  /* decomp/cheats.c */
extern int g_opt_fov;                                                       /* gte.c */
static int cutscene_frames;                /* frames in a cutscene so far (for the hint) */
#define SAVE_SLOTS 99
static int save_slot = 1;                  /* 1-99: F5 saves there, F9 loads it; F6/F7 pick */
static char toast[400];
static DWORD toast_until;

/* RESPeCt's own words (UTF-8), in the language in use (lang.c). */
static int draw_words(HDC dc, const char *s, RECT *r, UINT how) {
    wchar_t w[400];
    if (!MultiByteToWideChar(CP_UTF8, 0, tr(s), -1, w, 400)) return 0;
    return DrawTextW(dc, w, -1, r, how);
}

static void show_toast(const char *msg) {
    rt_log("message: %s", msg);
    snprintf(toast, sizeof toast, "%s", tr(msg));
    toast_until = GetTickCount() + 2500;
}

/* F12: the window as shown (the game's picture and the captions over it),
 * as screenshots\RESPeCt_<date>_<time>.png next to the exe. The PNG is
 * stored without compression (its zlib blocks kept as they are). */
unsigned long mz_crc32(unsigned long crc, const unsigned char *ptr, size_t buf_len);
unsigned long mz_adler32(unsigned long adler, const unsigned char *ptr, size_t buf_len);
static void png_be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void png_chunk(FILE *f, const char *type, const uint8_t *data, uint32_t n) {
    uint8_t b[4];
    png_be32(b, n);
    fwrite(b, 1, 4, f);
    fwrite(type, 1, 4, f);
    if (n) fwrite(data, 1, n, f);
    unsigned long crc = mz_crc32(0, (const uint8_t *)type, 4);
    if (n) crc = mz_crc32(crc, data, n);
    png_be32(b, (uint32_t)crc);
    fwrite(b, 1, 4, f);
}
static void screenshot(HWND h) {
    RECT r;
    POINT o = {0, 0};
    GetClientRect(h, &r);
    ClientToScreen(h, &o);
    int w = r.right, ht = r.bottom;
    rt_log("screenshot: F12, window %dx%d", w, ht);
    log_spot("screenshot");                      /* (and to mark something seen, in a report) */
    if (w <= 0 || ht <= 0) { show_toast("Couldn't take the screenshot: the window has no size"); return; }
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -ht;                 /* top-down */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HDC screen = GetDC(NULL), mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, w, ht, screen, o.x, o.y, SRCCOPY);
    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(NULL, screen);
    size_t row = (size_t)w * 3 + 1, raw = row * (size_t)ht;
    uint8_t *img = bits ? malloc(raw) : NULL;
    if (!img) { DeleteObject(bmp); rt_log("screenshot: couldn't capture the window"); show_toast("Couldn't take the screenshot"); return; }
    for (int y = 0; y < ht; y++) {
        const uint8_t *s = (const uint8_t *)bits + (size_t)y * w * 4;
        uint8_t *d = img + (size_t)y * row;
        *d++ = 0;                                /* no filter */
        for (int x = 0; x < w; x++, s += 4) { *d++ = s[2]; *d++ = s[1]; *d++ = s[0]; }
    }
    DeleteObject(bmp);
    size_t nblocks = (raw + 65534) / 65535, zn = 2 + raw + nblocks * 5 + 4;
    uint8_t *z = malloc(zn);
    char dir[MAX_PATH], path[MAX_PATH + 64];
    GetModuleFileNameA(NULL, dir, MAX_PATH);
    char *sl = strrchr(dir, '\\');
    if (sl) sl[1] = 0;
    SYSTEMTIME st;
    GetLocalTime(&st);
    snprintf(path, sizeof path, "%sscreenshots", dir);
    CreateDirectoryA(path, NULL);
    snprintf(path, sizeof path, "%sscreenshots\\RESPeCt_%04d-%02d-%02d_%02d-%02d-%02d.png", dir, st.wYear, st.wMonth, st.wDay,
             st.wHour, st.wMinute, st.wSecond);
    FILE *f = z ? fopen(path, "wb") : NULL;
    if (f) {
        size_t k = 0;
        z[k++] = 0x78;
        z[k++] = 0x01;
        for (size_t at = 0; at < raw; at += 65535) {   /* stored blocks */
            size_t n = raw - at < 65535 ? raw - at : 65535;
            z[k++] = at + n >= raw;
            z[k++] = (uint8_t)n;
            z[k++] = (uint8_t)(n >> 8);
            z[k++] = (uint8_t)~n;
            z[k++] = (uint8_t)(~n >> 8);
            memcpy(z + k, img + at, n);
            k += n;
        }
        png_be32(z + k, (uint32_t)mz_adler32(1, img, raw));
        k += 4;
        static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
        uint8_t ihdr[13] = {0};
        png_be32(ihdr, (uint32_t)w);
        png_be32(ihdr + 4, (uint32_t)ht);
        ihdr[8] = 8;                             /* 8 bits, RGB */
        ihdr[9] = 2;
        fwrite(sig, 1, 8, f);
        png_chunk(f, "IHDR", ihdr, 13);
        png_chunk(f, "IDAT", z, (uint32_t)k);
        png_chunk(f, "IEND", NULL, 0);
        int ok = fclose(f) == 0;
        rt_log("screenshot: %s %s", path, ok ? "saved" : "couldn't be written");
        show_toast(ok ? "Screenshot saved in the screenshots folder" : "Couldn't save the screenshot");
    }
    free(z);
    free(img);
}

static void slot_path(int n, char *out, size_t size) {
    char dir[MAX_PATH];
    GetModuleFileNameA(NULL, dir, MAX_PATH);
    char *sl = strrchr(dir, '\\');
    if (sl) sl[1] = 0;
    char sub[MAX_PATH + 8];
    snprintf(sub, sizeof sub, "%ssaves", dir);
    CreateDirectoryA(sub, NULL);
    snprintf(out, size, "%s\\slot%d.sav", sub, n);
}

/* "Oct 22, 3:41 PM" for a slot's file, or "empty". */
static void slot_when(int n, char *out, size_t size) {
    char path[MAX_PATH + 32];
    slot_path(n, path, sizeof path);
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fa)) { snprintf(out, size, "%s", tr("empty")); return; }
    FILETIME lt;
    SYSTEMTIME st;
    FileTimeToLocalFileTime(&fa.ftLastWriteTime, &lt);
    FileTimeToSystemTime(&lt, &st);
    static const char *mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int h = st.wHour % 12;
    if (lang_now() != LANG_EN) snprintf(out, size, "%d %s, %d:%02d", st.wDay, tr(mon[(st.wMonth + 11) % 12]), st.wHour, st.wMinute);
    else snprintf(out, size, "%s %d, %d:%02d %s", mon[(st.wMonth + 11) % 12], st.wDay, h ? h : 12, st.wMinute, st.wHour < 12 ? "AM" : "PM");
}

/* Start on the slot saved to last, so F5 doesn't land on an old one. */
static void pick_latest_slot(void) {
    ULONGLONG best = 0;
    for (int n = 1; n <= SAVE_SLOTS; n++) {
        char path[MAX_PATH + 32];
        WIN32_FILE_ATTRIBUTE_DATA fa;
        slot_path(n, path, sizeof path);
        if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fa)) continue;
        ULONGLONG t = ((ULONGLONG)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
        if (t > best) { best = t; save_slot = n; }
    }
}

/* F6 / F7: the previous / next slot. */
static void step_slot(int dir) {
    save_slot = (save_slot - 1 + dir + SAVE_SLOTS) % SAVE_SLOTS + 1;
    char w[48], m[96];
    slot_when(save_slot, w, sizeof w);
    snprintf(m, sizeof m, tr("Slot %d  (%s)"), save_slot, w);
    show_toast(m);
}

static void quick_save(void) {
    char path[MAX_PATH + 32];
    slot_path(save_slot, path, sizeof path);
    ss_request_save(path);
}

/* F8 (a build that keeps the last seconds, capture.c): save them. */
static void capture_key(void) {
    char path[MAX_PATH + 32];
    if (!capture_on()) return;
    slot_path(save_slot, path, sizeof path);     /* (makes the saves folder) */
    char *sl = strrchr(path, '\\');
    if (sl) sl[1] = 0;
    show_toast(capture_save(path) ? "Saved the last few seconds" : "Still saving the last one");
}

static void quick_load(void) {
    char path[MAX_PATH + 32];
    slot_path(save_slot, path, sizeof path);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        char m[64];
        snprintf(m, sizeof m, tr("Slot %d is empty"), save_slot);
        show_toast(m);
        return;
    }
    ss_request_load(path);
}

static LARGE_INTEGER next_frame;
static int ss_quiet;                             /* the title's snapshot: saved or loaded without a word */
void plat_ss_done(int ok, int was_load, const char *msg) {
    char m[160];
    if (ss_quiet) {                              /* (the title's snapshot) */
        ss_quiet = 0;
        if (ok && was_load) next_frame.QuadPart = 0;
        if (ok) return;
    }
    if (ok) snprintf(m, sizeof m, tr(was_load ? "Loaded slot %d" : "Saved to slot %d"), save_slot);
    else snprintf(m, sizeof m, tr(was_load ? "Loading failed: %s" : "Saving failed: %s"), tr(msg));
    show_toast(m);
    if (was_load && ok) next_frame.QuadPart = 0;   /* don't race to catch up */
}
static int menu_open, suppress_keys;
static int ff_held(void);                  /* controller section */
static const char *ff_button_label(void);  /* controller section */
static int pad_ok;
#include "../decomp/savegame.h"


static WINDOWPLACEMENT saved_place = {sizeof saved_place};
static LARGE_INTEGER qpf;
static volatile LONG pending_dx, pending_dy;

/* ------------------------------------------------------------ audio
 * waveOut, 44.1 kHz stereo. The game's sound goes into audio_out.c's buffer
 * every frame; a thread of its own hands it to the device, so the sound can
 * slow down or fade when the game stops, not break off. About audio_target
 * blocks wait in all, wave_blocks of them with the device. */
#define AUDIO_BLOCK 512
#define AUDIO_BUFS 16
#define AUDIO_TARGET 12
#define AUDIO_TARGET_MAX 24
static int audio_target = AUDIO_TARGET;   /* blocks kept waiting: more once this PC has shown it needs them */
static volatile LONG wave_blocks = 5;     /* (more if the thread itself comes too late) */
static HWAVEOUT volatile wave;
static WAVEHDR whdr[AUDIO_BUFS];
static int16_t wbuf[AUDIO_BUFS][AUDIO_BLOCK * 2];
static volatile LONG wave_dry, wave_error;

static int wave_queued(void) {
    int n = 0;
    for (int i = 0; i < AUDIO_BUFS; i++)
        if (!(whdr[i].dwFlags & WHDR_DONE)) n++;
    return n;
}
static DWORD WINAPI audio_thread(LPVOID arg) {
    (void)arg;
    int next = 0, started = 0;
    for (;; Sleep(3)) {
        HWAVEOUT h = wave;
        if (!h) continue;
        int q = wave_queued();
        if (started && !q) InterlockedIncrement(&wave_dry);
        for (; q < wave_blocks; q++) {
            WAVEHDR *b = &whdr[next];
            if (!(b->dwFlags & WHDR_DONE)) break;
            if (b->dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(h, b, sizeof *b);
            aout_pull(wbuf[next], AUDIO_BLOCK);
            b->dwFlags = 0;
            waveOutPrepareHeader(h, b, sizeof *b);
            MMRESULT r = waveOutWrite(h, b, sizeof *b);
            if (r != MMSYSERR_NOERROR) { InterlockedExchange(&wave_error, (LONG)r); b->dwFlags |= WHDR_DONE; Sleep(50); break; }
            next = (next + 1) % AUDIO_BUFS;
            started = 1;
        }
    }
    return 0;
}

static void audio_init(void) {
    WAVEFORMATEX f = {0};
    f.wFormatTag = WAVE_FORMAT_PCM;
    f.nChannels = 2;
    f.nSamplesPerSec = 44100;
    f.wBitsPerSample = 16;
    f.nBlockAlign = 4;
    f.nAvgBytesPerSec = 44100 * 4;
    /* Windows' default device first, then each device by itself (the
     * default can be missing or refuse while another works). The reason
     * each one gave goes to the log. */
    static int logged;
    UINT ndev = waveOutGetNumDevs();
    HWAVEOUT dev = NULL;                       /* (wave: only once it's all set up, the thread takes it from there) */
    MMRESULT r = waveOutOpen(&dev, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL);
    if (r != MMSYSERR_NOERROR) {
        char why[128];
        waveOutGetErrorTextA(r, why, sizeof why);
        if (!logged) rt_log("audio: the default sound device didn't open (error %u: %s); %u devices", (unsigned)r, why, (unsigned)ndev);
        dev = NULL;
        for (UINT d = 0; d < ndev && !dev; d++) {
            WAVEOUTCAPSA caps;
            if (waveOutGetDevCapsA(d, &caps, sizeof caps) != MMSYSERR_NOERROR) continue;
            r = waveOutOpen(&dev, d, &f, 0, 0, CALLBACK_NULL);
            if (r == MMSYSERR_NOERROR) rt_log("audio: playing on device %u, %s", (unsigned)d, strstr(caps.szPname, "'s ") || strstr(caps.szPname, "\x92s ") ? "named after someone" : caps.szPname);
            else {
                dev = NULL;
                if (!logged) { waveOutGetErrorTextA(r, why, sizeof why); rt_log("audio: device %u (%s) didn't open (error %u: %s)", (unsigned)d, caps.szPname, (unsigned)r, why); }
            }
        }
        if (!dev) {
            if (!logged) rt_log("audio: no sound device opened: trying again every few seconds");
            logged = 1;
            return;
        }
    }
    if (logged) rt_log("audio: sound device opened");
    for (int i = 0; i < AUDIO_BUFS; i++) {
        whdr[i].lpData = (LPSTR)wbuf[i];
        whdr[i].dwBufferLength = AUDIO_BLOCK * 4;
        whdr[i].dwFlags = WHDR_DONE;
    }
    static HANDLE feeding;
    if (!feeding && (feeding = CreateThread(NULL, 0, audio_thread, NULL, 0, NULL))) SetThreadPriority(feeding, THREAD_PRIORITY_TIME_CRITICAL);
    wave = dev;
}

/* What waits to be played, in blocks. */
static int audio_queued(void) { return wave_queued() + aout_level() / AUDIO_BLOCK; }

static double sum_frame_ms, sum_paint_ms;     /* and the average's sums */
static unsigned n_frame_ms, n_paint_ms;
static unsigned late_frames;                   /* finished after their time, this log period */
extern unsigned g_sync_count, g_sync_ops;
static LARGE_INTEGER last_end;                 /* end of the last plat_frame */

static int first_start;                        /* no resurv.ini yet as the game started */

/* Where a frame's time goes, on average since the last time: the game, the
 * picture (made and shown), the card's own work, and Present. */
static unsigned log_extra_pictures(void);
static int log_screen_hz(void);
static void log_timing(void) {
    double ca, cm, pa, pm;
    rgpu_timing(&ca, &cm, &pa, &pm);
    char card[96] = "", pres[96] = "";
    if (ca >= 0) snprintf(card, sizeof card, "; the card's work %.1f ms (slowest %.1f)", ca, cm);
    if (pa >= 0) snprintf(pres, sizeof pres, "; showing it (Present) %.1f ms (slowest %.1f)", pa, pm);
    rt_log("timing: a frame on average: the game %.1f ms, the picture %.1f ms%s%s (%dx, %s)",
           n_frame_ms ? sum_frame_ms / n_frame_ms : 0, n_paint_ms ? sum_paint_ms / n_paint_ms : 0, card, pres,
           g_cfg.resolution_scale, g_cfg.graphics_card ? "graphics card" : "processor");
    unsigned ex = log_extra_pictures();
    rt_log("timing: Smooth camera %s, Smooth movement %s; screen %d Hz, %.1f extra pictures a frame (up to %d); %u of %u frames late",
           g_cfg.smooth_camera ? "on" : "off", g_cfg.smooth_motion ? "on" : "off", log_screen_hz(),
           n_frame_ms ? (double)ex / n_frame_ms : 0, smooth_pace_cap(), late_frames, n_frame_ms);
    late_frames = 0;
    char even[160];
    smooth_even_text(even, sizeof even);
    rt_log("timing: %s", even);
    smooth_log_turns();
    texpack_log_pops();
    sum_frame_ms = sum_paint_ms = 0;
    n_frame_ms = n_paint_ms = 0;
}

/* limit: queue no more than this many blocks (0: as many as there are). */
static int audio_silent;              /* what goes to the device is silence (a skip by a setting) */
/* Silence comes and goes over a few milliseconds (a sudden cut clicks). */
static void audio_fade(int16_t *s, int n) {
    static int gain = 256;                     /* 0-256 */
    int target = audio_silent ? 0 : 256;
    if (gain == target) { if (!gain) memset(s, 0, (size_t)n * 4); return; }
    for (int i = 0; i < n; i++) {
        if (gain < target) gain++;
        else if (gain > target) gain--;
        s[i * 2] = (int16_t)(s[i * 2] * gain / 256);
        s[i * 2 + 1] = (int16_t)(s[i * 2 + 1] * gain / 256);
    }
}
static void audio_pump_to(int limit) {
    int16_t buf[AUDIO_BLOCK * 2];
    if (!wave) {
        while (spu_take_samples(buf, AUDIO_BLOCK) > 0) {}
        static uint32_t retry;                     /* a device plugged in or freed later */
        if (g_frame - retry >= 300) { retry = g_frame; audio_init(); }
        return;
    }
    LONG e = InterlockedExchange(&wave_error, 0);
    if (e) {
        static uint32_t told;
        if (!told || g_frame - told > 3600) { told = g_frame; rt_log("audio: the sound device took no sound (error %u)", (unsigned)e); }
    }
    static unsigned dry;
    dry += (unsigned)InterlockedExchange(&wave_dry, 0);
    int gaps = aout_report(&dry);
    static uint32_t timing_frame;                 /* and every 5 minutes, crackles or not */
    if (gaps) {
        log_timing();
        timing_frame = g_frame;
        /* The device itself ran dry: its share is too small for this PC (a
         * driver with a long delay of its own). The game hitches for longer
         * than all of it covers, though at full speed otherwise: more of it
         * rides over them, for a little more delay on the sound. (A game
         * that's just slow would run through any amount.) */
        static int gaps_seen;
        if (gaps & 2 && wave_blocks < 10) { InterlockedAdd(&wave_blocks, 2); rt_log("audio: %d blocks with the device from now", (int)wave_blocks); }
        if (++gaps_seen >= 2 && aout_speed() > 0.96 && audio_target < AUDIO_TARGET_MAX) {
            gaps_seen = 0;
            audio_target += 4;
            rt_log("audio: keeping %d blocks waiting from now (%d ms)", audio_target, audio_target * AUDIO_BLOCK * 1000 / 44100);
        }
    } else if (g_frame - timing_frame > 18000 && n_frame_ms) {
        timing_frame = g_frame;
        log_timing();
    }
    for (;;) {
        if (limit && audio_queued() >= limit) return;
        int got = spu_take_samples(buf, AUDIO_BLOCK);
        if (got <= 0) return;
        audio_fade(buf, got);
        aout_push(buf, got);
    }
}

static void audio_pump(void) { audio_pump_to(0); }

/* PS1 pad bits (1 = pressed) */
enum {
    PS_SELECT = 0x0001, PS_START = 0x0008, PS_UP = 0x0010, PS_RIGHT = 0x0020, PS_DOWN = 0x0040,
    PS_LEFT = 0x0080, PS_L2 = 0x0100, PS_R2 = 0x0200, PS_L1 = 0x0400, PS_R1 = 0x0800,
    PS_TRIANGLE = 0x1000, PS_CIRCLE = 0x2000, PS_CROSS = 0x4000, PS_SQUARE = 0x8000
};

/* Key bindings from the settings, as virtual-key codes. */
static int bind_vk[ACT_COUNT][MAX_KEYS_PER_ACTION];

static const struct { const char *name; int vk; } key_names[] = {
    {"Space", VK_SPACE}, {"Enter", VK_RETURN}, {"Return", VK_RETURN}, {"Tab", VK_TAB},
    {"Backspace", VK_BACK}, {"LShift", VK_LSHIFT}, {"RShift", VK_RSHIFT}, {"Shift", VK_SHIFT},
    {"LCtrl", VK_LCONTROL}, {"RCtrl", VK_RCONTROL}, {"Ctrl", VK_CONTROL}, {"LAlt", VK_LMENU},
    {"RAlt", VK_RMENU}, {"Alt", VK_MENU}, {"Up", VK_UP}, {"Down", VK_DOWN}, {"Left", VK_LEFT},
    {"Right", VK_RIGHT}, {"Insert", VK_INSERT}, {"Delete", VK_DELETE}, {"Home", VK_HOME},
    {"End", VK_END}, {"PageUp", VK_PRIOR}, {"PageDown", VK_NEXT}, {"CapsLock", VK_CAPITAL},
    {"Mouse2", VK_RBUTTON}, {"Mouse3", VK_MBUTTON}, {"Mouse4", VK_XBUTTON1}, {"Mouse5", VK_XBUTTON2},
};

static int vk_from_name(const char *n) {
    char low[16];
    int i = 0;
    for (; n[i] && i < 15; i++) low[i] = (char)tolower((unsigned char)n[i]);
    low[i] = 0;
    if (!low[1] && (isalnum((unsigned char)low[0]))) return toupper((unsigned char)low[0]);
    if (low[0] == 'f' && isdigit((unsigned char)low[1])) {
        int f = atoi(low + 1);
        if (f >= 1 && f <= 12) return VK_F1 + f - 1;
    }
    if (!strncmp(low, "numpad", 6) && isdigit((unsigned char)low[6])) return VK_NUMPAD0 + low[6] - '0';
    for (size_t k = 0; k < sizeof key_names / sizeof key_names[0]; k++) {
        const char *a = key_names[k].name;
        size_t j = 0;
        while (a[j] && tolower((unsigned char)a[j]) == low[j]) j++;
        if (!a[j] && !low[j]) return key_names[k].vk;
    }
    rt_log("settings: unknown key name '%s'", n);
    return 0;
}

/* The settings-file name of a key, or NULL if it can't be bound. */
static const char *vk_name(int vk) {
    static char buf[16];
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) { buf[0] = (char)vk; buf[1] = 0; return buf; }
    if (vk >= VK_F1 && vk <= VK_F12) { snprintf(buf, sizeof buf, "F%d", vk - VK_F1 + 1); return buf; }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { snprintf(buf, sizeof buf, "Numpad%d", vk - VK_NUMPAD0); return buf; }
    for (size_t k = 0; k < sizeof key_names / sizeof key_names[0]; k++)
        if (key_names[k].vk == vk) return key_names[k].name;
    return NULL;
}

static void load_bindings(void) {
    for (int a = 0; a < ACT_COUNT; a++)
        for (int k = 0; k < MAX_KEYS_PER_ACTION; k++)
            bind_vk[a][k] = k < g_cfg.nkeys[a] ? vk_from_name(g_cfg.keys[a][k]) : 0;
}

static int is_mouse_vk(int vk) {
    return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2;
}

static void set_capture(int on) {
    if (on == captured) return;
    captured = on;
    if (on) {
        RECT r;
        GetClientRect(hwnd, &r);
        MapWindowPoints(hwnd, NULL, (POINT *)&r, 2);
        ClipCursor(&r);
        if (!g_cfg.light_gun || !g_cfg.light_gun_sight) while (ShowCursor(FALSE) >= 0) {}
    } else {
        ClipCursor(NULL);
        while (ShowCursor(TRUE) < 0) {}
    }
}

static void toggle_fullscreen(void) {
    DWORD style = (DWORD)GetWindowLongPtr(hwnd, GWL_STYLE);
    if (!fullscreen) {
        MONITORINFO mi = {sizeof mi};
        GetWindowPlacement(hwnd, &saved_place);
        GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
        SetWindowLongPtr(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        SetWindowLongPtr(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &saved_place);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    fullscreen = !fullscreen;
    g_cfg.fullscreen = fullscreen;
    if (captured) { captured = 0; set_capture(1); }
}

/* The frame to show: drawing on the graphics card, made at the size it's
 * shown at (paint's picture area), so a picture drawn larger than the
 * window comes out smoothed rather than with rows and columns dropped. */
static int present_failed;                 /* the card couldn't show the picture: GDI does */
static int gpu_shows(void) {
    if (present_failed || !render_on_gpu()) return 0;
    if (!rgpu_present_active()) {
        static int off = -1;
        if (off < 0) off = getenv("RT_GDI_PRESENT") != NULL;   /* the old way, for comparing */
        if (off || !rgpu_present_on(hwnd)) { present_failed = 1; return 0; }
    }
    return 1;
}

/* Where the picture is in the window: 4:3 (16:9 in widescreen), centred
 * with black bars. */
static void picture_area(int *x, int *y, int *w, int *h) {
    RECT r;
    GetClientRect(hwnd, &r);
    int cw = r.right, ch = r.bottom;
    int an = g_widescreen ? 16 : 4, ad = g_widescreen ? 9 : 3;
    *w = cw;
    *h = cw * ad / an;
    if (*h > ch) { *h = ch; *w = ch * an / ad; }
    *x = (cw - *w) / 2;
    *y = (ch - *h) / 2;
    inv_map_area(cw, ch, g_widescreen, x, y, w, h);   /* (the game's map in RESPeCt's page: its picture in a box there) */
}

static void grab_frame(void) {
    extern int g_display_w, g_display_h, g_display_smooth, g_display_keep_gpu;
    g_display_keep_gpu = gpu_shows();
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    g_display_w = dw > 0 ? dw : 0;
    g_display_h = dh > 0 ? dh : 0;
    g_display_smooth = g_cfg.smooth_scaling;
    display_grab_bgrx(frame_buf, &frame_w, &frame_h);
}

/* The mods folder, made on the first start with a note on how it works;
 * and an empty `extract` folder next to the exe asks for the originals
 * (modfs.c). */
static void mods_folder(const char *dir) {
    extern char g_mods_dir[1024], g_extract_dir[1024];
    if (GetFileAttributesA(g_mods_dir) == INVALID_FILE_ATTRIBUTES && CreateDirectoryA(g_mods_dir, NULL)) {
        char p[MAX_PATH + 32];
        snprintf(p, sizeof p, "%s\\README.txt", g_mods_dir);
        FILE *f = fopen(p, "w");
        if (f) {
            fputs("RESPeCt mods\n"
                  "============\n\n"
                  "Each folder in here is one mod. Its files take the place of the game's\n"
                  "while it plays, without changing your disc image:\n\n"
                  "  mods\\my-mod\\B\\MAPTIM.BIN                  a file of the disc, by its path\n"
                  "  mods\\my-mod\\stage\\STAGE07\\0700\\0700_A.hmd  a PC version file (PSX_DATA)\n"
                  "  mods\\my-mod\\map\\MAP00_1.png                a PC version picture (BMP or PNG)\n"
                  "  mods\\my-mod\\nab\\ENEM11.NAB, .NAC, .png     an enemy's textures, animations\n"
                  "  mods\\my-mod\\X\\BGM_32.STR\\05.wav          music, voices: a channel of a stream\n"
                  "  mods\\my-mod\\wav\\Scene05_1.wav             the same, by the PC version's name\n"
                  "  mods\\my-mod\\NOISE\\001\\02.wav              a sound effect (sound 2 of bank 1)\n"
                  "  mods\\my-mod\\NOISE\\236\\music1.wav          a room's music as a recording (or .seq)\n"
                  "  mods\\my-mod\\M\\OPENING.STR\\0042.png       a movie's frame 42\n\n"
                  "To get the originals to start from, make an empty folder called\n"
                  "\"extract\" next to RESPeCt.exe and start the game once: everything a\n"
                  "mod can replace is written there, under the names to use. For movies,\n"
                  "a folder called \"movie_dump\" gets every frame as the movies play.\n\n"
                  "Mods apply in alphabetical order, or in the order of an order.txt in\n"
                  "this folder (one folder name per line); the later one wins. A folder\n"
                  "whose name starts with _ is switched off.\n\n"
                  "On start the game says how many files it used. What each file did, or\n"
                  "why it wasn't used, is in resurv.log (lines starting \"mods:\").\n"
                  "All the details: docs/MODDING.md on the RESPeCt page.\n", f);
            fclose(f);
        }
    }
    snprintf(g_extract_dir, sizeof g_extract_dir, "%sextract", dir);
    char pat[MAX_PATH + 16];
    snprintf(pat, sizeof pat, "%s\\*", g_extract_dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    int empty = h != INVALID_HANDLE_VALUE;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..")) empty = 0;
        } while (empty && FindNextFileA(h, &fd));
        FindClose(h);
    }
    if (!empty) g_extract_dir[0] = 0;            /* only into an empty one: never over a modder's work */
}

static int key_down(int vk);
static void draw_overlays(HDC dc);
static double ptr_x = 160, ptr_y = 120;      /* the menu pointer, in the game's 320x240 picture */
static void window_size(int *w, int *h) { RECT r; GetClientRect(hwnd, &r); *w = r.right; *h = r.bottom; }
static int ptr_show, menu_wheel;
static void menu_draw(HDC dc);
static void shell_draw_title(HDC dc);
static void shell_draw_pause(HDC dc);
static int title_art_on(void);
static void draw_title_art(HDC dc, int cw, int ch);
static int shell_title_hover(void);
static void shell_do(int a);
static int shell_inject, shell_inject_bits;     /* a button held for the game a few frames (the status screen, the options) */
static int inv_wheel;                           /* the wheel's notches this frame, for the inventory */
static void draw_inventory(HDC dc);
static void draw_map_page(HDC dc);
static void draw_hud(HDC dc, int dx, int dy, int dw, int dh);

/* The picture shown by the graphics card (rgpu_present), the text and, while
 * it's open, the F1 menu drawn over it. 0: GDI shows it (paint). */
static void overlay_cb(void *hdc, void *with_menu) {
    draw_overlays((HDC)hdc);
    if (with_menu) menu_draw((HDC)hdc);
}
static int gpu_show(int with_menu) {
    extern int g_display_kept;
    if (!gpu_shows()) return 0;
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    if (rgpu_present(g_display_kept ? NULL : frame_buf, frame_w, frame_h, dx, dy, dw, dh, g_cfg.smooth_scaling, overlay_cb,
                     with_menu ? (void *)1 : NULL))
        return 1;
    present_failed = 1;                          /* from now on: GDI */
    grab_frame();
    return 0;
}

static void paint(HDC dc) {
    RECT r;
    GetClientRect(hwnd, &r);
    int cw = r.right, ch = r.bottom;
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = frame_w;
    bi.bmiHeader.biHeight = -frame_h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    /* HALFTONE is slow on big pictures (tens of ms for a 4x picture on a
     * large screen: the game fell behind and the sound broke up, worst in
     * busy moments like door transitions); when the picture is already
     * sharp (rendered at 2x or more) plain scaling looks the same. */
    int smooth = g_cfg.smooth_scaling && frame_w <= 640 && dw > frame_w * 3 / 2;
    SetStretchBltMode(dc, smooth ? HALFTONE : COLORONCOLOR);
    SetBrushOrgEx(dc, 0, 0, NULL);
    StretchDIBits(dc, dx, dy, dw, dh, 0, 0, frame_w, frame_h, frame_buf, &bi, DIB_RGB_COLORS, SRCCOPY);
    HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RECT bars[4] = {{0, 0, cw, dy}, {0, dy + dh, cw, ch}, {0, dy, dx, dy + dh}, {dx + dw, dy, cw, dy + dh}};
    for (int i = 0; i < 4; i++) FillRect(dc, &bars[i], black);
    draw_overlays(dc);
}

/* The same, made out of sight and shown whole: drawn straight onto the
 * window, its steps (the game's picture, the title's, the text) could be
 * seen one by one, as flickering. */
static void paint_whole(HDC dc) {
    static HDC mem;
    static HBITMAP bmp;
    static int w, h;
    RECT r;
    GetClientRect(hwnd, &r);
    int cw = r.right > 0 ? r.right : 1, ch = r.bottom > 0 ? r.bottom : 1;
    if (!mem || cw != w || ch != h) {
        if (!mem) mem = CreateCompatibleDC(dc);
        HBITMAP b = CreateCompatibleBitmap(dc, cw, ch);
        if (!mem || !b) { if (b) DeleteObject(b); paint(dc); return; }
        SelectObject(mem, b);
        if (bmp) DeleteObject(bmp);
        bmp = b;
        w = cw;
        h = ch;
    }
    paint(mem);
    BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
}

/* The text over the picture: hints and messages. */
static void open_achievements(void);   /* F3: the settings panel's Achievements page */

/* ra.c's achievement pop-up: a panel at the top right of the picture with
 * the badge, sliding in and out (as main_sdl.c draws it). */
static void draw_popup(HDC dc) {
    float t;
    const RaPopup *p = ra_popup_current(GetTickCount(), &t);
    if (!p) return;
    static uint8_t *bgra;
    static unsigned serial;
    static int bw, bh;
    if (serial != p->serial) {
        free(bgra);
        bgra = NULL;
        bw = bh = 0;
        serial = p->serial;
    }
    if (!bgra && p->badge && p->bw > 0 && p->bh > 0 && (bgra = malloc((size_t)p->bw * p->bh * 4))) {
        for (int i = 0; i < p->bw * p->bh; i++) {   /* RGBA to GDI's BGRA, over the panel's colour where see-through */
            const uint8_t *q = p->badge + i * 4;
            int a = q[3];
            bgra[i * 4] = (uint8_t)((q[2] * a + 18 * (255 - a)) / 255);
            bgra[i * 4 + 1] = (uint8_t)((q[1] * a + 14 * (255 - a)) / 255);
            bgra[i * 4 + 2] = (uint8_t)((q[0] * a + 14 * (255 - a)) / 255);
            bgra[i * 4 + 3] = 255;
        }
        bw = p->bw;
        bh = p->bh;
    }
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    int h = dh / 6 < 90 ? 90 : dh / 6, pad = h / 9, bs = h - 2 * pad;
    int w = dw / 2;
    if (w < h * 4) w = h * 4;
    if (w > dw - 2 * pad) w = dw - 2 * pad;
    float k = t < 0.06f ? t / 0.06f : t > 0.94f ? (1 - t) / 0.06f : 1;
    if (k < 0) k = 0;
    k = 1 - (1 - k) * (1 - k);
    int x = dx + dw - pad - (int)((w + pad) * k), y = dy + pad;
    HBRUSH gold = CreateSolidBrush(RGB(200, 160, 60)), bg = CreateSolidBrush(RGB(14, 14, 18)), dark = CreateSolidBrush(RGB(60, 50, 30));
    RECT r = {x, y, x + w, y + h}, in = {x + 2, y + 2, x + w - 2, y + h - 2}, br = {x + pad, y + pad, x + pad + bs, y + pad + bs};
    FillRect(dc, &r, gold);
    FillRect(dc, &in, bg);
    if (bgra) {
        BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), bw, -bh, 1, 32, BI_RGB, 0, 0, 0, 0, 0}};
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        StretchDIBits(dc, br.left, br.top, bs, bs, 0, 0, bw, bh, bgra, &bi, DIB_RGB_COLORS, SRCCOPY);
    } else
        FillRect(dc, &br, dark);
    DeleteObject(gold); DeleteObject(bg); DeleteObject(dark);
    int tx = x + pad * 2 + bs, row = (h - 2 * pad) / 4;
    RECT row_box = {tx, y + pad, x + w - pad, y + pad + row};
    HFONT f1 = CreateFontA(-(row * 8 / 10), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    HFONT f2 = CreateFontA(-(row * 9 / 10), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    HFONT f3 = CreateFontA(-(row * 8 / 10), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    HGDIOBJ of = SelectObject(dc, f1);
    SetBkMode(dc, TRANSPARENT);
    wchar_t wbuf[300];
    SetTextColor(dc, RGB(230, 190, 90));
    MultiByteToWideChar(CP_UTF8, 0, tr(p->header), -1, wbuf, 300);
    DrawTextW(dc, wbuf, -1, &row_box, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (p->points[0]) {
        MultiByteToWideChar(CP_UTF8, 0, p->points, -1, wbuf, 300);
        DrawTextW(dc, wbuf, -1, &row_box, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    SelectObject(dc, f2);
    SetTextColor(dc, RGB(255, 255, 255));
    OffsetRect(&row_box, 0, row);
    MultiByteToWideChar(CP_UTF8, 0, p->title, -1, wbuf, 300);
    DrawTextW(dc, wbuf, -1, &row_box, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, f3);
    SetTextColor(dc, RGB(185, 185, 190));
    RECT dr = {row_box.left, row_box.bottom, row_box.right, row_box.bottom + row * 2};
    MultiByteToWideChar(CP_UTF8, 0, tr(p->text), -1, wbuf, 300);
    DrawTextW(dc, wbuf, -1, &dr, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS | DT_EDITCONTROL);
    SelectObject(dc, of);
    DeleteObject(f1); DeleteObject(f2); DeleteObject(f3);
}

/* The frame rate for the corner (Display > Show frame rate): pictures in
 * the last half second, those between the game's frames (smooth_extra)
 * included, the game's own frames, and the longest of them. */
#define FPS_RING 120
static double fps_now, fps_shown, fps_worst_ms;
static int fps_extra;                            /* extra pictures so far in this half second */
static float fps_ring[FPS_RING];                 /* the last frames' times, ms */
static int fps_ring_at;
static void fps_frame(LONGLONG t, LONGLONG freq) {
    static LONGLONG from, last, worst;
    static int n;
    if (last && t - last > worst) worst = t - last;
    if (last) {
        fps_ring[fps_ring_at] = (float)((double)(t - last) * 1000.0 / (double)freq);
        fps_ring_at = (fps_ring_at + 1) % FPS_RING;
    }
    last = t;
    if (!from) { from = t; return; }
    n++;
    if (t - from >= freq / 2) {
        fps_now = (double)n * (double)freq / (double)(t - from);
        fps_shown = (double)(n + fps_extra) * (double)freq / (double)(t - from);
        fps_worst_ms = (double)worst * 1000.0 / (double)freq;
        from = t; n = 0; worst = 0; fps_extra = 0;
    }
}

static int cut_bars;                     /* a cutscene in widescreen: shown 4:3 */
static int cut_by_player;                /* the cutscene began with the player's button (picking up, checking): its messages are the player's */
static void draw_overlays(HDC dc) {
    RECT r;
    GetClientRect(hwnd, &r);
    int ch = r.bottom;
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    if (shell_mode() == SH_TITLE && !menu_open) shell_draw_title(dc);   /* the port's title menu (and its picture) */
    else if (shell_mode() == SH_TITLE && title_art_on()) {               /* (the settings open on the title: the picture behind them) */
        RECT ar;
        GetClientRect(hwnd, &ar);
        draw_title_art(dc, ar.right, ar.bottom);
    }
    if (!inv_shown() && shell_mode() != SH_TITLE) draw_hud(dc, dx, dy, dw, dh);   /* RESPeCt's HUD (inv.c) */
    if (inv_shown() && !menu_open) draw_inventory(dc);                 /* RESPeCt's inventory (inv.c) over everything */
    else if (!menu_open) draw_map_page(dc);                             /* (the game's map in RESPeCt's page: round its picture) */
    if (cut_bars && !menu_open) {            /* the game's cutscenes are made for 4:3: black at the sides */
        int bw = dw / 8;
        RECT a = {dx, dy, dx + bw, dy + dh}, b2 = {dx + dw - bw, dy, dx + dw, dy + dh};
        FillRect(dc, &a, (HBRUSH)GetStockObject(BLACK_BRUSH));
        FillRect(dc, &b2, (HBRUSH)GetStockObject(BLACK_BRUSH));
    }
    {   /* Capcom's debug menu asks for a gun's A and B: what does that here */
        extern int debug_menu_up(void);                         /* decomp/cheats.c */
        if (debug_menu_up() && !g_cfg.light_gun && !menu_open) {
            char l1[160], l2[160];
            const char *click = g_cfg.menu_mouse ? tr(" or left click") : "", *rclick = g_cfg.menu_mouse ? tr(" or right click") : "";
            snprintf(l1, sizeof l1, "A: %s%s      B: %s%s", tr(vk_name(bind_vk[ACT_CIRCLE][0])), click, tr(vk_name(bind_vk[ACT_CROSS][0])), rclick);
            snprintf(l2, sizeof l2, tr("Movies: %s      Any stage and room: hold %s, then the arrows"),
                     tr(vk_name(bind_vk[ACT_START][0])), tr(vk_name(bind_vk[ACT_R1][0])));
            int fh = ch / 30 < 13 ? 13 : ch / 30;
            HFONT f = CreateFontA(-fh, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
            HGDIOBJ of = SelectObject(dc, f);
            SetBkMode(dc, TRANSPARENT);
            RECT back = {dx, dy + dh - fh * 5 - fh / 2, dx + dw, dy + dh};   /* (over the picture's own "PUSH A B button") */
            FillRect(dc, &back, (HBRUSH)GetStockObject(BLACK_BRUSH));
            const char *ls[2] = {l1, l2};
            for (int i = 0; i < 2; i++) {
                RECT hr = {dx, dy + dh - fh * (5 - 2 * i), dx + dw, dy + dh - fh * (3 - 2 * i)};
                RECT hs = {hr.left + 2, hr.top + 2, hr.right + 2, hr.bottom + 2};
                SetTextColor(dc, RGB(0, 0, 0));
                draw_words(dc, ls[i], &hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                SetTextColor(dc, i ? RGB(200, 200, 200) : RGB(235, 235, 235));
                draw_words(dc, ls[i], &hr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            }
            SelectObject(dc, of);
            DeleteObject(f);
        }
    }
    if (ptr_show && !menu_open) {                /* the menu pointer: what can be clicked, then an arrow */
        extern int menu_mouse_zone(int i, int *x, int *y, int *w, int *h, int *label, int *hot);
        int zx, zy, zw, zh, lab, hot;
        HBRUSH dark = CreateSolidBrush(RGB(16, 20, 16)), dim = CreateSolidBrush(RGB(130, 140, 130));
        HBRUSH lit = CreateSolidBrush(RGB(110, 255, 110)), green = CreateSolidBrush(RGB(90, 255, 90));
        for (int i = 0; !inv_shown() && menu_mouse_zone(i, &zx, &zy, &zw, &zh, &lab, &hot); i++) {   /* (not over RESPeCt's inventory) */
            RECT zr = {dx + zx * dw / 320, dy + zy * dh / 240, dx + (zx + zw) * dw / 320, dy + (zy + zh) * dh / 240};
            if (!lab) continue;                      /* the game's own arrows and words: nothing drawn over them */
            if (lab) FillRect(dc, &zr, dark);
            FrameRect(dc, &zr, hot ? lit : dim);
            if (hot) { RECT in = {zr.left + 1, zr.top + 1, zr.right - 1, zr.bottom - 1}; FrameRect(dc, &in, lit); }
            int cx = (zr.left + zr.right) / 2, cy = (zr.top + zr.bottom) / 2, t = (zr.bottom - zr.top) * 3 / 10;
            POINT a[3];
            if (lab == 'L') { a[0] = (POINT){cx - t, cy}; a[1] = (POINT){cx + t, cy - t}; a[2] = (POINT){cx + t, cy + t}; }
            else if (lab == 'R') { a[0] = (POINT){cx + t, cy}; a[1] = (POINT){cx - t, cy - t}; a[2] = (POINT){cx - t, cy + t}; }
            else if (lab == 'U') { a[0] = (POINT){cx, cy - t}; a[1] = (POINT){cx - t, cy + t}; a[2] = (POINT){cx + t, cy + t}; }
            else if (lab == 'D') { a[0] = (POINT){cx, cy + t}; a[1] = (POINT){cx - t, cy - t}; a[2] = (POINT){cx + t, cy - t}; }
            if (lab == 'L' || lab == 'R' || lab == 'U' || lab == 'D') {
                HGDIOBJ ob = SelectObject(dc, green), op = SelectObject(dc, GetStockObject(NULL_PEN));
                Polygon(dc, a, 3);
                SelectObject(dc, ob);
                SelectObject(dc, op);
            } else if (lab == 'O' || lab == 'B') {
                HFONT zf = CreateFontA(-(zr.bottom - zr.top) * 6 / 10, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
                HGDIOBJ of = SelectObject(dc, zf);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, hot ? RGB(170, 255, 170) : RGB(120, 255, 120));
                draw_words(dc, lab == 'O' ? "OK" : "Back", &zr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dc, of);
                DeleteObject(zf);
            }
        }
        DeleteObject(dark); DeleteObject(dim); DeleteObject(lit); DeleteObject(green);
        int px = dx + (int)(ptr_x * dw / 320.0), py = dy + (int)(ptr_y * dh / 240.0);
        int n = dh / 22 < 14 ? 14 : dh / 22;
        POINT a[4] = {{px, py}, {px, py + n}, {px + n * 3 / 10, py + n * 7 / 10}, {px + n * 7 / 10, py + n * 7 / 10}};
        HGDIOBJ ob = SelectObject(dc, GetStockObject(WHITE_BRUSH)), op = SelectObject(dc, GetStockObject(BLACK_PEN));
        Polygon(dc, a, 4);
        SelectObject(dc, ob);
        SelectObject(dc, op);
    }
    if (g_cfg.show_fps && fps_now > 0) {
        char s[80];
        if (fps_shown > fps_now + 1) snprintf(s, sizeof s, "%.0f fps  (%s %.0f, %.1f ms)", fps_shown, tr("game"), fps_now, fps_worst_ms);
        else snprintf(s, sizeof s, "%.0f fps  %.1f ms", fps_now, fps_worst_ms);
        int fh = ch / 36 < 12 ? 12 : ch / 36;
        HFONT f = CreateFontA(-fh, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        HGDIOBJ of = SelectObject(dc, f);
        SetBkMode(dc, TRANSPARENT);
        RECT fr = {dx, dy + fh / 2, dx + dw - fh, dy + fh * 3};
        RECT fs = {fr.left + 2, fr.top + 2, fr.right + 2, fr.bottom + 2};
        SetTextColor(dc, RGB(0, 0, 0));
        draw_words(dc, s, &fs, DT_RIGHT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
        SetTextColor(dc, RGB(235, 235, 235));
        draw_words(dc, s, &fr, DT_RIGHT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, of);
        DeleteObject(f);
        if (g_cfg.frame_graph) {
            /* the graph: a bar a frame, 50 ms the full height, a line at
             * full speed (16.7 ms) */
            int gw = fh * 10, gh = fh * 3, gx = dx + dw - fh * 11, gy = dy + fh * 2;
            RECT bg = {gx, gy, gx + gw, gy + gh};
            FillRect(dc, &bg, (HBRUSH)GetStockObject(BLACK_BRUSH));
            HBRUSH ok = CreateSolidBrush(RGB(110, 210, 120)), slow = CreateSolidBrush(RGB(235, 200, 80)),
                   bad = CreateSolidBrush(RGB(235, 90, 70)), line = CreateSolidBrush(RGB(235, 235, 235));
            for (int i = 0; i < FPS_RING; i++) {
                float ms = fps_ring[(fps_ring_at + i) % FPS_RING];
                int h = (int)(ms * (float)gh / 50.0f);
                if (h > gh) h = gh;
                if (h < 1) continue;
                int x0 = gx + i * gw / FPS_RING, x1 = gx + (i + 1) * gw / FPS_RING;
                RECT bar = {x0, gy + gh - h, x1 > x0 ? x1 : x0 + 1, gy + gh};
                FillRect(dc, &bar, ms > 25.0f ? bad : ms > 18.5f ? slow : ok);
            }
            int ly = gy + gh - (int)(16.7f * (float)gh / 50.0f);
            RECT lr = {gx, ly, gx + gw, ly + 1};
            FillRect(dc, &lr, line);
            DeleteObject(ok); DeleteObject(slow); DeleteObject(bad); DeleteObject(line);
        }
    }
    {   /* the fast-forward hint */
        const char *hint = NULL;
        if (g_cfg.fast_forward_hint && !g_cfg.skip_cutscenes && !menu_open && cutscene_frames > 90 && !ff_held()) {
            static char pad_hint[48];
            snprintf(pad_hint, sizeof pad_hint, tr("Hold %s to fast-forward"), ff_button_label());
            hint = pad_ok && *ff_button_label() ? pad_hint : "Hold Space to fast-forward";
        }
        if (hint) {
            int fh = ch / 26 < 14 ? 14 : ch / 26;
            HFONT f = CreateFontA(-fh, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
            HGDIOBJ of = SelectObject(dc, f);
            SetBkMode(dc, TRANSPARENT);
            RECT hr = {dx, dy + dh - fh * 3, dx + dw, dy + dh - fh};
            RECT sh = {hr.left + 2, hr.top + 2, hr.right + 2, hr.bottom + 2};
            SetTextColor(dc, RGB(0, 0, 0));
            draw_words(dc, hint, &sh, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SetTextColor(dc, RGB(240, 220, 160));
            draw_words(dc, hint, &hr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dc, of);
            DeleteObject(f);
        }
    }
    {   /* the mods' captions over the game's picture words (captions.c) */
        GpuDisplay gd;
        gpu_display(&gd);
        const Caption *cs;
        int n = caption_shown(gd.x, gd.y, &cs);
        for (int i = 0; i < n; i++) {
            const Caption *c = &cs[i];
            int a = c->bright > 128 ? 128 : c->bright;
            if (a < 40) continue;                    /* faded out with the menu */
            RECT box = {dx + (int)(c->x * dw) - 1, dy + (int)(c->y * dh) - 1,
                        dx + (int)((c->x + c->w) * dw) + 1, dy + (int)((c->y + c->h) * dh) + 1};
            if (box.right <= box.left || box.bottom <= box.top) continue;
            int br = c->r * a / 128, bgc = c->g * a / 128, bb = c->b * a / 128;   /* the picture's own background there */
            HBRUSH bg = CreateSolidBrush(RGB(br, bgc, bb));
            FillRect(dc, &box, bg);                  /* over the English word */
            DeleteObject(bg);
            wchar_t w[128];
            int wl = MultiByteToWideChar(CP_UTF8, 0, c->text, -1, w, 128);
            if (wl <= 1) continue;
            int fh = (box.bottom - box.top) * 9 / 10;
            HFONT f = NULL;
            for (; fh >= 6; fh -= fh / 10 + 1) {     /* as big as fits */
                if (f) DeleteObject(f);
                f = CreateFontA(-fh, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
                HGDIOBJ o = SelectObject(dc, f);
                SIZE sz;
                GetTextExtentPoint32W(dc, w, wl - 1, &sz);
                SelectObject(dc, o);
                if (sz.cx <= box.right - box.left) break;
            }
            HGDIOBJ of = SelectObject(dc, f);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(c->tr * a / 128, c->tg * a / 128, c->tb * a / 128));   /* the picture's own word colour */
            DrawTextW(dc, w, wl - 1, &box, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(dc, of);
            DeleteObject(f);
        }
    }
    if (toast[0] && GetTickCount() < toast_until) {
        int fh = ch / 28 < 14 ? 14 : ch / 28;
        HFONT f = CreateFontA(-fh, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        HGDIOBJ of = SelectObject(dc, f);
        SetBkMode(dc, TRANSPARENT);
        RECT r = {dx + fh, dy + fh, dx + dw - fh, dy + fh * 5};   /* (a long one goes on over more lines) */
        RECT sh = {r.left + 2, r.top + 2, r.right + 2, r.bottom + 2};
        SetTextColor(dc, RGB(0, 0, 0));
        draw_words(dc, toast, &sh, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
        SetTextColor(dc, RGB(235, 235, 235));
        draw_words(dc, toast, &r, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(dc, of);
        DeleteObject(f);
    }
    if (shell_mode() == SH_PAUSE && !menu_open) shell_draw_pause(dc);
    draw_popup(dc);
}

static void paint(HDC dc);
static void save_settings(void);
/* F2: HD textures on/off (remembered in resurv.ini). */
static void toggle_hd_textures(void) {
    if (!texpack_loaded()) { show_toast("No HD texture pack found next to the game"); return; }
    g_cfg.hd_textures = !g_cfg.hd_textures;
    g_hd_textures = g_cfg.hd_textures;
    save_settings();
    show_toast(g_hd_textures ? "HD textures on" : "HD textures off");
}
static int menu_message(UINT msg, WPARAM wp, LPARAM lp);
static void menu_toggle(void);

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (menu_open && menu_message(msg, wp, lp)) return 0;
    switch (msg) {
    case WM_CLOSE: quit = 1; return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (!gpu_show(menu_open)) paint_whole(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR:
        /* light gun: the cursor is its sight (or hidden) */
        if (g_cfg.light_gun && captured && LOWORD(lp) == HTCLIENT) {
            SetCursor(g_cfg.light_gun_sight ? LoadCursor(NULL, IDC_CROSS) : NULL);
            return TRUE;
        }
        break;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) set_capture(0);
        return 0;
    case WM_LBUTTONDOWN: {
        if (!captured && !menu_open) { set_capture(1); return 0; }
        break;
    }
    case WM_SIZE: case WM_MOVE:
        if (captured) { captured = 0; set_capture(1); }
        break;
    case WM_SYSKEYDOWN:
        if (wp == VK_RETURN && (lp & (1 << 29))) { toggle_fullscreen(); return 0; }
        break;
    case WM_SYSCOMMAND:
        /* Alt (or F10) alone: no window menu to open, and it would hold the
         * keys until the next one (Alt can be a game key: strafe) */
        if ((wp & 0xFFF0) == SC_KEYMENU && lp == 0) return 0;
        break;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE && !menu_open && !(lp & (1 << 30))) {   /* playing: the pause menu (again: closed); otherwise the settings */
            if (shell_mode() == SH_PAUSE) shell_close();
            else if (inv_shown()) inv_back();        /* (RESPeCt's inventory: back, or close it) */
            else if (inv_status_page()) { shell_inject = 4; shell_inject_bits = PS_SQUARE; inv_page_back(); }   /* (its File or Map page: the game's back) */
            else if (MEM_R32(0x8006C118) == 6 && shell_mode() == SH_OFF) shell_open_pause();
            else if (shell_back()) {}                /* (the title: back from New Game's difficulty) */
            else menu_toggle();
        }
        if (wp == VK_F11) toggle_fullscreen();
        if (wp == VK_F1 && !menu_open) menu_toggle();
        if (wp == VK_F3 && !(lp & (1 << 30))) open_achievements();
        if (wp == VK_F5) quick_save();
        if (wp == VK_F6) step_slot(-1);
        if (wp == VK_F7) step_slot(1);
        if (wp == VK_F9) quick_load();
        if (wp == VK_F2 && !(lp & (1 << 30))) toggle_hd_textures();
        if (wp == VK_F12 && !(lp & (1 << 30))) screenshot(hwnd);
        if (wp == VK_F8 && !(lp & (1 << 30))) capture_key();
        break;
    case WM_MOUSEWHEEL:
        /* wheel up: previous weapon, down: next (as in most shooters) */
        if (captured && game_player_in_control())
            g_weapon_request = (short)HIWORD(wp) > 0 ? 11 : 10;
        else if (captured) menu_wheel += (short)HIWORD(wp) > 0 ? 1 : -1;    /* a list in the menus */
        return 0;
    case WM_INPUT: {
        RAWINPUT ri;
        UINT sz = sizeof ri;
        if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &ri, &sz, sizeof ri.header) != (UINT)-1 &&
            ri.header.dwType == RIM_TYPEMOUSE && captured && !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            pending_dx += ri.data.mouse.lLastX;
            pending_dy += ri.data.mouse.lLastY;
        }
        break;
    }
    }
    return DefWindowProc(h, msg, wp, lp);
}

static void pump(void) {
    log_beat();
    MSG m;
    while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessage(&m);
    }
}

static int key_down(int vk) { return vk && (GetAsyncKeyState(vk) & 0x8000) != 0; }

/* Mouse motion scaled by the sensitivity, keeping the fractions so slow
 * movements aren't lost. 1.0 = 2 heading units (0.18 degrees) per count. */
static double frac_x, frac_y;
static int scaled(double *frac, double v) {
    *frac += v;
    double w = floor(*frac);
    *frac -= w;
    return (int)w;
}

/* Menu cursor from the mouse: every menu_mouse_step counts of motion taps
 * the d-pad (held 2 frames, released 2). */
static int menu_acc_x, menu_acc_y, menu_tap_x, menu_tap_y;
static uint16_t menu_bits_x, menu_bits_y;

static uint16_t menu_taps(int dx, int dy) {
    int step = g_cfg.menu_mouse_step;
    menu_acc_x += dx;
    menu_acc_y += dy;
    if (menu_acc_x > 3 * step) menu_acc_x = 3 * step;
    if (menu_acc_x < -3 * step) menu_acc_x = -3 * step;
    if (menu_acc_y > 3 * step) menu_acc_y = 3 * step;
    if (menu_acc_y < -3 * step) menu_acc_y = -3 * step;
    if (menu_tap_x == 0 && (menu_acc_x >= step || menu_acc_x <= -step)) {
        menu_bits_x = menu_acc_x > 0 ? PS_RIGHT : PS_LEFT;
        menu_acc_x += menu_acc_x > 0 ? -step : step;
        menu_tap_x = 4;
    }
    if (menu_tap_y == 0 && (menu_acc_y >= step || menu_acc_y <= -step)) {
        menu_bits_y = menu_acc_y > 0 ? PS_DOWN : PS_UP;
        menu_acc_y += menu_acc_y > 0 ? -step : step;
        menu_tap_y = 4;
    }
    uint16_t b = 0;
    if (menu_tap_x) { if (menu_tap_x > 2) b |= menu_bits_x; menu_tap_x--; }
    if (menu_tap_y) { if (menu_tap_y > 2) b |= menu_bits_y; menu_tap_y--; }
    return b;
}

static int any_key_pressed;
/* ------------------------------------------------------------ controller
 * XInput (Xbox controllers; PlayStation and other controllers through
 * Steam Input or similar). Left stick and d-pad: the d-pad (walk, strafe,
 * menu cursor); right stick: look, as mouse motion; buttons as resurv.ini's
 * [controller] section says. The XInput DLL is loaded when there is one. */
typedef DWORD (WINAPI *XInputGetStateFn)(DWORD, XINPUT_STATE *);
static XInputGetStateFn xinput_get;
static int pad_slot = -1;
static DWORD pad_next_scan;
static double pad_fx, pad_fy;
static uint32_t pad_prev;                  /* last frame's buttons (for presses) */
static LARGE_INTEGER pad_last;

static XINPUT_STATE pad_st;                /* this frame's controller state (pad_update) */
static int pad_sprint;                     /* sprint toggled on (L3), until the player stops */
static int menu_pad_fresh;                 /* the panel just opened: buttons held then don't count */

static int pad_poll(XINPUT_STATE *st) {
    if (!g_cfg.pad_enabled) { pad_slot = -1; return 0; }
    if (!xinput_get) {
        static int tried;
        if (tried) return 0;
        tried = 1;
        const char *dlls[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
        for (int i = 0; i < 3 && !xinput_get; i++) {
            HMODULE m = LoadLibraryA(dlls[i]);
            if (m) xinput_get = (XInputGetStateFn)(void (*)(void))GetProcAddress(m, "XInputGetState");
        }
        if (!xinput_get) return 0;
    }
    if (pad_slot >= 0) {
        if (xinput_get((DWORD)pad_slot, st) == ERROR_SUCCESS) return 1;
        pad_slot = -1;
        show_toast("Controller disconnected");
    }
    DWORD now = GetTickCount();                 /* looking for one is slow: now and then */
    if ((int32_t)(now - pad_next_scan) < 0) return 0;
    pad_next_scan = now + 2000;
    for (int i = 0; i < 4; i++)
        if (xinput_get((DWORD)i, st) == ERROR_SUCCESS) {
            pad_slot = i;
            show_toast("Controller connected");
            return 1;
        }
    return 0;
}

/* Vibration: the game's (sio.c, plat_rumble), on the controller while it's
 * being played (not with the window in the background or the F1 panel
 * open). Motor 0, the DualShock's small one, is the controller's
 * high-frequency motor; motor 1, the large one, its low-frequency motor. */
typedef DWORD (WINAPI *XInputSetStateFn)(DWORD, XINPUT_VIBRATION *);
static XInputSetStateFn xinput_set;
static int rumble_level[2], rumble_held[2];
static LONGLONG rumble_until[2];              /* a buzz lasts at least this long (QPC) */

/* The game's buzzes are short (a shot: 1 to 3 vertical blanks, 16-50 ms,
 * depending on where in its 30 fps frame it falls). A DualShock's motors
 * answer that fast; a PC controller's take 30-50 ms to spin up, so the
 * short ones were hardly felt and the long ones were: uneven. Each buzz
 * runs for at least RUMBLE_MIN_MS, so every one is felt alike. */
#define RUMBLE_MIN_MS 90
void plat_rumble(int motor, int level) {
    int m = motor != 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (level) {
        if (!rumble_level[m] || level > rumble_held[m]) rumble_held[m] = level;
        if (!rumble_level[m]) rumble_until[m] = now.QuadPart + qpf.QuadPart * RUMBLE_MIN_MS / 1000;
    }
    rumble_level[m] = level;
}

static void rumble_apply(void) {
    static int sent_slot = -1;
    static WORD sent_l, sent_r;
    if (!xinput_set) {
        static int tried;
        if (tried) return;
        tried = 1;
        const char *dlls[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
        for (int i = 0; i < 3 && !xinput_set; i++) {
            HMODULE m = LoadLibraryA(dlls[i]);
            if (m) xinput_set = (XInputSetStateFn)(void (*)(void))GetProcAddress(m, "XInputSetState");
        }
        if (!xinput_set) return;
    }
    WORD l = 0, r = 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    int lv[2];
    for (int m = 0; m < 2; m++) {               /* on, or still within its least time */
        lv[m] = rumble_level[m] ? rumble_level[m] : now.QuadPart < rumble_until[m] ? rumble_held[m] : 0;
        if (!lv[m]) rumble_held[m] = 0;
    }
    if (pad_ok && !menu_open && !quit && g_cfg.pad_vibration > 0) {
        r = lv[0] ? (WORD)(65535 * g_cfg.pad_vibration / 100) : 0;
        l = (WORD)(lv[1] * 257 * g_cfg.pad_vibration / 100);
    }
    if (sent_slot >= 0 && sent_slot != pad_slot && (sent_l || sent_r)) {   /* a pad gone: stop the old slot */
        XINPUT_VIBRATION z = {0, 0};
        xinput_set((DWORD)sent_slot, &z);
        sent_l = sent_r = 0;
    }
    if (pad_slot < 0) { sent_slot = -1; return; }
    if (sent_slot == pad_slot && l == sent_l && r == sent_r) return;
    XINPUT_VIBRATION v = {l, r};
    xinput_set((DWORD)pad_slot, &v);
    sent_slot = pad_slot;
    sent_l = l;
    sent_r = r;
}

static void pad_update(void) {
    pad_ok = GetForegroundWindow() == hwnd && pad_poll(&pad_st);
    if (!pad_ok) memset(&pad_st, 0, sizeof pad_st);
    static int said;
    if (GetForegroundWindow() == hwnd && said != pad_ok) {
        said = pad_ok;
        if (pad_ok) rt_log("controller: connected (XInput %d)", pad_slot + 1);
        else rt_log("controller: gone");
    }
    rumble_apply();
}

static int pad_down(WORD b) { return pad_ok && (pad_st.Gamepad.wButtons & b) != 0; }

/* The controller buttons, as XInput has them (PADB_ order). */
static const WORD pad_xb[PADB_COUNT] = {XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
                                        XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, 0, 0,
                                        XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_LEFT_THUMB,
                                        XINPUT_GAMEPAD_RIGHT_THUMB};

/* Fast-forward held: Space, or a controller button set to fast_forward
 * (Y unless changed). */
static int ff_held(void) {
    if (GetForegroundWindow() == hwnd && key_down(VK_SPACE)) return 1;
    if (!pad_ok) return 0;
    for (int i = 0; i < PADB_COUNT; i++) {
        if (strcmp(g_cfg.pad_bind[i], "fast_forward")) continue;
        if (pad_xb[i] && pad_down(pad_xb[i])) return 1;
        if (i == PADB_LT && pad_st.Gamepad.bLeftTrigger > 64) return 1;
        if (i == PADB_RT && pad_st.Gamepad.bRightTrigger > 64) return 1;
    }
    return 0;
}

/* The controller button that fast-forwards, for the hint ("" if none). */
static const char *ff_button_label(void) {
    static const char *label[PADB_COUNT] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Back", "Start", "L3", "R3"};
    for (int i = 0; i < PADB_COUNT; i++)
        if (!strcmp(g_cfg.pad_bind[i], "fast_forward")) return label[i];
    return "";
}

/* A stick, -1..1 each way, past the dead zone (radial), with a curve for
 * fine aiming near the centre. */
static void pad_stick(int sx, int sy, double *ox, double *oy, int curve) {
    double x = sx / 32767.0, y = sy / 32767.0;
    double m = sqrt(x * x + y * y), dz = g_cfg.pad_deadzone / 100.0;
    if (m <= dz) { *ox = *oy = 0; return; }
    double k = (m > 1 ? 1 : m) - dz;
    k /= 1 - dz;
    if (curve) k = k * k;
    *ox = x / m * k;
    *oy = y / m * k;
}

/* Pad bits, look motion and actions from the controller this frame. */
static int strafe_pad, strafe_key;          /* the strafe button held (#26: the light gun's left and right strafe) */
static uint16_t pad_input(int playing, int *fire, double *look_dx, double *look_dy) {
    *fire = 0;
    *look_dx = *look_dy = 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double dt = pad_last.QuadPart ? (double)(now.QuadPart - pad_last.QuadPart) / (double)qpf.QuadPart : 0;
    pad_last = now;
    if (dt > 0.05) dt = 0.05;
    if (!pad_ok) { pad_prev = 0; pad_sprint = 0; return 0; }
    const XINPUT_GAMEPAD *g = &pad_st.Gamepad;
    uint32_t down = 0;                          /* bit per PADB_ */
    for (int i = 0; i < PADB_COUNT; i++)
        if (pad_xb[i] && (g->wButtons & pad_xb[i])) down |= 1u << i;
    if (g->bLeftTrigger > 64) down |= 1u << PADB_LT;
    if (g->bRightTrigger > 64) down |= 1u << PADB_RT;
    uint32_t pressed = down & ~pad_prev;
    pad_prev = down;
    uint16_t b = 0;
    if (g->wButtons & XINPUT_GAMEPAD_DPAD_UP) b |= PS_UP;
    if (g->wButtons & XINPUT_GAMEPAD_DPAD_DOWN) b |= PS_DOWN;
    if (g->wButtons & XINPUT_GAMEPAD_DPAD_LEFT) b |= PS_LEFT;
    if (g->wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) b |= PS_RIGHT;
    double lx, ly, rx, ry;
    pad_stick(g->sThumbLX, g->sThumbLY, &lx, &ly, 0);
    if (ly > 0.45) b |= PS_UP;
    if (ly < -0.45) b |= PS_DOWN;
    if (lx < -0.45) b |= PS_LEFT;
    if (lx > 0.45) b |= PS_RIGHT;
    for (int i = 0; i < PADB_COUNT; i++) {
        if (!(down & (1u << i))) continue;
        const char *a = g_cfg.pad_bind[i];
        int press = (pressed >> i) & 1;
        if (!strcmp(a, "cross")) b |= PS_CROSS;
        else if (!strcmp(a, "square")) b |= PS_SQUARE;
        else if (!strcmp(a, "circle")) b |= PS_CIRCLE;
        else if (!strcmp(a, "triangle")) b |= PS_TRIANGLE;
        else if (!strcmp(a, "start")) b |= PS_START;
        else if (!strcmp(a, "select")) b |= PS_SELECT;
        else if (!strcmp(a, "r1")) b |= PS_R1;
        else if (!strcmp(a, "l2")) b |= PS_L2;
        else if (!strcmp(a, "r2")) b |= PS_R2;
        else if (!strcmp(a, "quick_search")) b |= g_action_bits[ACT_QUICK_SEARCH];
        else if (!strcmp(a, "sprint")) { if (press) pad_sprint = !pad_sprint; }
        else if (!strcmp(a, "fire")) *fire = 1;
        else if (!strcmp(a, "reload")) { if (press && playing) g_reload_request = 1; }
        else if (!strcmp(a, "next_weapon")) { if (press && playing) g_weapon_request = 10; }
        else if (!strcmp(a, "prev_weapon")) { if (press && playing) g_weapon_request = 11; }
        else if (!strcmp(a, "strafe")) strafe_pad = 1;
    }
    /* sprint toggle: on until the player stops moving */
    {
        static int moved;
        if (!pad_sprint) moved = 0;
        else if (b & (PS_UP | PS_DOWN | PS_LEFT | PS_RIGHT)) { b |= g_action_bits[ACT_SPRINT]; moved = 1; }
        else if (moved) pad_sprint = 0;
    }
    if (playing) {
        pad_stick(g->sThumbRX, g->sThumbRY, &rx, &ry, 1);
        double units = 4096.0 / 360.0 * dt;     /* game heading units per degree, this frame */
        *look_dx = rx * g_cfg.pad_look_speed * units;
        *look_dy = -ry * g_cfg.pad_look_speed_y * units * (g_cfg.pad_invert_y ? -1 : 1);
    }
    if (b || down) any_key_pressed = 1;
    return b;
}

extern int g_cheat_god, g_cheat_infinite_ammo, g_cheat_no_reload;   /* decomp/cheats.c */
static int reload_was_down, digit_was_down[10];

/* A number key bound to an action does that instead of picking a weapon. */
static int digit_bound(int d) {
    for (int a = 0; a < ACT_COUNT; a++)
        for (int k = 0; k < MAX_KEYS_PER_ACTION; k++)
            if (bind_vk[a][k] == '0' + d) return 1;
    return 0;
}

/* Light gun: where the cursor is in the game's 320x240 picture (off
 * screen outside it, or while the mouse isn't the game's), the left button
 * the trigger. Walking is the trigger pulled off screen, so the right
 * button and forward do that; left and right are A and B, Start both (the
 * status screen), Select both with the trigger (the map). */
static void gun_input(uint16_t b) {
    int on = captured && !suppress_keys && !menu_open;
    int x = -1, y = -1;
    POINT p;
    if (on && GetCursorPos(&p) && ScreenToClient(hwnd, &p)) {
        int px, py, pw, ph;
        picture_area(&px, &py, &pw, &ph);   /* (widescreen too: the game's 320 across it) */
        if (p.x >= px && p.x < px + pw && p.y >= py && p.y < py + ph) {
            x = (p.x - px) * 320 / pw;
            y = (p.y - py) * 240 / ph;
        }
    }
    /* Move while aiming (#26): in play the directions (and sprint) walk and
     * turn (player.c) instead of being the trigger off screen, A and B. */
    int moving = on && g_cfg.light_gun_move && game_player_in_control();
    g_input.gun_move = moving ? (uint16_t)((b & (PS_UP | PS_DOWN | PS_LEFT | PS_RIGHT | PS_CROSS)) |
                                           (strafe_key || strafe_pad ? 0x0100 : 0)) : 0;   /* (L2's bit: strafe) */
    if (moving) b &= (uint16_t)~(PS_UP | PS_LEFT | PS_RIGHT);
    int walk = on && ((g_cfg.light_gun_right_walk && key_down(VK_RBUTTON)) || (b & (PS_UP | PS_SELECT)));
    g_input.gun_trigger = (on && key_down(VK_LBUTTON)) || walk;
    g_input.gun_x = walk ? -1 : x;
    g_input.gun_y = walk ? -1 : y;
    g_input.gun_a = on && (b & (PS_LEFT | PS_START | PS_SELECT));
    g_input.gun_b = on && (b & (PS_RIGHT | PS_START | PS_SELECT));
}

static void read_input(void) {
    uint16_t b = 0;
    int focused = GetForegroundWindow() == hwnd;
    int playing = game_player_in_control();
    int menu = g_cfg.menu_mouse && !playing && !g_cfg.light_gun;
    long dx = pending_dx, dy = pending_dy;
    pending_dx = pending_dy = 0;
    if (focused) {
        for (int a = 0; a < ACT_COUNT; a++)
            for (int k = 0; k < MAX_KEYS_PER_ACTION; k++) {
                int vk = bind_vk[a][k];
                if (!vk || (menu && is_mouse_vk(vk)) || !key_down(vk)) continue;
                b |= g_action_bits[a];
            }
    }
    /* Reload isn't a pad button: a press asks the port to reload. */
    int reload_down = 0;
    if (focused)
        for (int k = 0; k < MAX_KEYS_PER_ACTION; k++)
            if (bind_vk[ACT_RELOAD][k] && key_down(bind_vk[ACT_RELOAD][k])) reload_down = 1;
    if (reload_down && !reload_was_down && playing && !suppress_keys) g_reload_request = 1;
    strafe_key = strafe_pad = 0;
    if (focused && !suppress_keys)
        for (int k = 0; k < MAX_KEYS_PER_ACTION; k++) {
            int vk = bind_vk[ACT_STRAFE][k];
            if (vk && (!is_mouse_vk(vk) || captured) && key_down(vk)) strafe_key = 1;
        }
    reload_was_down = reload_down;
    /* 1-9: the nth weapon in the inventory */
    for (int d = 1; d <= 9; d++) {
        int down = focused && key_down('0' + d) && !digit_bound(d);
        if (down && !digit_was_down[d] && playing && !suppress_keys) g_weapon_request = d;
        digit_was_down[d] = down;
    }
    if (suppress_keys) {                     /* keys (or buttons) still held from the settings panel */
        if (b || key_down(VK_LBUTTON) || key_down(VK_RBUTTON) || (pad_ok && (pad_st.Gamepad.wButtons || pad_st.Gamepad.bLeftTrigger > 64 ||
                                                                            pad_st.Gamepad.bRightTrigger > 64))) { b = 0; dx = dy = 0; }
        else suppress_keys = 0;
    }
    int pad_fire = 0;
    double pad_dx = 0, pad_dy = 0;
    if (focused && !suppress_keys) b |= pad_input(playing, &pad_fire, &pad_dx, &pad_dy);
    if (b) any_key_pressed = 1;
    g_input.gun = g_cfg.light_gun;
    if (g_input.gun) gun_input(b);
    g_input.mouse_present = 1;
    if (menu) {
        ptr_show = 0;
        if (captured) {
            /* a screen with a layout (decomp/menu_mouse.c): a pointer, the
             * game's cursor follows it; elsewhere movement taps the d-pad */
            extern int menu_mouse(int x, int y, int left, int right, int wheel, uint16_t *bits);
            int ax, ay, aw, ah;
            uint16_t mb = 0;
            picture_area(&ax, &ay, &aw, &ah);
            if (aw > 0 && ah > 0) { ptr_x += dx * 320.0 / aw; ptr_y += dy * 240.0 / ah; }
            double lx = 0, hx = 319, ly = 0, hy = 239;
            int wcw, wch, mx0, my0, mw0, mh0;
            window_size(&wcw, &wch);
            int map_page = aw > 0 && ah > 0 && inv_map_area(wcw, wch, g_widescreen, &mx0, &my0, &mw0, &mh0);
            if (map_page) {                      /* (the map in RESPeCt's page: the pointer goes out to its tabs) */
                lx = -ax * 320.0 / aw; hx = (wcw - ax) * 320.0 / aw - 1;
                ly = -ay * 240.0 / ah; hy = (wch - ay) * 240.0 / ah - 1;
            }
            if (ptr_x < lx) ptr_x = lx;
            if (ptr_x > hx) ptr_x = hx;
            if (ptr_y < ly) ptr_y = ly;
            if (ptr_y > hy) ptr_y = hy;
            static int map_left_was;
            int map_out = map_page && (ptr_x < 0 || ptr_x > 319 || ptr_y < 0 || ptr_y > 239);
            if (map_page) {
                int l = key_down(VK_LBUTTON);
                if (inv_map_pointer(ax + (int)(ptr_x * aw / 320.0), ay + (int)(ptr_y * ah / 240.0), map_out && l && !map_left_was)) {
                    shell_inject = 4; shell_inject_bits = PS_SQUARE; inv_page_back();   /* (a tab: the game's back, then that page) */
                }
                map_left_was = l;
            }
            if (map_out) ptr_show = 1;               /* (outside the game's picture: nothing of the game's there) */
            else if (shell_mode() == SH_TITLE) ptr_show = !shell_title_leaving();   /* (the port's title menu: below; fading out, no pointer) */
            else if (inv_shown()) ptr_show = 1;                                /* (RESPeCt's inventory: below) */
            else if (menu_mouse((int)ptr_x, (int)ptr_y, key_down(VK_LBUTTON), key_down(VK_RBUTTON), menu_wheel, &mb)) {
                b |= mb;
                ptr_show = 1;
                menu_acc_x = menu_acc_y = 0;
            } else {
                b |= menu_taps((int)dx, (int)dy);
                /* (Capcom's debug menu: its A and B, the pad's Circle and Cross) */
                extern int debug_menu_up(void);                 /* decomp/cheats.c */
                if (key_down(VK_LBUTTON)) b |= debug_menu_up() ? PS_CIRCLE : PS_CROSS;
                if (key_down(VK_RBUTTON)) b |= debug_menu_up() ? PS_CROSS : PS_SQUARE;
            }
        }
        inv_wheel = menu_wheel;
        menu_wheel = 0;
        g_input.mouse_left = g_input.mouse_right = 0;
        g_input.mouse_dx = g_input.mouse_dy = 0;
        g_input.look_dx = g_input.look_dy = 0;
        frac_x = frac_y = 0;
    } else {
        menu_acc_x = menu_acc_y = 0;
        ptr_show = menu_wheel = 0;
        g_input.mouse_left = (captured && !suppress_keys && !g_cfg.light_gun && key_down(VK_LBUTTON)) || pad_fire;
        g_input.mouse_right = 0;
        int mx = scaled(&frac_x, dx * 2.0 * g_cfg.sens_x) + scaled(&pad_fx, pad_dx);
        int my = scaled(&frac_y, dy * 2.0 * g_cfg.sens_y * (g_cfg.invert_y ? -1 : 1)) + scaled(&pad_fy, pad_dy);
        g_input.mouse_dx += mx;
        g_input.mouse_dy += my;
        g_input.look_dx += mx;
        g_input.look_dy += my;
    }
    if (shell_inject > 0) { b |= (uint16_t)shell_inject_bits; shell_inject--; }
    if (inv_shown()) {                       /* RESPeCt's inventory (inv.c): it takes the input; the game what it lets through */
        uint16_t ib = b;
        if (focused && (key_down(VK_RETURN) || key_down(VK_SPACE))) ib = (uint16_t)((ib & ~PS_START) | PS_CROSS);   /* (Enter: use / equip here; Tab still closes) */
        if (focused && key_down('C')) ib |= PS_SQUARE;   /* combine */
        if (focused && key_down('X')) ib |= PS_TRIANGLE; /* check */
        InvInput in = {(uint16_t)(suppress_keys ? 0 : ib), -1, -1, 0, 0, inv_wheel};
        if (captured) {
            int dx2, dy2, dw2, dh2;
            picture_area(&dx2, &dy2, &dw2, &dh2);
            in.x = dx2 + (int)(ptr_x * dw2 / 320.0);
            in.y = dy2 + (int)(ptr_y * dh2 / 240.0);
            in.left = key_down(VK_LBUTTON);
            in.right = key_down(VK_RBUTTON);
        }
        inv_input(&in);
        b = inv_game_pad(b);
    }
    b = inv_pad_latch(b);
    inv_wheel = 0;
    if (shell_mode() == SH_TITLE) {          /* the port's title menu (shell.c): it takes the input, the game none */
        static int left_was;
        int left = captured && key_down(VK_LBUTTON);
        int a = shell_input(suppress_keys ? 0 : b, captured ? shell_title_hover() : -1, left && !left_was && !suppress_keys);
        left_was = left;
        b = 0;
        if (a != SA_NONE) suppress_keys = 1;
        shell_do(a);
    }
    {   /* the in-game options: the key that opens them closes them too (decomp/menu_mouse.c) */
        extern void option_close_request(void);
        extern uint16_t option_close_pad(void);
        static int sel_was;
        int sel = (b & PS_SELECT) != 0;
        if (sel && !sel_was) option_close_request();
        sel_was = sel;
        b |= option_close_pad();
    }
    g_input.buttons = b;
    /* Don't build up a backlog of motion the game hasn't read. */
    if (g_input.mouse_dx > 512) g_input.mouse_dx = 512;
    if (g_input.mouse_dx < -512) g_input.mouse_dx = -512;
    if (g_input.mouse_dy > 512) g_input.mouse_dy = 512;
    if (g_input.mouse_dy < -512) g_input.mouse_dy = -512;
    if (g_input.look_dx > 1024) g_input.look_dx = 1024;
    if (g_input.look_dx < -1024) g_input.look_dx = -1024;
    if (g_input.look_dy > 1024) g_input.look_dy = 1024;
    if (g_input.look_dy < -1024) g_input.look_dy = -1024;
}

/* FPS turning, when the game takes the mouse's motion for its frame: raw
 * input that came in since this vblank's read_input, so a movement doesn't
 * wait up to a vblank for the next one. */
void plat_poll_look(void) {
    if (!captured || menu_open || suppress_keys) return;
    MSG m;
    while (PeekMessage(&m, hwnd, WM_INPUT, WM_INPUT, PM_REMOVE)) DispatchMessage(&m);
    long dx = pending_dx, dy = pending_dy;
    if (!dx && !dy) return;
    pending_dx = pending_dy = 0;
    int mx = scaled(&frac_x, dx * 2.0 * g_cfg.sens_x);
    int my = scaled(&frac_y, dy * 2.0 * g_cfg.sens_y * (g_cfg.invert_y ? -1 : 1));
    g_input.mouse_dx += mx;
    g_input.mouse_dy += my;
    g_input.look_dx += mx;
    g_input.look_dy += my;
}

static LONG WINAPI crash_handler(EXCEPTION_POINTERS *ep) {
    HMODULE base = GetModuleHandleA(NULL);
    uintptr_t at = (uintptr_t)ep->ExceptionRecord->ExceptionAddress;
    rt_log("CRASH: exception %08lX at %p (exe+%llX), game frame %u, last loop %08X",
           ep->ExceptionRecord->ExceptionCode, (void *)at,
           (unsigned long long)(at - (uintptr_t)base), g_frame, g_poll_pc);
    log_crash(ep);
    char text[256];
    snprintf(text, sizeof text, "The game crashed (exception %08lX).\nDetails are in resurv.log.",
             ep->ExceptionRecord->ExceptionCode);
    set_capture(0);
    MessageBoxA(hwnd, text, "RESPeCt", MB_ICONERROR);
    return EXCEPTION_EXECUTE_HANDLER;
}


/* ------------------------------------------------------------ settings panel
 * F1 pauses the game and shows every setting over the picture. Keyboard:
 * Up/Down choose, Left/Right change, Enter picks a new key, Delete removes a
 * key's extra bindings, F1 or Esc closes. Mouse: point, left click = next
 * value, right click = previous, wheel = change. Changes apply at once and
 * are saved to resurv.ini when the panel closes. */

enum { IT_FLOAT, IT_INT, IT_BOOL, IT_SCALE, IT_KEY, IT_SLOT, IT_ACTION, IT_FOV, IT_PADBIND, IT_GAMETYPE, IT_LANG };   /* IT_GAMETYPE: the game's own setting (a halfword in its memory, val = the address), Type A, B... */
typedef struct {
    int page, type;
    const char *section;         /* the heading it's under on its page */
    const char *label;
    void *val;
    double lo, hi, step;
    const char *hint;
} MenuItem;

static const char *page_names[] = {"Controls", "Controller", "Display", "Graphics", "Audio", "Keys", "Saves", "Game & cheats", "Mods", "Achievements", "Quit", "BioRand characters"};
#define NPAGES 11
#define QUIT_PAGE 10                              /* back to the title, or close RESPeCt */
#define ACH_PAGE 9                                /* the achievement list: no settings, a list to scroll */
static int ach_scroll;
static int ach_src;                               /* the list shown: 0 RetroAchievements, 1 Recomp Launcher */
static RECT ach_src_rect[2];
#define MAX_ITEMS 3400
static MenuItem items[MAX_ITEMS];
static int nitems;
static int menu_page, menu_sel, menu_binding = -1, menu_bind_armed;
static int was_captured;
static RECT item_rect[MAX_ITEMS], ctrl_rect[MAX_ITEMS], tab_rect[NPAGES];
static int menu_scroll;                         /* the first line shown of a long page */
static int menu_follow = 1;                     /* the page scrolls to the chosen setting (not after the wheel or the bar) */
static RECT sb_track, sb_thumb;                 /* the page's scroll bar (empty: none) */
static int slide_drag = -1;                    /* the slider being dragged: only that one moves, whatever the mouse passes over */
static int sb_drag = -1, sb_range, sb_vis;      /* dragging its thumb (where it was grabbed); lines it scrolls over, lines shown */

static const char *action_labels[ACT_COUNT] = {
    "Move forward", "Move back", "Strafe left", "Strafe right", "Sprint", "Quick search",
    "OK / examine (Cross)", "OK (Triangle)", "Cancel (Square)", "Circle (unused by the game)", "Status screen (Start)",
    "Map (Select)", "Target (R1)", "L2", "R2", "Reload", "Strafe (hold, light gun)"};

static const char *cur_section = "";
static void sect(const char *name) { cur_section = name; }
static void add_item(int page, int type, const char *label, void *val, double lo, double hi, double step,
                     const char *hint) {
    if (nitems >= MAX_ITEMS) { rt_log("settings: too many entries (%s left out)", label); return; }
    items[nitems++] = (MenuItem){page, type, cur_section, label, val, lo, hi, step, hint};
}

/* The Mods page: each mod folder on or off (mods/disabled.txt, read on
 * the next start: the files of a running game stay where they are), the
 * mods' options, and the folders. */
#define MAX_MENU_MODS 24
static char mod_names[MAX_MENU_MODS][96];
static int mod_on[MAX_MENU_MODS], mod_on_was[MAX_MENU_MODS], nmenu_mods;

static int mod_disabled(const char *name) {
    extern char g_mods_dir[1024];
    char p[1100], line[256];
    snprintf(p, sizeof p, "%s\\disabled.txt", g_mods_dir);
    FILE *f = fopen(p, "r");
    int off = 0;
    while (f && !off && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        off = !_stricmp(line, name);
    }
    if (f) fclose(f);
    return off;
}

static void mods_list(void) {
    extern char g_mods_dir[1024];
    char pat[1100];
    snprintf(pat, sizeof pat, "%s\\*", g_mods_dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    nmenu_mods = 0;
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.' || fd.cFileName[0] == '_') continue;
        if (nmenu_mods == MAX_MENU_MODS) break;
        snprintf(mod_names[nmenu_mods], sizeof mod_names[0], "%s", fd.cFileName);
        mod_on[nmenu_mods] = mod_on_was[nmenu_mods] = !mod_disabled(fd.cFileName);
        nmenu_mods++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* The panel closes: the mods switched on or off go into disabled.txt. */
static void mods_save(void) {
    extern char g_mods_dir[1024];
    int changed = 0;
    for (int i = 0; i < nmenu_mods; i++) changed |= mod_on[i] != mod_on_was[i];
    if (!changed) return;
    char p[1100];
    snprintf(p, sizeof p, "%s\\disabled.txt", g_mods_dir);
    FILE *f = fopen(p, "w");
    if (!f) { show_toast("Couldn't write mods\\disabled.txt"); return; }
    fputs("# Mods switched off (one folder name a line), from the Mods page of the settings.\n", f);
    for (int i = 0; i < nmenu_mods; i++) if (!mod_on[i]) fprintf(f, "%s\n", mod_names[i]);
    fclose(f);
    for (int i = 0; i < nmenu_mods; i++) mod_on_was[i] = mod_on[i];
    show_toast("Mods: the change applies when RESPeCt starts again");
}

static int first_on_page(int page);
#include "biomenu.inc"

static void menu_build(void) {
    if (nitems) return;
    sect("Mouse");
    add_item(0, IT_FLOAT, "Turn sensitivity", &g_cfg.sens_x, 0.1, 5.0, 0.1, "How fast the mouse turns you.");
    add_item(0, IT_FLOAT, "Look sensitivity", &g_cfg.sens_y, 0.1, 5.0, 0.1, "How fast the mouse looks up and down.");
    add_item(0, IT_BOOL, "Invert look", &g_cfg.invert_y, 0, 1, 1, "On: pushing the mouse forward looks down.");
    add_item(0, IT_INT, "Look up/down limit", &g_cfg.look_limit, 10, 85, 5, "How far you can look up or down, in degrees.");
    sect("Menus");
    add_item(0, IT_BOOL, "Mouse in menus", &g_cfg.menu_mouse, 0, 1, 1,
             "A pointer in the game's menus: click to choose, right click to go back, the wheel scrolls.");
    add_item(0, IT_INT, "Menu cursor distance", &g_cfg.menu_mouse_step, 40, 800, 20,
             "On the few screens without a pointer: mouse movement per menu step. Lower = faster cursor.");
    sect("Light gun");
    add_item(0, IT_BOOL, "Light gun", &g_cfg.light_gun, 0, 1, 1,
             "The mouse is a GunCon, as on the European release: aim and left click to shoot. Right click or forward walks, left/right turn, Start opens the status screen.");
    add_item(0, IT_BOOL, "Light gun sight", &g_cfg.light_gun_sight, 0, 1, 1,
             "The cursor shown as a cross while the light gun aims. Off: no sight, as on the console.");
    add_item(0, IT_BOOL, "Move while aiming", &g_cfg.light_gun_move, 0, 1, 1,
             "With the light gun, the movement keys or d-pad walk, sprint and turn while you aim and shoot; hold the Strafe key (Left Alt) and left and right strafe. Off: as on the console, you walk by shooting off screen.");
    add_item(0, IT_BOOL, "Right button walks", &g_cfg.light_gun_right_walk, 0, 1, 1,
             "With the light gun, the right mouse button walks forward (hold to run, twice quickly to step back). Off: it does what the Keys page binds it to.");
    sect("Controller");
    add_item(1, IT_BOOL, "Controller", &g_cfg.pad_enabled, 0, 1, 1,
             "Xbox controllers (others through Steam). Buttons can be changed in resurv.ini, [controller].");
    add_item(1, IT_INT, "Controller turn speed", &g_cfg.pad_look_speed, 50, 1000, 25, "Degrees per second with the right stick all the way over.");
    add_item(1, IT_INT, "Controller look speed", &g_cfg.pad_look_speed_y, 50, 1000, 25, "Up and down, degrees per second at full tilt.");
    add_item(1, IT_BOOL, "Controller invert look", &g_cfg.pad_invert_y, 0, 1, 1, "On: pushing the right stick up looks down.");
    add_item(1, IT_INT, "Controller vibration (%)", &g_cfg.pad_vibration, 0, 100, 10,
             "How strongly the controller vibrates when the game shakes it (firing, attacks, events), as a DualShock would. 0 turns it off.");
    add_item(1, IT_INT, "Controller dead zone", &g_cfg.pad_deadzone, 0, 50, 1, "How much stick movement around the centre is ignored, in %.");
    sect("The game's button layout");
    add_item(1, IT_GAMETYPE, "Button layout", (void *)(uintptr_t)0x80062DD4u, 0, 2, 1,
             "The game's own layouts (its Options > Key Config): which buttons walk, turn and run. Your keys and controller buttons go through it. Kept in the game's save.");
    add_item(1, IT_GAMETYPE, "Light gun button layout", (void *)(uintptr_t)0x80062DD6u, 0, 1, 1,
             "The game's layouts for the light gun: B swaps its two side buttons. Kept in the game's save.");
    sect("Buttons");
    for (int b = 0; b < PADB_COUNT; b++)
        add_item(1, IT_PADBIND, g_pad_button_labels[b], (void *)(intptr_t)b, 0, PAD_ACTION_COUNT - 1, 1,
                 "What this controller button does. Left/Right or click: choose. Saved in resurv.ini, [controller].");
    sect("Language");
    add_item(2, IT_LANG, "Language", &g_cfg.language, 0, LANG_COUNT - 1, 1,
             "RESPeCt's own menus and messages. Automatic: the game's own language (its disc's, or a language mod's), else English.");
    sect("Window");
    add_item(2, IT_BOOL, "Fullscreen", &g_cfg.fullscreen, 0, 1, 1, "F11 or Alt+Enter also switches.");
    add_item(2, IT_BOOL, "Smooth scaling", &g_cfg.smooth_scaling, 0, 1, 1, "Smooth the picture when scaling it to the window.");
    sect("Picture");
    add_item(2, IT_BOOL, "Graphics card", &g_cfg.graphics_card, 0, 1, 1,
             "Draw with the graphics card (Direct3D 11): much faster, and resolutions up to 8x. HD texture packs are supported.");
    add_item(2, IT_SCALE, "Resolution", &g_cfg.resolution_scale, 1, 8, 1,
             "Internal rendering resolution. Higher is sharper and needs a faster PC (above 4x: graphics card).");
    add_item(2, IT_BOOL, "Auto resolution", &g_cfg.auto_resolution, 0, 1, 1,
             "Lower the resolution by itself when this PC can't keep the game at full speed (it's drawn by the CPU, not the graphics card).");
    add_item(2, IT_BOOL, "Widescreen (experimental)", &g_cfg.widescreen, 0, 1, 1,
             "16:9: a wider view of the 3D scene; the HUD keeps its shape. Some full-screen menus are stretched.");
    add_item(2, IT_FOV, "Field of view", &g_cfg.field_of_view, 60, 110, 5,
             "How wide you see, across a 4:3 screen (widescreen adds more). Original is about 61 degrees.");
    add_item(2, IT_INT, "Brightness (%)", &g_cfg.brightness, 50, 200, 5,
             "100 is as the PlayStation shows it. Higher lifts the dark parts of the picture.");
    add_item(2, IT_BOOL, "Show frame rate", &g_cfg.show_fps, 0, 1, 1,
             "Pictures a second in the corner, Smooth camera's extra ones included. In brackets, the game's own speed: 60 is full speed, with the slowest frame of the last half second.");
    add_item(2, IT_BOOL, "Frame-time graph", &g_cfg.frame_graph, 0, 1, 1,
             "With the frame rate: how long each of the last two seconds' frames took. The line is full speed; bars above it are slow frames.");
    sect("3D");
    add_item(3, IT_BOOL, "Perspective-correct textures", &g_cfg.perspective, 0, 1, 1,
             "Textures stay straight on big walls and floors instead of bending and swimming as you move (the PlayStation can't do this). At 2x and higher, close floors and walls also stay whole instead of jumping as the game splits them.");
    add_item(3, IT_BOOL, "Steady 3D", &g_cfg.subpixel, 0, 1, 1, "Smoother geometry without the PlayStation wobble.");
    add_item(3, IT_BOOL, "Depth fix", &g_cfg.depth_buffer, 0, 1, 1,
             "Keeps the back of a model from showing through its front (faces, legs), which shows at higher resolutions.");
    add_item(3, IT_BOOL, "Close model gaps", &g_cfg.gap_fill, 0, 1, 1,
             "Close the hair-thin gaps between models' parts and where walls meet, which flicker as things move at higher resolutions. Outlines stay as they are.");
    add_item(3, IT_BOOL, "Smooth camera", &g_cfg.smooth_camera, 0, 1, 1,
             "With the graphics card: turning and walking are drawn at your screen's refresh rate, not the game's 30 frames a second.");
    add_item(3, IT_BOOL, "Smooth movement (experimental)", &g_cfg.smooth_motion, 0, 1, 1,
             "With the graphics card and Steady 3D: enemies, people, doors, smoke, blood and screen fades move at your screen's refresh rate too, between the game's own frames. Best with Smooth camera on.");
    sect("Colour and textures");
    add_item(3, IT_BOOL, "Smooth textures", &g_cfg.smooth_textures, 0, 1, 1,
             "Smooth the game's own textures on 3D surfaces at 2x and higher, as the PC version draws them, instead of square texels.");
    add_item(3, IT_BOOL, "24-bit colour", &g_cfg.true_color, 0, 1, 1,
             "Shade and blend the picture in 24-bit colour at 2x and higher, as the PC version does, instead of the PlayStation's 15 bits: smooth gradients, no banding in the dark.");
    if (texpack_loaded())
    add_item(3, IT_BOOL, "HD textures", &g_cfg.hd_textures, 0, 1, 1,
                 "Draw the game's textures from the HD texture pack next to the game (shows at resolution 2x and up). F2 also switches.");
    add_item(3, IT_BOOL, "Upscale movies", &g_cfg.movie_upscaling, 0, 1, 1,
             "Movies are only 320x240: scale them up to the internal resolution smoothly, softening the compression blocks.");
    sect("Volume");
    add_item(4, IT_INT, "Master volume (%)", &g_cfg.volume, 0, 100, 5, "Everything: sound effects, voices and music.");
    add_item(4, IT_INT, "Music & voices (%)", &g_cfg.music_volume, 0, 100, 5,
             "Music and speech streamed from the disc.");
    add_item(4, IT_INT, "Sound effects (%)", &g_cfg.sfx_volume, 0, 100, 5, "Guns, footsteps, zombies, everything else.");
    sect("Mixing");
    add_item(4, IT_BOOL, "Limiter", &g_cfg.limiter, 0, 1, 1,
             "Turns loud moments down smoothly instead of letting them distort (clip). Recommended.");
    add_item(4, IT_INT, "Same sound at once", &g_cfg.same_sound_limit, 0, 8, 1,
             "How many copies of one sound effect may play together (a swarm of bugs starts dozens). 0 = no limit, as on the PlayStation.");
    add_item(4, IT_BOOL, "Mono", &g_cfg.audio_mono, 0, 1, 1, "Both speakers play the same sound (the game's Monaural). Off: stereo.");
    for (int a = 0; a < ACT_COUNT; a++) {
        sect(a < 5 ? "Movement" : "Actions");
    add_item(5, IT_KEY, action_labels[a], (void *)(intptr_t)a, 0, 0, 0,
                 "Enter or click: choose a new key (it replaces the first one). Delete: drop the extra keys.");
    }
    sect("Quick save");
    add_item(6, IT_SLOT, "Slot", &save_slot, 1, SAVE_SLOTS, 1,
             "Pick a slot with Left/Right (Shift: 10 at a time), or F6/F7 at any time. F5 saves to it and F9 loads it, even without this panel.");
    add_item(6, IT_ACTION, "Save here", (void *)1, 0, 0, 0, "Save the game exactly as it is now into this slot.");
    add_item(6, IT_ACTION, "Load this slot", (void *)2, 0, 0, 0, "Go back to the moment this slot was saved.");
    sect("Startup");
    add_item(7, IT_BOOL, "Skip intro", &g_cfg.skip_intro, 0, 1, 1, "Fast-forward the logos and warnings at startup.");
    add_item(7, IT_BOOL, "Fast-forward hint", &g_cfg.fast_forward_hint, 0, 1, 1, "Show \"Hold Space to fast-forward\" (Y on a controller) during cutscenes.");
    add_item(7, IT_BOOL, "Skip door transitions", &g_cfg.skip_doors, 0, 1, 1, "Room changes go by on their own, without being shown.");
    add_item(7, IT_BOOL, "Skip cutscenes", &g_cfg.skip_cutscenes, 0, 1, 1,
             "Cuts cutscenes the game lets you skip at once, as pressing Start does; the others pass without being shown.");
    add_item(7, IT_BOOL, "Quick turn", &g_cfg.quick_turn, 0, 1, 1, "Sprint pressed while stepping back (or both together) turns you around, as in Resident Evil 3. Sprint held first doesn't.");
    add_item(7, IT_BOOL, "Quick turn with the light gun", &g_cfg.quick_turn_gun, 0, 1, 1, "The same with the light gun (its Move while aiming keys).");
    add_item(7, IT_BOOL, "Exploding heads", &g_cfg.exploding_heads, 0, 1, 1, "A zombie's head bursts when a shot at it kills. Off: heads stay on, as the game was sold.");
    add_item(7, IT_BOOL, "Zombies lose arms", &g_cfg.arms_off, 0, 1, 1,
             "Shots can take a zombie's arm off, at the elbow or the shoulder: Capcom's own code, left unused in the game. Each whole arm gone makes it take more damage. Off: as the game was sold.");
    sect("Leave the game");
    add_item(QUIT_PAGE, IT_ACTION, "Quit to title", (void *)11, 0, 0, 0, "Leave the game and go back to the title screen. Anything not saved is lost.");
    add_item(QUIT_PAGE, IT_ACTION, "Close RESPeCt", (void *)10, 0, 0, 0, "Close the game. Anything not saved is lost.");
    sect("Cheats");
    add_item(7, IT_BOOL, "God mode", &g_cfg.god_mode, 0, 1, 1, "Your health stays full.");
    add_item(7, IT_BOOL, "Infinite ammo", &g_cfg.infinite_ammo, 0, 1, 1,
             "The magazine never runs down and no ammo is used. Overrides No reload.");
    add_item(7, IT_BOOL, "No reload", &g_cfg.no_reload, 0, 1, 1,
             "The magazine is refilled from your spare ammo as you fire, so you never reload. Ammo is still used up.");
    add_item(7, IT_ACTION, "Give all weapons", (void *)3, 0, 0, 0,
             "Adds every weapon to your inventory, loaded, with plenty of ammo for each.");
    sect("Modifiers");
    add_item(7, IT_INT, "Enemy health (%)", &g_cfg.enemy_health, 25, 400, 25,
             "How much damage enemies and bosses take before they go down. 100 is the game as Capcom made it.");
    add_item(7, IT_INT, "Enemy damage (%)", &g_cfg.enemy_damage, 25, 400, 25,
             "How hard enemies hit you. 100 is the game as Capcom made it.");
    add_item(7, IT_INT, "Ammo found (%)", &g_cfg.ammo_found, 25, 400, 25,
             "How many rounds a box of ammunition holds when you pick it up. 100 is the game as Capcom made it.");
    add_item(7, IT_INT, "Player speed (%)", &g_cfg.player_speed, 50, 200, 10,
             "How fast you walk and run. 100 is the game as Capcom made it.");
    add_item(7, IT_ACTION, "Debug menu", (void *)9, 0, 0, 0,
             "From the title screen: opens the debug menu Capcom left on the disc. Circle or Cross picks a stage; hold R1 "
             "and use the d-pad for any stage and room; Start plays the movies. It and the modifiers put achievements in casual mode.");
    sect("RESPeCt's own screens");
    add_item(8, IT_BOOL, "RESPeCt title menu", &g_cfg.respect_menu, 0, 1, 1,
             "RESPeCt's own menu on the title screen (Continue, New Game, Load Game, Settings, Quit). Off: the game's own wheel.");
    add_item(8, IT_BOOL, "RESPeCt title picture", &g_cfg.respect_title, 0, 1, 1,
             "RESPeCt's own widescreen picture behind its title menu. Off: RESPeCt's menu over the game's original title picture.");
    add_item(8, IT_BOOL, "Moving title picture", &g_cfg.title_video, 0, 1, 1,
             "The title picture moves (rain, fire, smoke). Off: a still picture.");
    add_item(8, IT_BOOL, "RESPeCt inventory", &g_cfg.respect_inventory, 0, 1, 1,
             "RESPeCt's own inventory screen: the items in a grid, double-click to use or equip, drag one onto another to combine. Off: the game's own.");
    add_item(8, IT_BOOL, "RESPeCt HUD", &g_cfg.respect_hud, 0, 1, 1,
             "RESPeCt's own HUD: the condition's trace and word bottom left, the weapon and its rounds bottom right. Off: the game's own.");
    add_item(8, IT_BOOL, "RESPeCt reticle", &g_cfg.respect_reticle, 0, 1, 1,
             "RESPeCt's own aiming reticle: a dot and four fine arms. Off: the game's yellow cross.");
    bio_section();
    mods_list();
    sect("Installed mods");
    for (int i = 0; i < nmenu_mods; i++)
    add_item(8, IT_BOOL, mod_names[i], &mod_on[i], 0, 1, 1,
                 "This mod's files (folder mods\\...). PC version mods go in as they are. Applies on the next start; what each file did is in resurv.log.");
    sect("Options");
    add_item(8, IT_BOOL, "Plugins (native code)", &g_cfg.mod_plugins, 0, 1, 1,
             "Run the DLLs mods bring in their plugins folder, like the PC version's DLL mods. Only for mods you trust. Next start.");
    add_item(8, IT_BOOL, "Bigger enemy models (experimental)", &g_cfg.dynamic_mod_buffers, 0, 1, 1,
             "Enemy models and animations bigger than the PS1's memory takes, in the extra memory. Next start.");
    sect("Tools");
    add_item(8, IT_ACTION, "Open the mods folder", (void *)4, 0, 0, 0, "Opens the mods folder: one folder per mod.");
    add_item(8, IT_ACTION, "Build the Spanish mod from a PAL disc", (void *)6, 0, 0, 0,
             "Have the Spanish PAL disc (SLES-02732)? Pick its .cue, .bin or .chd and its Spanish text is made into mods\\espanol, from your own disc. Next start.");
    add_item(8, IT_ACTION, "Build the French mod from a PAL disc", (void *)7, 0, 0, 0,
             "Have the French PAL disc (SLES-02744)? Pick its .cue, .bin or .chd and its French text and subtitled movies are made into mods\\francais, from your own disc. Next start.");
    add_item(8, IT_ACTION, "Build the Portuguese mod", (void *)8, 0, 0, 0,
             "RESPeCt's own Portuguese translation: pick your USA disc's .cue, .bin or .chd and it is made into mods\\portugues, from your own disc. Next start.");
    add_item(8, IT_ACTION, "Write the originals", (void *)5, 0, 0, 0,
             "Makes an extract folder; on the next start every file a mod can replace is written there, named as a mod names it.");
}

static int first_on_page(int page) {
    for (int i = 0; i < nitems; i++) if (items[i].page == page) return i;
    return 0;
}

static void apply_audio(void) {
    extern int g_audio_master, g_audio_music, g_audio_sfx, g_audio_limiter, g_audio_same_sample;
    g_audio_same_sample = g_cfg.same_sound_limit;
    g_audio_master = g_cfg.volume;
    g_audio_music = g_cfg.music_volume;
    g_audio_sfx = g_cfg.sfx_volume;
    g_audio_limiter = g_cfg.limiter;
    { extern int g_audio_mono; g_audio_mono = g_cfg.audio_mono; }
}

static void apply_settings(void) {
    apply_audio();
    g_opt_fov = g_cfg.field_of_view;
    { extern int g_opt_movie_upscale; g_opt_movie_upscale = g_cfg.movie_upscaling; g_depth_buffer = g_cfg.depth_buffer; g_gap_fill = g_cfg.gap_fill; { extern int g_smooth_camera, g_smooth_motion; g_smooth_camera = g_cfg.smooth_camera; g_smooth_motion = g_cfg.smooth_motion; } { extern int g_brightness, g_persp, g_smooth_tex, g_true_color; g_brightness = g_cfg.brightness; g_persp = g_cfg.perspective; g_smooth_tex = g_cfg.smooth_textures; g_true_color = g_cfg.true_color; } g_hd_textures = g_cfg.hd_textures; g_hd_budget = (size_t)g_cfg.hd_texture_memory << 20; }
    rt_set_look_limit(g_cfg.look_limit);
    g_cheat_god = g_cfg.god_mode;
    { extern int g_exploding_heads, g_arms_off; g_exploding_heads = g_cfg.exploding_heads; g_arms_off = g_cfg.arms_off; }
    g_cheat_infinite_ammo = g_cfg.infinite_ammo;
    g_cheat_no_reload = g_cfg.no_reload;
    {   /* the modifiers and the debug menu (decomp/cheats.c) */
        extern int g_mod_enemy_health, g_mod_enemy_damage, g_mod_ammo, g_mod_player_speed;
        g_mod_enemy_health = g_cfg.enemy_health;
        g_mod_enemy_damage = g_cfg.enemy_damage;
        g_mod_ammo = g_cfg.ammo_found;
        g_mod_player_speed = g_cfg.player_speed;
    }
    g_opt_widescreen = g_cfg.widescreen;
    g_subpixel = g_cfg.subpixel;
    if (!!g_cfg.fullscreen != !!fullscreen) toggle_fullscreen();
    static int card_failed;                      /* (this time only: the setting stays on, for the next start) */
    if (!g_cfg.graphics_card) card_failed = 0;
    if (!card_failed && !!g_cfg.graphics_card != render_on_gpu() && !render_set_gpu(g_cfg.graphics_card)) {
        card_failed = 1;
        show_toast("No graphics card with Direct3D 11 that can do this: drawing with the processor");
    }
    if (!render_on_gpu() && g_cfg.resolution_scale > 4) g_cfg.resolution_scale = 4;
    if (render_scale() != g_cfg.resolution_scale) {
        render_set_scale(g_cfg.resolution_scale);
        grab_frame();
    }
    load_bindings();
}

static void value_text(const MenuItem *it, char *out, size_t n) {
    switch (it->type) {
    case IT_FLOAT: snprintf(out, n, "%.1f", *(float *)it->val); break;
    case IT_INT: snprintf(out, n, "%d", *(int *)it->val); break;
    case IT_BOOL: snprintf(out, n, "%s", *(int *)it->val ? "On" : "Off"); break;
    case IT_SCALE: {
        int s = *(int *)it->val;
        snprintf(out, n, "%dx  (%dx%d)", s, 320 * s, 240 * s);
        break;
    }
    case IT_SLOT: {
        char w[48];
        slot_when(*(int *)it->val, w, sizeof w);
        snprintf(out, n, "%d  (%s)", *(int *)it->val, w);
        break;
    }
    case IT_ACTION: out[0] = 0; break;
    case IT_LANG: snprintf(out, n, "%s", choice_name(it->val, *(int *)it->val)); break;
    case IT_PADBIND: {
        const char *cur = g_cfg.pad_bind[(intptr_t)it->val];
        snprintf(out, n, "%s", cur);
        for (int k = 0; k < PAD_ACTION_COUNT; k++)
            if (!strcmp(cur, g_pad_actions[k])) snprintf(out, n, "%s", g_pad_action_labels[k]);
        break;
    }
    case IT_FOV: {
        int v = *(int *)it->val;
        if (v) snprintf(out, n, "%d degrees", v);
        else snprintf(out, n, "Original (61 degrees)");
        break;
    }
    case IT_KEY: {
        int a = (int)(intptr_t)it->val;
        out[0] = 0;
        for (int k = 0; k < g_cfg.nkeys[a]; k++) {
            if (k) strncat(out, ", ", n - strlen(out) - 1);
            strncat(out, g_cfg.keys[a][k], n - strlen(out) - 1);
        }
        if (!g_cfg.nkeys[a]) snprintf(out, n, "(none)");
        break;
    }
    }
}

/* Mods menu: a language mod made from the player's own PAL disc (.cue,
 * .bin or .chd), picked in a file dialog, into mods\<folder>. */
typedef int (*LanguageBuilder)(const char *disc, const char *out_dir, char *why, size_t wn);
int pal_spanish_build(const char *disc, const char *out_dir, char *why, size_t wn);
int pal_french_build(const char *disc, const char *out_dir, char *why, size_t wn);
int pal_portuguese_build(const char *disc, const char *out_dir, char *why, size_t wn);
static void build_language_mod(LanguageBuilder build, const char *language, const char *disc_name, const char *folder) {
    extern char g_mods_dir[1024];
    char disc[1024] = "", out[1100], title[160], why[256], m[400];
    snprintf(title, sizeof title, tr("Choose your Resident Evil Survivor (%s) disc image"), disc_name);
    OPENFILENAMEA of = {0};
    of.lStructSize = sizeof of;
    of.hwndOwner = hwnd;
    of.lpstrFilter = "Disc images (*.cue, *.bin, *.chd)\0*.cue;*.bin;*.chd\0All files\0*.*\0";
    of.lpstrFile = disc;
    of.nMaxFile = sizeof disc;
    of.lpstrTitle = title;
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameA(&of)) return;
    CreateDirectoryA(g_mods_dir, NULL);
    snprintf(out, sizeof out, "%s\\%s", g_mods_dir, folder);
    if (build(disc, out, why, sizeof why))
        snprintf(m, sizeof m, tr("%s mod made in mods\\%s: it applies on the next start"), tr(language), folder);
    else
        snprintf(m, sizeof m, tr("Couldn't make the %s mod: %s"), tr(language), why);
    show_toast(m);
}

int setup_folder(HWND owner, const char *title, char *out, size_t n);   /* setup_win32.c */
static int bio_folder(char *out, size_t n) { return setup_folder(hwnd, "The folder your BioRand packs are in", out, n); }

static void change(int i, int dir) {
    MenuItem *it = &items[i];
    switch (it->type) {
    case IT_FLOAT: {
        float *f = it->val;
        double v = floor(*f / it->step + 0.5) * it->step + dir * it->step;
        if (v < it->lo) v = it->lo;
        if (v > it->hi) v = it->hi;
        *f = (float)v;
        break;
    }
    case IT_ACTION:
        if (dir < 0) return;
        if ((intptr_t)it->val == 10) { PostMessageA(hwnd, WM_CLOSE, 0, 0); return; }   /* quit: as closing the window does */
        if (bio_action((int)(intptr_t)it->val)) return;
        menu_toggle();                       /* close the panel; the game runs on */
        if ((intptr_t)it->val == 11) shell_do(SA_TO_TITLE);   /* (the title as it was first shown) */
        else if ((intptr_t)it->val == 1) quick_save();
        else if ((intptr_t)it->val == 2) quick_load();
        else if ((intptr_t)it->val == 4) {
            extern char g_mods_dir[1024];
            CreateDirectoryA(g_mods_dir, NULL);
            ShellExecuteA(NULL, "open", g_mods_dir, NULL, NULL, SW_SHOWNORMAL);
        } else if ((intptr_t)it->val == 5) {
            extern char g_extract_dir[1024];
            CreateDirectoryA(g_extract_dir, NULL);
            show_toast("The originals will be written to the extract folder on the next start");
        } else if ((intptr_t)it->val == 6) {
            build_language_mod(pal_spanish_build, "Spanish", "Spain, SLES-02732", "espanol");
        } else if ((intptr_t)it->val == 7) {
            build_language_mod(pal_french_build, "French", "France, SLES-02744", "francais");
        } else if ((intptr_t)it->val == 8) {
            build_language_mod(pal_portuguese_build, "Portuguese", "USA, SLUS-01087", "portugues");
        }
        else if ((intptr_t)it->val == 9) {
            extern int debug_menu_request(void);                /* decomp/cheats.c */
            if (debug_menu_request()) show_toast("Opening the debug menu");
            else show_toast("The debug menu opens from the title screen");
        }
        else if (game_player_in_control()) { g_give_all_request = 1; show_toast("All weapons added"); }
        else show_toast("Weapons can be given while you're playing");
        return;
    case IT_LANG: { int *v = it->val, all = (int)it->hi + 1; *v = (*v + dir + all) % all; break; }
    case IT_FOV: {
        int *v = it->val;
        /* 0 (original, 61) then 65 ... 110 */
        int cur = *v ? *v : 60;
        cur += dir * 5;
        if (cur <= 60) *v = 0;
        else *v = cur > 110 ? 110 : cur;
        break;
    }
    case IT_SLOT: {
        int *v = it->val, n = (int)it->hi, d = (GetKeyState(VK_SHIFT) & 0x8000) ? dir * 10 : dir;
        *v = ((*v - 1 + d) % n + n) % n + 1;              /* wraps around */
        break;
    }
    case IT_INT: case IT_SCALE: {
        int *v = it->val, hi = it->type == IT_SCALE && !render_on_gpu() ? 4 : (int)it->hi;
        *v += dir * (int)it->step;
        if (*v < it->lo) *v = (int)it->lo;
        if (*v > hi) *v = hi;
        break;
    }
    case IT_BOOL: *(int *)it->val = !*(int *)it->val; break;
    case IT_GAMETYPE: {                          /* the game's own: it reads it as it goes */
        uint32_t a = (uint32_t)(uintptr_t)it->val;
        int v = (int16_t)MEM_R16(a), n = (int)it->hi + 1;
        if (v < 0 || v >= n) v = 0;
        MEM_W16(a, (uint16_t)((v + dir + n) % n));
        /* (on the title it keeps its own copy, put back when a new game starts) */
        if (shell_title_up()) MEM_W16(a == 0x80062DD4u ? 0x80080624u : 0x80080628u, MEM_R16(a));
        break;
    }
    case IT_PADBIND: {                           /* the next (or the last) thing a button can do */
        int b = (int)(intptr_t)it->val, k = 0;
        while (k < PAD_ACTION_COUNT && strcmp(g_cfg.pad_bind[b], g_pad_actions[k])) k++;
        if (k == PAD_ACTION_COUNT) k = 0;
        k = (k + dir + PAD_ACTION_COUNT) % PAD_ACTION_COUNT;
        snprintf(g_cfg.pad_bind[b], sizeof g_cfg.pad_bind[b], "%s", g_pad_actions[k]);
        break;
    }
    case IT_KEY:
        menu_binding = i;
        menu_bind_armed = 0;                 /* wait for every key to be let go first */
        return;
    }
    apply_settings();
}

static void save_settings(void) {
    char disc[MAX_PATH] = "", extra[MAX_PATH + 32] = "";
    GetPrivateProfileStringA("resurv", "disc", "", disc, sizeof disc, ini_path);
    if (*disc) snprintf(extra, sizeof extra, "[resurv]\ndisc=%s\n", disc);
    if (!config_save(ini_path, extra)) rt_log("settings: couldn't write %s", ini_path);
}

static void menu_toggle(void) {
    if (!menu_open) {
        menu_build();
        bio_opened();
        menu_open = 1;
        menu_pad_fresh = 1;
        menu_sel = first_on_page(menu_page);
        menu_binding = -1;
        was_captured = captured;
        set_capture(0);
        if (wave) waveOutPause(wave);
        rumble_apply();                          /* (menu_open: still) */
    } else {
        menu_open = 0;
        menu_binding = -1;
        save_settings();
        mods_save();
        bio_closed();
        suppress_keys = 1;
        pending_dx = pending_dy = 0;
        if (was_captured) set_capture(1);
        if (wave) waveOutRestart(wave);
        next_frame.QuadPart = 0;
        last_end.QuadPart = 0;
    }
}

/* Waiting for a new key: the first key or mouse button (not the left one,
 * which always fires) pressed after everything was let go. */
static void poll_binding(void) {
    int any = 0;
    for (int vk = 1; vk < 255; vk++) {
        if (vk == VK_LBUTTON || vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU) continue;
        if (!key_down(vk)) continue;
        any = 1;
        if (!menu_bind_armed) continue;
        if (vk == VK_ESCAPE || vk == VK_F1) { menu_binding = -1; return; }
        const char *name = vk_name(vk);
        if (!name) continue;
        int a = (int)(intptr_t)items[menu_binding].val;
        if (!g_cfg.nkeys[a]) g_cfg.nkeys[a] = 1;
        snprintf(g_cfg.keys[a][0], sizeof g_cfg.keys[a][0], "%s", name);
        /* drop a now-duplicate extra key */
        for (int k = 1; k < g_cfg.nkeys[a]; k++)
            if (!strcmp(g_cfg.keys[a][k], name)) {
                memmove(g_cfg.keys[a][k], g_cfg.keys[a][k + 1], (size_t)(g_cfg.nkeys[a] - k - 1) * sizeof g_cfg.keys[a][0]);
                g_cfg.nkeys[a]--;
                k--;
            }
        load_bindings();
        menu_binding = -1;
        menu_bind_armed = 0;
        return;
    }
    if (!any) menu_bind_armed = 1;
}

static void menu_move(int dir) {
    int i = menu_sel;
    do { i = (i + dir + nitems) % nitems; } while (items[i].page != menu_page);
    menu_sel = i;
    menu_follow = 1;
}

static void menu_set_page(int p) {
    menu_page = menu_page == WHO_PAGE ? 8 : (p + NPAGES) % NPAGES;          /* (from the BioRand list: back to Mods) */
    menu_scroll = 0;
    menu_follow = 1;
    SetRectEmpty(&sb_track);
    menu_sel = first_on_page(menu_page);
}

/* A slider dragged or clicked: the value under x, in steps. */
static void menu_drag_slider(int x) {
    MenuItem *it = &items[menu_sel];
    if (it->type != IT_INT && it->type != IT_FLOAT) return;
    RECT r = ctrl_rect[menu_sel];
    int w = r.right - r.left;
    if (w <= 0) return;
    double f = (double)(x - r.left) / (double)w;
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    double v = it->lo + f * (it->hi - it->lo);
    v = it->lo + floor((v - it->lo) / it->step + 0.5) * it->step;
    if (it->type == IT_FLOAT) *(float *)it->val = (float)v;
    else *(int *)it->val = (int)v;
    apply_settings();
}

/* Window messages while the panel is open. Returns 1 if handled. */
static int menu_message(UINT msg, WPARAM wp, LPARAM lp) {
    POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
    if (menu_binding >= 0) {
        /* keys are picked up by poll_binding; swallow everything else */
        return msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN || msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
               msg == WM_MOUSEWHEEL;
    }
    if (menu_page == ACH_PAGE) {                 /* the list: up and down scroll it */
        if (msg == WM_KEYDOWN) {
            switch (wp) {
            case VK_UP: case 'W': ach_scroll--; return 1;
            case VK_DOWN: case 'S': ach_scroll++; return 1;
            case VK_HOME: ach_scroll = 0; return 1;
            case VK_END: ach_scroll = 1 << 20; return 1;
            case VK_F3: menu_toggle(); return 1;
            case VK_LEFT: case VK_RIGHT: case 'A': case 'D': ach_src = !ach_src; ach_scroll = 0; return 1;   /* the other list */
            case VK_RETURN: case VK_SPACE: case VK_DELETE: case VK_BACK: return 1;
            default: break;
            }
        } else if (msg == WM_MOUSEWHEEL) { ach_scroll -= (short)HIWORD(wp) > 0 ? 2 : -2; return 1; }
        else if (msg == WM_MOUSEMOVE) return 1;
        else if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN) {
            for (int p = 0; p < NPAGES; p++)
                if (PtInRect(&tab_rect[p], pt)) { menu_set_page(p); return 1; }
            for (int s = 0; s < 2; s++)
                if (PtInRect(&ach_src_rect[s], pt)) { ach_src = s; ach_scroll = 0; return 1; }
            return 1;
        }
    }
    switch (msg) {
    case WM_KEYDOWN:
        switch (wp) {
        case VK_F1: case VK_ESCAPE: menu_toggle(); return 1;
        case VK_UP: case 'W': menu_move(-1); return 1;
        case VK_DOWN: case 'S': menu_move(1); return 1;
        case VK_LEFT: case 'A': if (items[menu_sel].type != IT_KEY && items[menu_sel].type != IT_ACTION) change(menu_sel, -1); return 1;
        case VK_RIGHT: case 'D': if (items[menu_sel].type != IT_KEY && items[menu_sel].type != IT_ACTION) change(menu_sel, 1); return 1;
        case VK_RETURN: case VK_SPACE: change(menu_sel, 1); return 1;
        case VK_TAB: menu_set_page(menu_page + (GetKeyState(VK_SHIFT) < 0 ? -1 : 1)); return 1;
        case VK_PRIOR: menu_set_page(menu_page - 1); return 1;
        case VK_NEXT: menu_set_page(menu_page + 1); return 1;
        case VK_DELETE: case VK_BACK:
            if (items[menu_sel].type == IT_KEY) {
                int a = (int)(intptr_t)items[menu_sel].val;
                if (g_cfg.nkeys[a] > 1) g_cfg.nkeys[a] = 1;
                load_bindings();
            }
            return 1;
        case VK_F11: return 0;
        case VK_F5: menu_toggle(); quick_save(); return 1;
        case VK_F9: menu_toggle(); quick_load(); return 1;
        case VK_F2: toggle_hd_textures(); return 1;
        }
        return 1;
    case WM_MOUSEMOVE:
        if (sb_drag >= 0) {                      /* the scroll bar's thumb, dragged */
            if (!(wp & MK_LBUTTON)) { sb_drag = -1; ReleaseCapture(); return 1; }
            int room = (sb_track.bottom - sb_track.top) - (sb_thumb.bottom - sb_thumb.top);
            if (room > 0) menu_scroll = ((pt.y - sb_drag - sb_track.top) * sb_range + room / 2) / room;
            menu_follow = 0;
            return 1;
        }
        if (slide_drag >= 0) {
            if ((wp & MK_LBUTTON) && slide_drag < nitems && items[slide_drag].page == menu_page) {
                menu_sel = slide_drag;
                menu_drag_slider(pt.x);
                return 1;
            }
            slide_drag = -1;
        }
        for (int i = 0; i < nitems; i++)
            if (items[i].page == menu_page && PtInRect(&item_rect[i], pt)) menu_sel = i;
        return 1;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
        for (int p = 0; p < NPAGES; p++)
            if (PtInRect(&tab_rect[p], pt)) { menu_set_page(p); return 1; }
        if (!IsRectEmpty(&sb_track) && msg == WM_LBUTTONDOWN) {
            int bw = sb_track.right - sb_track.left;
            if (pt.x >= sb_track.left - bw && pt.x < sb_track.right + bw && pt.y >= sb_track.top && pt.y < sb_track.bottom) {
                if (pt.y >= sb_thumb.top && pt.y < sb_thumb.bottom) { sb_drag = pt.y - sb_thumb.top; SetCapture(hwnd); }
                else menu_scroll += (pt.y < sb_thumb.top ? -1 : 1) * (sb_vis > 1 ? sb_vis - 1 : 1);
                menu_follow = 0;
                return 1;
            }
        }
        for (int i = 0; i < nitems; i++)
            if (items[i].page == menu_page && PtInRect(&item_rect[i], pt)) {
                menu_sel = i;
                MenuItem *it = &items[i];
                int right = msg == WM_RBUTTONDOWN;
                if (PtInRect(&ctrl_rect[i], pt) && !right) {
                    if (it->type == IT_INT || it->type == IT_FLOAT) { slide_drag = i; menu_drag_slider(pt.x); return 1; }
                    if (it->type == IT_SCALE || it->type == IT_SLOT || it->type == IT_FOV || it->type == IT_PADBIND || it->type == IT_GAMETYPE || it->type == IT_LANG) {
                        change(i, pt.x < (ctrl_rect[i].left + ctrl_rect[i].right) / 2 ? -1 : 1);
                        return 1;
                    }
                }
                if ((it->type == IT_INT || it->type == IT_FLOAT) && !right) return 1;   /* (a slider's name: only selects it) */
                change(i, right ? -1 : 1);
                return 1;
            }
        return 1;
    case WM_MOUSEWHEEL:
        menu_scroll -= (short)HIWORD(wp) > 0 ? 2 : -2;
        if (menu_scroll < 0) menu_scroll = 0;
        menu_follow = 0;
        return 1;
    case WM_LBUTTONUP:
        slide_drag = -1;
        if (sb_drag >= 0) { sb_drag = -1; ReleaseCapture(); }
        return 1;
    }
    return 0;
}

/* The Achievements page: ra.c's list with the badges (as main_sdl.c draws it). */
static void draw_text_utf8(HDC dc, const char *t, RECT *r, UINT how) {
    wchar_t w[300];
    MultiByteToWideChar(CP_UTF8, 0, t, -1, w, 300);
    DrawTextW(dc, w, -1, r, how | DT_NOPREFIX);
}

static void g_round(HDC dc, int x, int y, int w, int h, int rad, COLORREF c);
static void draw_ach_list(HDC dc, int ax, int ay, int aw, int ah, int fh, int row, HFONT font, HFONT small) {
    static RaEntry list[96];
    {   /* the two lists, as tabs: RetroAchievements, Recomp Launcher */
        static const char *names[2] = {"RetroAchievements", "Recomp Launcher"};
        HGDIOBJ o = SelectObject(dc, font);
        int x = ax;
        for (int s = 0; s < 2; s++) {
            SIZE sz = {0, 0};
            GetTextExtentPoint32A(dc, names[s], (int)strlen(names[s]), &sz);
            int w = sz.cx + fh * 2;
            SetRect(&ach_src_rect[s], x, ay, x + w, ay + row);
            g_round(dc, x, ay, w, row, fh / 3, s == ach_src ? RGB(200, 30, 42) : RGB(31, 31, 36));
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, s == ach_src ? RGB(255, 255, 255) : RGB(170, 170, 176));
            draw_words(dc, names[s], &ach_src_rect[s], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            x += w + fh / 2;
        }
        SelectObject(dc, o);
        ay += row + row / 2;
        ah -= row + row / 2;
    }
    char summary[200];
    int n = ach_src ? rl_list(list, 96, summary, sizeof summary) : ra_list(list, 96, summary, sizeof summary);
    HGDIOBJ of = SelectObject(dc, font);
    RECT r = {ax, ay, ax + aw, ay + row};
    if (!n) {
        SetTextColor(dc, RGB(200, 200, 200));
        draw_words(dc, g_cfg.achievements ? "RetroAchievements isn't logged in yet (resurv.log says why)"
                                         : "Achievements are off: [achievements] in resurv.ini (your RetroAchievements account)", &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, of);
        return;
    }
    SetTextColor(dc, RGB(230, 190, 90));
    draw_text_utf8(dc, summary, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    int ey = ay + row + row / 2, bottom = ay + ah, per = row * 2 + row / 4;
    int fit = (bottom - ey) / per, max_scroll = n - fit + 2;
    if (max_scroll < 0) max_scroll = 0;
    if (ach_scroll > max_scroll) ach_scroll = max_scroll;
    if (ach_scroll < 0) ach_scroll = 0;
    const char *sec = NULL;
    static uint8_t *bgra;
    static size_t bgra_n;
    for (int i = ach_scroll; i < n; i++) {
        const RaEntry *e = &list[i];
        if (e->section != sec) {
            sec = e->section;
            if (ey + row > bottom) break;
            SelectObject(dc, small);
            SetTextColor(dc, RGB(150, 150, 160));
            RECT sr = {ax, ey, ax + aw, ey + row};
            draw_text_utf8(dc, sec ? tr(sec) : "", &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            ey += row;
        }
        if (ey + per > bottom) break;
        int bs = row * 2 - 4;
        if (e->badge && e->bw > 0 && e->bh > 0) {
            size_t need = (size_t)e->bw * e->bh * 4;
            if (need > bgra_n) { free(bgra); bgra = malloc(need); bgra_n = bgra ? need : 0; }
            if (bgra) {
                int dim = e->unlocked ? 255 : 150;
                for (int k = 0; k < e->bw * e->bh; k++) {
                    const uint8_t *q = e->badge + k * 4;
                    int a = q[3];
                    bgra[k * 4] = (uint8_t)((q[2] * dim / 255 * a + 22 * (255 - a)) / 255);
                    bgra[k * 4 + 1] = (uint8_t)((q[1] * dim / 255 * a + 18 * (255 - a)) / 255);
                    bgra[k * 4 + 2] = (uint8_t)((q[0] * dim / 255 * a + 18 * (255 - a)) / 255);
                    bgra[k * 4 + 3] = 255;
                }
                BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), e->bw, -e->bh, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0, 0, 0, 0}}};
                SetStretchBltMode(dc, HALFTONE);
                SetBrushOrgEx(dc, 0, 0, NULL);
                StretchDIBits(dc, ax, ey, bs, bs, 0, 0, e->bw, e->bh, bgra, &bi, DIB_RGB_COLORS, SRCCOPY);
            }
        } else {
            HBRUSH b = CreateSolidBrush(RGB(40, 40, 46));
            RECT br = {ax, ey, ax + bs, ey + bs};
            FillRect(dc, &br, b);
            DeleteObject(b);
        }
        int tx = ax + bs + row / 2;
        char pts[32];
        snprintf(pts, sizeof pts, tr(e->points == 1 ? "%u point" : "%u points"), e->points);
        RECT tr = {tx, ey, ax + aw, ey + row};
        SelectObject(dc, small);
        SetTextColor(dc, e->unlocked ? RGB(230, 190, 90) : RGB(140, 140, 145));
        draw_words(dc, pts, &tr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        SIZE ps;
        GetTextExtentPoint32A(dc, pts, (int)strlen(pts), &ps);
        SelectObject(dc, font);
        SetTextColor(dc, e->unlocked ? RGB(255, 255, 255) : RGB(200, 200, 205));
        RECT ttr = {tx, ey, ax + aw - ps.cx - row, ey + row};
        draw_text_utf8(dc, e->title, &ttr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        int bar = !e->unlocked && e->progress[0] ? (ax + aw - tx) / 4 : 0;
        SelectObject(dc, small);
        SetTextColor(dc, RGB(165, 165, 170));
        RECT dr = {tx, ey + row, ax + aw - (bar ? bar + row : 0), ey + row * 2};
        draw_text_utf8(dc, e->text, &dr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (bar) {
            int bx = ax + aw - bar, by = ey + row + row / 4, bh = row / 2;
            float pc = e->percent > 100 ? 100 : e->percent;
            HBRUSH b1 = CreateSolidBrush(RGB(50, 50, 56)), b2 = CreateSolidBrush(RGB(200, 160, 60));
            RECT r1 = {bx, by, bx + bar, by + bh}, r2 = {bx, by, bx + (int)(bar * pc / 100), by + bh};
            FillRect(dc, &r1, b1);
            FillRect(dc, &r2, b2);
            DeleteObject(b1); DeleteObject(b2);
            SetTextColor(dc, RGB(255, 255, 255));
            RECT pr = {bx, ey + row, bx + bar, ey + row * 2};
            draw_words(dc, e->progress, &pr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        ey += per;
    }
    (void)fh;
    SelectObject(dc, of);
}

static void open_achievements(void) { menu_page = ACH_PAGE; ach_scroll = 0; if (!menu_open) menu_toggle(); }

/* ---- the panel's look (as main_sdl.c draws it): a sidebar of pages,
 * sections, switches, sliders, key caps, buttons */

static void g_fill(HDC dc, int x, int y, int w, int h, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    RECT r = {x, y, x + w, y + h};
    FillRect(dc, &r, b);
    DeleteObject(b);
}

static void g_round(HDC dc, int x, int y, int w, int h, int rad, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, x, y, x + w + 1, y + h + 1, rad * 2, rad * 2);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
}

/* the whole window darkened (the game behind the panel) */
static void g_dim(HDC dc, int w, int h, int alpha) {
    static HDC mdc;
    static HBITMAP bmp;
    if (!mdc) {
        BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), 1, 1, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0, 0, 0, 0}}};
        void *bits;
        mdc = CreateCompatibleDC(dc);
        bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
        if (bmp) { *(uint32_t *)bits = 0; SelectObject(mdc, bmp); }
    }
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, (BYTE)alpha, 0};
    if (bmp) AlphaBlend(dc, 0, 0, w, h, mdc, 0, 0, 1, 1, bf);
}

typedef struct { HFONT title, bold, reg, small, smallreg; } PanelFonts;

static void g_text(HDC dc, HFONT f, const char *s, int x, int y, int w, int h, int align, COLORREF c) {
    if (!s || !*s) return;
    wchar_t ws[300];
    MultiByteToWideChar(CP_UTF8, 0, tr(s), -1, ws, 300);
    HGDIOBJ of = SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    RECT r = {x, y, x + w, y + h};
    DrawTextW(dc, ws, -1, &r, (align == 0 ? DT_LEFT : align == 1 ? DT_RIGHT : DT_CENTER) | DT_VCENTER | DT_SINGLELINE |
                                  DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, of);
}

static int g_text_w(HDC dc, HFONT f, const char *s) {
    wchar_t ws[300];
    MultiByteToWideChar(CP_UTF8, 0, tr(s), -1, ws, 300);
    HGDIOBJ of = SelectObject(dc, f);
    SIZE sz = {0, 0};
    GetTextExtentPoint32W(dc, ws, (int)wcslen(ws), &sz);
    SelectObject(dc, of);
    return sz.cx;
}

static void bare_label(const char *l, char *out, size_t n) {
    if (!strncmp(l, "Controller ", 11)) {        /* (under the Controller heading already) */
        snprintf(out, n, "%s", l + 11);
        out[0] = (char)toupper((unsigned char)out[0]);
    } else snprintf(out, n, "%s", l);
    char *u = strstr(out, " (%)");
    if (u) *u = 0;
}

static void shown_value(const MenuItem *it, char *out, size_t n) {
    int pct = strstr(it->label, "(%)") != NULL;
    switch (it->type) {
    case IT_FLOAT: snprintf(out, n, "%.1f", *(float *)it->val); break;
    case IT_INT: snprintf(out, n, "%d%s", *(int *)it->val, pct ? "%" : !strcmp(it->label, "Look up/down limit") ? "\xC2\xB0" : ""); break;
    case IT_SCALE: { int v = *(int *)it->val; snprintf(out, n, "%dx  \xC2\xB7  %d\xC3\x97%d", v, 320 * v, 240 * v); break; }
    case IT_GAMETYPE: { int v = (int16_t)MEM_R16((uint32_t)(uintptr_t)it->val); snprintf(out, n, tr("Type %c"), 'A' + (v >= 0 && v <= (int)it->hi ? v : 0)); break; }
    case IT_FOV: { int v = *(int *)it->val; if (v) snprintf(out, n, "%d\xC2\xB0", v); else snprintf(out, n, "Original (61\xC2\xB0)"); break; }
    case IT_SLOT: { char w[48]; slot_when(*(int *)it->val, w, sizeof w); snprintf(out, n, tr("Slot %d  \xC2\xB7  %s"), *(int *)it->val, w); break; }
    default: value_text(it, out, n); break;
    }
}

static const char *action_word(const MenuItem *it) {
    switch ((intptr_t)it->val) {
    case 1: return tr("Save"); case 2: return tr("Load"); case 3: return tr("Give"); case 4: case 9: return tr("Open"); case 10: return tr("Close"); case 11: return tr("Quit");
    case 5: return tr("Write"); case 12: return tr("Choose"); case 13: return tr("Browse"); case 14: return tr("Roll"); case 15: return tr("Back"); case 16: case 17: return tr("Set");
    default: return tr("Build");
    }
}

#define RED RGB(168, 34, 34)
#define TRACK RGB(58, 58, 64)
static void draw_control(HDC dc, const PanelFonts *F, int i, int rx, int ry, int rw, int rh, int fh, int sel) {
    MenuItem *it = &items[i];
    COLORREF val = sel ? RGB(255, 255, 255) : RGB(205, 205, 210), dim = RGB(120, 120, 128);
    SetRectEmpty(&ctrl_rect[i]);
    char v[160];
    switch (it->type) {
    case IT_BOOL: {
        int on = *(int *)it->val, sh = fh * 5 / 4, sw = sh * 2;
        int tx = rx + rw - sw, ty = ry + (rh - sh) / 2;
        g_round(dc, tx, ty, sw, sh, sh / 2, on ? RED : TRACK);
        int k = sh - 6;
        g_round(dc, on ? tx + sw - k - 3 : tx + 3, ty + 3, k, k, k / 2, RGB(240, 240, 240));
        g_text(dc, F->reg, on ? "On" : "Off", tx - fh * 4, ry, fh * 4 - fh / 2, rh, 1, on ? val : dim);
        SetRect(&ctrl_rect[i], tx, ty, tx + sw, ty + sh);
        break;
    }
    case IT_INT: case IT_FLOAT: {
        shown_value(it, v, sizeof v);
        int vw = fh * 4, tw = rw - vw - fh / 2;
        if (tw > fh * 14) tw = fh * 14;
        double cur = it->type == IT_FLOAT ? *(float *)it->val : *(int *)it->val;
        double f = it->hi > it->lo ? (cur - it->lo) / (it->hi - it->lo) : 0;
        if (f < 0) f = 0;
        if (f > 1) f = 1;
        int th = fh / 3 < 4 ? 4 : fh / 3;
        int tx = rx + rw - vw - fh / 2 - tw, ty = ry + (rh - th) / 2;
        g_round(dc, tx, ty, tw, th, th / 2, TRACK);
        g_round(dc, tx, ty, (int)(tw * f) > th ? (int)(tw * f) : th, th, th / 2, RED);
        int k = fh;
        g_round(dc, tx + (int)(tw * f) - k / 2, ry + (rh - k) / 2, k, k, k / 2, sel ? RGB(255, 255, 255) : RGB(220, 220, 225));
        g_text(dc, F->reg, v, rx + rw - vw, ry, vw, rh, 1, val);
        SetRect(&ctrl_rect[i], tx, ty, tx + tw, ty + th);
        break;
    }
    case IT_SCALE: case IT_FOV: case IT_SLOT: case IT_PADBIND: case IT_GAMETYPE: case IT_LANG: {
        shown_value(it, v, sizeof v);
        int cw = rw * 9 / 10;
        if (cw > fh * 20) cw = fh * 20;
        int cx = rx + rw - cw, cy = ry + 2, chh = rh - 4;
        g_round(dc, cx, cy, cw, chh, fh / 3, RGB(34, 34, 40));
        COLORREF ar = sel ? RGB(230, 190, 90) : dim;
        g_text(dc, F->title, "\xE2\x80\xB9", cx + fh / 2, cy, fh, chh, 2, ar);
        g_text(dc, F->title, "\xE2\x80\xBA", cx + cw - fh * 3 / 2, cy, fh, chh, 2, ar);
        g_text(dc, F->reg, v, cx + fh * 2, cy, cw - fh * 4, chh, 2, val);
        SetRect(&ctrl_rect[i], cx, cy, cx + cw, cy + chh);
        break;
    }
    case IT_KEY: {
        int a = (int)(intptr_t)it->val, x = rx + rw;
        if (i == menu_binding) {
            if ((GetTickCount() / 400) % 2) g_text(dc, F->bold, "Press a key or button\xE2\x80\xA6", rx, ry, rw, rh, 1, RGB(255, 200, 80));
            break;
        }
        if (!g_cfg.nkeys[a]) { g_text(dc, F->reg, "(none)", rx, ry, rw, rh, 1, dim); break; }
        for (int k = g_cfg.nkeys[a] - 1; k >= 0; k--) {
            int w = g_text_w(dc, F->small, g_cfg.keys[a][k]) + fh;
            if (w < fh * 2) w = fh * 2;
            int cx = x - w, cy = ry + 3, chh = rh - 6;
            g_round(dc, cx, cy, w, chh, fh / 4, RGB(70, 70, 78));
            g_round(dc, cx + 1, cy + 1, w - 2, chh - 4, fh / 4, sel ? RGB(50, 50, 58) : RGB(40, 40, 46));
            g_text(dc, F->small, g_cfg.keys[a][k], cx, cy, w, chh - 2, 2, val);
            x -= w + fh / 3;
        }
        break;
    }
    case IT_ACTION: {
        const char *w = action_word(it);
        char lab[40];
        snprintf(lab, sizeof lab, "%s \xE2\x80\xBA", w);
        int bw = g_text_w(dc, F->bold, w) + fh * 3, cx = rx + rw - bw, cy = ry + 3, chh = rh - 6;
        g_round(dc, cx, cy, bw, chh, chh / 2, sel ? RED : RGB(90, 30, 30));
        g_text(dc, F->bold, lab, cx, cy, bw, chh, 2, RGB(255, 255, 255));
        SetRect(&ctrl_rect[i], cx, cy, cx + bw, cy + chh);
        break;
    }
    }
}

static void menu_draw(HDC dc) {
    RECT cr;
    GetClientRect(hwnd, &cr);
    int cw = cr.right, ch = cr.bottom;
    if (cw < 64 || ch < 64) return;
    int fh = ch / 44;
    if (fh < 12) fh = 12;
    int m = fh, pw = fh * 64, ph = fh * 38;
    if (pw > cw - 2 * m) pw = cw - 2 * m;
    if (ph > ch - 2 * m) ph = ch - 2 * m;
    int px = (cw - pw) / 2, py = (ch - ph) / 2;
    COLORREF white = RGB(235, 235, 240), grey = RGB(140, 140, 148), gold = RGB(230, 190, 90), line = RGB(40, 40, 46);
    PanelFonts F;
    F.title = CreateFontA(-(fh * 6 / 5), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    F.bold = CreateFontA(-fh, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    F.reg = CreateFontA(-fh, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    F.small = CreateFontA(-(fh * 4 / 5), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    F.smallreg = CreateFontA(-(fh * 9 / 10), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");

    g_dim(dc, cw, ch, 150);
    g_round(dc, px, py, pw, ph, fh / 2, RGB(15, 15, 19));
    int head = fh * 3;
    g_text(dc, F.title, "SETTINGS", px + fh * 3 / 2, py, pw / 2, head, 0, white);
    char paused[80];
    snprintf(paused, sizeof paused, tr("Game paused  \xC2\xB7  RESPeCt %s"), RESPECT_VERSION);
    g_text(dc, F.smallreg, paused, px + pw / 2, py, pw / 2 - fh * 3 / 2, head, 1, grey);
    g_fill(dc, px, py + head, pw, 1, line);

    int sw = fh * 12, sy = py + head + fh / 2, srow = fh * 2;
    g_fill(dc, px + sw, py + head, 1, ph - head - fh * 2, line);
    for (int p = 0; p < NPAGES; p++) {
        RECT r = {px + fh / 2, sy + p * srow, px + sw - fh / 2, sy + p * srow + srow - 4};
        tab_rect[p] = r;
        if (p == (menu_page == WHO_PAGE ? 8 : menu_page)) {
            g_round(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, fh / 3, RGB(32, 32, 38));
            g_round(dc, r.left, r.top + (r.bottom - r.top) / 4, fh / 4, (r.bottom - r.top) / 2, fh / 8, RGB(196, 40, 40));
        }
        g_text(dc, F.bold, page_names[p], r.left + fh, r.top, r.right - r.left - fh, r.bottom - r.top, 0, p == menu_page ? white : grey);
    }

    int cx = px + sw + fh * 3 / 2, cwid = pw - sw - fh * 3;
    int foot = fh * 2, help = fh * 4;
    int cy = py + head + fh / 2, cbottom = py + ph - foot - help - fh / 2;
    g_text(dc, F.title, page_names[menu_page], cx, cy, cwid, fh * 2, 0, white);
    cy += fh * 5 / 2;
    if (menu_page == ACH_PAGE) {
        draw_ach_list(dc, cx, cy, cwid, py + ph - foot - cy, fh, fh * 3 / 2, F.bold, F.smallreg);
    } else {
        int row = fh * 2, nl = 0; static int lines[MAX_ITEMS * 2];
        const char *sec = NULL;
        for (int i = 0; i < nitems && nl < MAX_ITEMS * 2 - 2; i++) {
            if (items[i].page != menu_page) { SetRectEmpty(&item_rect[i]); continue; }
            if (items[i].section != sec) { sec = items[i].section; lines[nl++] = -1 - i; }
            lines[nl++] = i;
        }
        int vis = (cbottom - cy) / row, sel_line = 0;
        for (int l = 0; l < nl; l++) if (lines[l] == menu_sel) sel_line = l;
        if (menu_follow) {                       /* (the keys, a controller: the chosen one in sight) */
            if (sel_line < menu_scroll + 1) menu_scroll = sel_line > 0 && lines[sel_line - 1] < 0 ? sel_line - 1 : sel_line;
            if (sel_line >= menu_scroll + vis) menu_scroll = sel_line - vis + 1;
        }
        if (menu_scroll > nl - vis) menu_scroll = nl - vis;
        if (menu_scroll < 0) menu_scroll = 0;
        int full = cwid;
        SetRectEmpty(&sb_track);
        if (nl > vis) {                          /* a scroll bar down the right */
            int bw = fh / 3 > 4 ? fh / 3 : 4;
            sb_range = nl - vis;
            sb_vis = vis;
            SetRect(&sb_track, cx + cwid - bw, cy, cx + cwid, cy + vis * row - 2);
            int th = (vis * row - 2) * vis / nl;
            if (th < fh * 2) th = fh * 2;
            int ty = cy + (vis * row - 2 - th) * menu_scroll / sb_range;
            SetRect(&sb_thumb, sb_track.left, ty, sb_track.right, ty + th);
            g_round(dc, sb_track.left, sb_track.top, bw, sb_track.bottom - sb_track.top, bw / 2, RGB(34, 34, 40));
            g_round(dc, sb_thumb.left, sb_thumb.top, bw, th, bw / 2, sb_drag >= 0 ? RGB(150, 150, 158) : RGB(100, 100, 108));
            cwid -= bw + fh / 2;
        }
        int y = cy;
        for (int l = menu_scroll; l < nl && l < menu_scroll + vis; l++, y += row) {
            if (lines[l] < 0) {
                char up[64];
                tr_upper(up, sizeof up, items[-1 - lines[l]].section);
                g_text(dc, F.small, up, cx, y + row / 3, cwid, row * 2 / 3, 0, gold);
                continue;
            }
            int i = lines[l], sel = i == menu_sel;
            RECT r = {cx, y, cx + cwid, y + row - 2};
            item_rect[i] = r;
            if (sel) g_round(dc, cx, y, cwid, row - 2, fh / 3, RGB(31, 31, 36));
            char lab[96];
            bare_label(items[i].label, lab, sizeof lab);
            g_text(dc, F.reg, lab, cx + fh * 3 / 4, y, cwid * 45 / 100, row - 2, 0, sel ? white : RGB(200, 200, 206));
            draw_control(dc, &F, i, cx + cwid * 45 / 100, y, cwid * 55 / 100 - fh * 3 / 4, row - 2, fh, sel);
        }
        for (int l = 0; l < nl; l++)
            if ((l < menu_scroll || l >= menu_scroll + vis) && lines[l] >= 0) SetRectEmpty(&item_rect[lines[l]]);
        cwid = full;

        int hy = py + ph - foot - help;
        g_fill(dc, cx, hy, cwid, 1, line);
        if (items[menu_sel].page == menu_page) {
            wchar_t ws[600];
            MultiByteToWideChar(CP_UTF8, 0, tr(items[menu_sel].hint), -1, ws, 600);
            HGDIOBJ of = SelectObject(dc, F.smallreg);
            SetTextColor(dc, RGB(175, 175, 182));
            RECT hr = {cx, hy + fh / 2, cx + cwid, hy + help - fh / 2};
            DrawTextW(dc, ws, -1, &hr, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS | DT_EDITCONTROL);
            SelectObject(dc, of);
        }
    }

    int fy = py + ph - foot;
    g_fill(dc, px, fy, pw, 1, line);
    static const char *keys[][2] = {{"\xE2\x86\x91\xE2\x86\x93", "Choose"}, {"\xE2\x86\x90\xE2\x86\x92", "Change"}, {"Enter", "Select"},
                                    {"Tab", "Page"}, {"Esc", "Close"}};
    static const char *pads[][2] = {{"D-pad", "Choose / change"}, {"A", "Select"}, {"LB RB", "Page"}, {"B", "Close"}};
    int n = pad_ok ? 4 : 5, x = px + fh * 3 / 2;
    for (int k = 0; k < n; k++) {
        const char *cap = pad_ok ? pads[k][0] : keys[k][0], *what = pad_ok ? pads[k][1] : keys[k][1];
        if (menu_page == ACH_PAGE && !pad_ok && (k == 1 || k == 2)) continue;
        int w = g_text_w(dc, F.small, cap) + fh;
        g_round(dc, x, fy + (foot - fh * 3 / 2) / 2, w, fh * 3 / 2, fh / 4, RGB(52, 52, 60));
        g_text(dc, F.small, cap, x, fy + (foot - fh * 3 / 2) / 2, w, fh * 3 / 2, 2, white);
        x += w + fh / 2;
        int ww = g_text_w(dc, F.smallreg, what);
        g_text(dc, F.smallreg, what, x, fy, ww + 2, foot, 0, grey);
        x += ww + fh * 3 / 2;
    }
    DeleteObject(F.title); DeleteObject(F.bold); DeleteObject(F.reg); DeleteObject(F.small); DeleteObject(F.smallreg);
}

/* The game is paused in here while the panel is open. */
static void menu_pad(void) {
    static WORD prev;
    static DWORD repeat_at;
    pad_update();
    WORD w = pad_ok ? pad_st.Gamepad.wButtons : 0;
    if (pad_ok) {                                /* left stick as the d-pad */
        double lx, ly;
        pad_stick(pad_st.Gamepad.sThumbLX, pad_st.Gamepad.sThumbLY, &lx, &ly, 0);
        if (ly > 0.5) w |= XINPUT_GAMEPAD_DPAD_UP;
        if (ly < -0.5) w |= XINPUT_GAMEPAD_DPAD_DOWN;
        if (lx < -0.5) w |= XINPUT_GAMEPAD_DPAD_LEFT;
        if (lx > 0.5) w |= XINPUT_GAMEPAD_DPAD_RIGHT;
    }
    if (menu_pad_fresh) { prev = w; menu_pad_fresh = 0; return; }
    WORD press = w & ~prev;
    const WORD dirs = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
    DWORD now = GetTickCount();
    if (press & dirs) repeat_at = now + 350;
    else if ((w & dirs) && (int32_t)(now - repeat_at) >= 0) { press |= w & dirs; repeat_at = now + 90; }
    prev = w;
    if (!press) return;
    if (menu_binding >= 0) {                     /* picking a key: B cancels */
        if (press & XINPUT_GAMEPAD_B) menu_binding = -1;
        return;
    }
    if (menu_page == ACH_PAGE) {
        if (press & XINPUT_GAMEPAD_DPAD_UP) ach_scroll--;
        if (press & XINPUT_GAMEPAD_DPAD_DOWN) ach_scroll++;
        if (press & XINPUT_GAMEPAD_LEFT_SHOULDER) menu_set_page(menu_page - 1);
        if (press & XINPUT_GAMEPAD_RIGHT_SHOULDER) menu_set_page(menu_page + 1);
        if ((press & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) ||
            ((press & (XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_RIGHT_THUMB)) &&
             (w & XINPUT_GAMEPAD_LEFT_THUMB) && (w & XINPUT_GAMEPAD_RIGHT_THUMB)))
            menu_toggle();
        return;
    }
    int adjustable = items[menu_sel].type != IT_KEY && items[menu_sel].type != IT_ACTION;
    if (press & XINPUT_GAMEPAD_DPAD_UP) menu_move(-1);
    if (press & XINPUT_GAMEPAD_DPAD_DOWN) menu_move(1);
    if ((press & XINPUT_GAMEPAD_DPAD_LEFT) && adjustable) change(menu_sel, -1);
    if ((press & XINPUT_GAMEPAD_DPAD_RIGHT) && adjustable) change(menu_sel, 1);
    if (press & XINPUT_GAMEPAD_A) change(menu_sel, 1);
    if (press & XINPUT_GAMEPAD_LEFT_SHOULDER) menu_set_page(menu_page - 1);
    if (press & XINPUT_GAMEPAD_RIGHT_SHOULDER) menu_set_page(menu_page + 1);
    if ((press & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) ||
        ((press & (XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_RIGHT_THUMB)) &&
         (w & XINPUT_GAMEPAD_LEFT_THUMB) && (w & XINPUT_GAMEPAD_RIGHT_THUMB)))
        menu_toggle();
}

/* ------------------------------------------------------------ the port's title and pause menus
 * (shell.c has the entries; here they're drawn and carried out) */
unsigned char *port_decode_image(const void *data, size_t n, int *w, int *h);
const uint8_t *title_art_data(size_t *n);
const uint8_t *title_font_data(size_t *n);
static int art_failed;
static int title_art_on(void) { return g_cfg.respect_title && shell_mode() == SH_TITLE && !art_failed; }   /* (behind the settings too) */

static double sh_scale(int *ox, int *oy) {      /* the 640 x 480 layout on the picture: one scale, centred */
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    double s = dh / 480.0;
    *ox = dx + dw / 2 - (int)(320 * s);
    *oy = dy;
    return s;
}
/* The title menu's layout: from the left of the window (the port's picture) or of the game's 4:3 picture. */
static double sh_title_origin(int *ox, int *oy) {
    int x, y, w, h;
    if (title_art_on()) {
        RECT r;
        GetClientRect(hwnd, &r);
        x = y = 0;
        w = r.right;
        h = r.bottom;
    } else picture_area(&x, &y, &w, &h);
    *ox = x;
    *oy = y;
    return h > 0 ? h / 480.0 : 1;
}
static int shell_hover_at(double x, double y) {   /* x, y: the 640 x 480 layout */
    for (int i = 0; i < shell_count(); i++) {
        int lx, ly, lw, lh;
        shell_layout(i, &lx, &ly, &lw, &lh);
        if (x >= lx && x < lx + lw && y >= ly && y < ly + lh) return i;
    }
    return -1;
}
static int shell_title_hover(void) {             /* the menu pointer (the game's 320 x 240) on the title menu */
    int dx, dy, dw, dh, ox, oy;
    picture_area(&dx, &dy, &dw, &dh);
    double s = sh_title_origin(&ox, &oy);
    return shell_hover_at((dx + ptr_x * dw / 320.0 - ox) / s, (dy + ptr_y * dh / 240.0 - oy) / s);
}

/* A rectangle of one colour, see-through (alpha 0-255). */
static void sh_fill(HDC dc, int x, int y, int w, int h, COLORREF c, int alpha) {
    if (w <= 0 || h <= 0) return;
    if (alpha >= 255) { HBRUSH b = CreateSolidBrush(c); RECT r = {x, y, x + w, y + h}; FillRect(dc, &r, b); DeleteObject(b); return; }
    static HDC mdc;
    static HBITMAP bmp;
    static uint32_t *px;
    if (!mdc) {
        BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), 1, 1, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0, 0, 0, 0}}};
        mdc = CreateCompatibleDC(dc);
        bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0);
        if (bmp) SelectObject(mdc, bmp);
    }
    if (!bmp) return;
    *px = (uint32_t)GetRValue(c) << 16 | (uint32_t)GetGValue(c) << 8 | GetBValue(c);
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, (BYTE)alpha, 0};
    AlphaBlend(dc, x, y, w, h, mdc, 0, 0, 1, 1, bf);
}
/* A shade down the left, black fading out to the right (for the words to stand on). */
static void sh_shade(HDC dc, int x, int y, int w, int h) {
    static HDC mdc;
    static HBITMAP bmp;
    if (!mdc) {
        BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), 256, 1, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0, 0, 0, 0}}};
        uint32_t *px;
        mdc = CreateCompatibleDC(dc);
        bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0);
        if (bmp) {
            for (int i = 0; i < 256; i++) px[i] = (uint32_t)(170 - 170 * i / 256) << 24;   /* (black, premultiplied) */
            SelectObject(mdc, bmp);
        }
    }
    if (!bmp || w <= 0 || h <= 0) return;
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    AlphaBlend(dc, x, y, w, h, mdc, 0, 0, 256, 1, bf);
}
/* Text with a shadow: in the box, centred or from the left (middle of the box's height). */
static void sh_text(HDC dc, HFONT f, const char *s, RECT box, int centre, COLORREF c, int shadow) {
    wchar_t ws[200];
    MultiByteToWideChar(CP_UTF8, 0, tr(s), -1, ws, 200);
    HGDIOBJ of = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    UINT fl = (centre ? DT_CENTER : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
    RECT sh = {box.left + shadow, box.top + shadow, box.right + shadow, box.bottom + shadow};
    SetTextColor(dc, RGB(0, 0, 0));
    DrawTextW(dc, ws, -1, &sh, fl);
    SetTextColor(dc, c);
    DrawTextW(dc, ws, -1, &box, fl);
    SelectObject(dc, of);
}

/* RESPeCt's title picture (title_art.c): the moving one, else the still
 * one scaled once to the window (cut to fit, mostly from the left). */
int title_video_frame(double seconds, int bgr, const uint8_t **px, int *w, int *h);
static void draw_title_art(HDC dc, int cw, int ch) {
    static DWORD vlast;
    static int vgone;
    if (!vgone && g_cfg.title_video && cw > 0 && ch > 0) {
        DWORD now = GetTickCount();
        const uint8_t *px;
        int w, h;
        if (title_video_frame(vlast ? (now - vlast) / 1000.0 : 0, 1, &px, &w, &h) < 0) vgone = 1;
        else {
            vlast = now;
            double k = (double)cw / w > (double)ch / h ? (double)cw / w : (double)ch / h;
            int dw = (int)(w * k + 0.5), dh = (int)(h * k + 0.5);
            BITMAPINFO bi = {0};
            bi.bmiHeader.biSize = sizeof bi.bmiHeader;
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            SetStretchBltMode(dc, COLORONCOLOR);
            StretchDIBits(dc, dw - cw > 0 ? -(dw - cw) * 3 / 4 : 0, (ch - dh) / 2, dw, dh, 0, 0, w, h, px, &bi, DIB_RGB_COLORS, SRCCOPY);
            return;
        }
    }
    static HDC mdc;
    static HBITMAP bmp;
    static int bw, bh;
    static unsigned char *src;
    static int sw, sh;
    if (!src && !art_failed) {
        size_t n;
        const uint8_t *d = title_art_data(&n);
        src = port_decode_image(d, n, &sw, &sh);
        if (!src) { art_failed = 1; rt_log("title: the title picture didn't load"); return; }
        for (int i = 0; i < sw * sh; i++) { unsigned char t = src[i * 4]; src[i * 4] = src[i * 4 + 2]; src[i * 4 + 2] = t; }   /* RGBA to BGRA */
    }
    if (!src || cw <= 0 || ch <= 0) return;
    if (!mdc || bw != cw || bh != ch) {
        if (!mdc) mdc = CreateCompatibleDC(dc);
        if (bmp) { SelectObject(mdc, GetStockObject(BLACK_BRUSH)); DeleteObject(bmp); }
        bmp = CreateCompatibleBitmap(dc, cw, ch);
        SelectObject(mdc, bmp);
        bw = cw;
        bh = ch;
        double k = (double)cw / sw > (double)ch / sh ? (double)cw / sw : (double)ch / sh;
        int w = (int)(sw * k + 0.5), h = (int)(sh * k + 0.5);
        int x = w - cw > 0 ? -(w - cw) * 3 / 4 : 0;
        BITMAPINFO bi = {0};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = sw;
        bi.bmiHeader.biHeight = -sh;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        SetStretchBltMode(mdc, HALFTONE);
        SetBrushOrgEx(mdc, 0, 0, NULL);
        StretchDIBits(mdc, x, (ch - h) / 2, w, h, 0, 0, sw, sh, src, &bi, DIB_RGB_COLORS, SRCCOPY);
    }
    BitBlt(dc, 0, 0, cw, ch, mdc, 0, 0, SRCCOPY);
}
static HFONT title_font(int h) {                /* Anton (built in), else Segoe UI */
    static int added;
    if (!added) {
        size_t n;
        DWORD count = 0;
        const uint8_t *d = title_font_data(&n);
        added = AddFontMemResourceEx((void *)d, (DWORD)n, NULL, &count) ? 1 : -1;
    }
    return CreateFontA(h, 0, 0, 0, added > 0 ? FW_NORMAL : FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                       added > 0 ? "Anton" : "Segoe UI");
}

static void sh_items(HDC dc, int ox, int oy, double s, int centred) {
    int sel = shell_sel();
    HFONT f = NULL;
    for (int i = 0; i < shell_count(); i++) {
        const ShellItem *it = shell_item(i);
        int lx, ly, lw, lh;
        shell_layout(i, &lx, &ly, &lw, &lh);
        RECT r = {ox + (int)(lx * s), oy + (int)(ly * s), ox + (int)((lx + lw) * s), oy + (int)((ly + lh) * s)};
        if (!f) f = CreateFontA(-(int)(lh * s * 0.62), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        COLORREF col = !it->enabled ? RGB(90, 90, 96) : i == sel ? RGB(255, 255, 255) : RGB(178, 178, 186);
        if (i == sel && it->enabled) {
            sh_fill(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, RGB(255, 255, 255), 22);
            sh_fill(dc, r.left, r.top, (int)(4 * s) > 2 ? (int)(4 * s) : 2, r.bottom - r.top, RGB(200, 30, 42), 255);
        }
        RECT t = r;
        if (!centred) t.left += (int)(16 * s);
        sh_text(dc, f, it->label, t, centred, col, 2);
    }
    if (f) DeleteObject(f);
}

static void shell_draw_title(HDC dc) {
    RECT cr;
    GetClientRect(hwnd, &cr);
    int ox, oy;
    double s = sh_title_origin(&ox, &oy);
    if (title_art_on()) draw_title_art(dc, cr.right, cr.bottom);
    sh_shade(dc, ox, oy, (int)(330 * s), (int)(480 * s));
    if (title_art_on()) {
        int x = ox + (int)(60 * s);
        HFONT big = title_font((int)(118 * s)), sub = title_font((int)(32 * s));
        RECT a = {x, oy + (int)(46 * s), cr.right, oy + (int)(164 * s)};
        sh_text(dc, big, "RESPeCt", a, 0, RGB(214, 18, 22), (int)(4 * s));
        RECT b = {x + (int)(3 * s), oy + (int)(162 * s), cr.right, oy + (int)(194 * s)};
        sh_text(dc, sub, "RESIDENT EVIL SURVIVOR", b, 0, RGB(206, 206, 212), (int)(2 * s));
        DeleteObject(big);
        DeleteObject(sub);
        HFONT fo = CreateFontA(-(int)(12 * s), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        RECT c = {x, cr.bottom - (int)(26 * s), cr.right, cr.bottom - (int)(12 * s)};
        sh_text(dc, fo, "Resident Evil Survivor \xC2\xA9 CAPCOM CO., LTD. 2000. RESPeCt is an unofficial fan-made PC port.", c, 0, RGB(150, 150, 158), 1);
        DeleteObject(fo);
    }
    sh_items(dc, ox, oy, s, 0);
    int bright = shell_title_bright();
    if (bright < 255) sh_fill(dc, 0, 0, cr.right, cr.bottom, RGB(0, 0, 0), 255 - bright);   /* leaving: fading out with the game's title */
}

static void shell_draw_pause(HDC dc) {
    int ox, oy;
    double s = sh_scale(&ox, &oy);
    int dx, dy, dw, dh;
    picture_area(&dx, &dy, &dw, &dh);
    sh_fill(dc, dx, dy, dw, dh, RGB(0, 0, 0), 150);
    int x0, y0, w0, h0, xn, yn, wn, hn;
    shell_layout(0, &x0, &y0, &w0, &h0);
    shell_layout(shell_count() - 1, &xn, &yn, &wn, &hn);
    int px = ox + (int)((x0 - 30) * s), py = oy + (int)((y0 - 70) * s), pw = (int)((w0 + 60) * s), ph = (int)((yn + hn - y0 + 96) * s);
    sh_fill(dc, px, py, pw, ph, RGB(14, 14, 18), 235);
    sh_fill(dc, px, py, pw, (int)(3 * s) > 2 ? (int)(3 * s) : 2, RGB(200, 30, 42), 255);
    HFONT f = CreateFontA(-(int)(26 * s), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    RECT t = {px, py + (int)(14 * s), px + pw, py + (int)(54 * s)};
    sh_text(dc, f, "PAUSED", t, 1, RGB(255, 255, 255), 2);
    DeleteObject(f);
    sh_items(dc, ox, oy, s, 1);
}

static void title_snap_path(char *out, size_t n) {
    char dir[MAX_PATH];
    GetModuleFileNameA(NULL, dir, MAX_PATH);
    char *sl = strrchr(dir, '\\');
    if (sl) sl[1] = 0;
    char sub[MAX_PATH + 8];
    snprintf(sub, sizeof sub, "%ssaves", dir);
    CreateDirectoryA(sub, NULL);
    snprintf(out, n, "%s\\title-screen.sav", sub);
}

/* Each frame: the title kept to go back to (once a session, the first time
 * its main menu is up), and what the menus can offer. */
static void shell_tick(void) {
    static int snap_taken;
    static uint32_t checked;
    if (!snap_taken && shell_title_up() && g_frame > 400) {
        char p[MAX_PATH + 32];
        title_snap_path(p, sizeof p);
        ss_quiet = 1;
        ss_request_save(p);
        snap_taken = 1;
    }
    if (g_frame - checked >= 30 || shell_mode() == SH_PAUSE) {
        checked = g_frame;
        int any = 0;
        for (int n = 1; n <= SAVE_SLOTS && !any; n++) {
            char path[MAX_PATH + 32];
            slot_path(n, path, sizeof path);
            any = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
        }
        shell_set_have(any, snap_taken);
    }
}

static void shell_do(int a) {
    switch (a) {
    case SA_CONTINUE: pick_latest_slot(); quick_load(); break;
    case SA_SETTINGS: shell_close(); menu_toggle(); break;
    case SA_QUIT: quit = 1; break;
    case SA_RESUME: shell_close(); break;
    case SA_STATUS: shell_close(); shell_inject = 4; shell_inject_bits = PS_START; break;
    case SA_GAME_OPTIONS: shell_close(); shell_inject = 4; shell_inject_bits = PS_SELECT; break;
    case SA_QUICK_SAVE: shell_close(); quick_save(); break;
    case SA_QUICK_LOAD: shell_close(); quick_load(); break;
    case SA_TO_TITLE: {
        char p[MAX_PATH + 32];
        title_snap_path(p, sizeof p);
        shell_close();
        ss_quiet = 1;
        ss_request_load(p);
        break;
    }
    default: break;
    }
}

/* The pause menu: the game waits in here, the last picture under it.
 * Esc (wndproc) closes it; keys, the mouse and a controller move and choose. */
static void shell_run(void) {
    int was = captured;
    set_capture(0);
    if (wave) waveOutPause(wave);
    static const int keys[] = {VK_UP, 'W', VK_DOWN, 'S', VK_RETURN, VK_SPACE, 'F', VK_BACK, VK_LBUTTON, VK_RBUTTON};
    int held[sizeof keys / sizeof keys[0]];
    for (int i = 0; i < (int)(sizeof keys / sizeof keys[0]); i++) held[i] = key_down(keys[i]);   /* (down already: not a press) */
    uint16_t pad_was = 0xFFFF;
    POINT last = {-1, -1};
    int hover = -1;
    while (shell_mode() == SH_PAUSE && !quit && !menu_open) {
        pump();
        if (shell_mode() != SH_PAUSE || quit || menu_open) break;
        uint16_t padb = 0;
        int click = 0, fg = GetForegroundWindow() == hwnd;
        for (int i = 0; i < (int)(sizeof keys / sizeof keys[0]); i++) {
            int d = fg && key_down(keys[i]), press = d && !held[i];
            held[i] = d;
            if (!press) continue;
            switch (keys[i]) {
            case VK_UP: case 'W': padb |= 0x10; hover = -1; break;
            case VK_DOWN: case 'S': padb |= 0x40; hover = -1; break;
            case VK_RETURN: case VK_SPACE: case 'F': padb |= 0x4000; break;
            case VK_BACK: case VK_RBUTTON: shell_close(); break;
            case VK_LBUTTON: click = 1; break;
            }
        }
        {   /* the mouse over the menu */
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(hwnd, &p);
            if (p.x != last.x || p.y != last.y || click) {
                int ox, oy;
                double s = sh_scale(&ox, &oy);
                int h = shell_hover_at((p.x - ox) / s, (p.y - oy) / s);
                if (last.x >= 0 || click) hover = h;
                last = p;
            }
            if (click && hover < 0) click = 0;
        }
        if (pad_ok) {                            /* a controller: the d-pad, A chooses, B or Start goes back */
            int fire;
            double lx, ly;
            uint16_t pb = pad_input(0, &fire, &lx, &ly), pp = pb & ~pad_was;
            pad_was = pb;
            if (pp & 0x10) { padb |= 0x10; hover = -1; }
            if (pp & 0x40) { padb |= 0x40; hover = -1; }
            if (pp & 0x4000) padb |= 0x4000;
            if (pp & (0x2000 | 0x8)) shell_close();
        }
        if (shell_mode() != SH_PAUSE || quit) break;
        int a = shell_input(padb, hover, click);
        shell_input(0, hover, 0);                /* (the next press counts afresh) */
        if (a != SA_NONE) shell_do(a);
        if (shell_mode() != SH_PAUSE || quit || menu_open) break;
        {
            void ra_frame(int paused);
            ra_frame(1);
        }
        if (!gpu_show(0)) {
            RECT cr;
            GetClientRect(hwnd, &cr);
            HDC dc = GetDC(hwnd);
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, cr.right > 0 ? cr.right : 1, cr.bottom > 0 ? cr.bottom : 1);
            HGDIOBJ old = SelectObject(mem, bmp);
            paint(mem);
            BitBlt(dc, 0, 0, cr.right, cr.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
            ReleaseDC(hwnd, dc);
        }
        Sleep(16);
    }
    shell_close();
    if (menu_open) return;                       /* (Settings: the panel takes over, then the game) */
    suppress_keys = 1;
    pending_dx = pending_dy = 0;
    if (wave) waveOutRestart(wave);
    if (was) set_capture(1);
    next_frame.QuadPart = 0;
    last_end.QuadPart = 0;
}

/* RESPeCt's inventory: its canvas over the whole window. */
static void draw_inventory(HDC dc) {
    RECT cr;
    GetClientRect(hwnd, &cr);
    int dirty;
    const uint32_t *c = inv_render(cr.right, cr.bottom, &dirty);
    if (!c) return;
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = cr.right;
    bi.bmiHeader.biHeight = -cr.bottom;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, 0, 0, (DWORD)cr.right, (DWORD)cr.bottom, 0, 0, 0, (UINT)cr.bottom, c, &bi, DIB_RGB_COLORS);
}

/* RESPeCt's HUD: its blocks over the picture (premultiplied, AlphaBlend). */
static void draw_hud(HDC dc, int dx, int dy, int dw, int dh) {
    for (int i = 0; i < HUD_BLOCKS; i++) {
        int x, y, w, h;
        const uint32_t *c = inv_hud_block(i, dw, dh, &x, &y, &w, &h);
        if (!c) continue;
        BITMAPINFO bi = {0};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void *bits = NULL;
        HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
        if (!bmp || !bits) { if (bmp) DeleteObject(bmp); continue; }
        memcpy(bits, c, (size_t)w * (size_t)h * 4);
        HDC mem = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(mem, bmp);
        BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        AlphaBlend(dc, dx + x, dy + y, w, h, mem, 0, 0, w, h, bf);
        SelectObject(mem, old);
        DeleteDC(mem);
        DeleteObject(bmp);
    }
}

/* The game's map in RESPeCt's page: the page drawn round its picture (in
 * four strips: GDI has no clear parts). */
static void draw_map_page(HDC dc) {
    RECT cr;
    GetClientRect(hwnd, &cr);
    int hx, hy, hw, hh;
    const uint32_t *c = inv_map_render(cr.right, cr.bottom, g_widescreen, &hx, &hy, &hw, &hh);
    if (!c) return;
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = cr.right;
    bi.bmiHeader.biHeight = -cr.bottom;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    int W = cr.right, H = cr.bottom;
    const int strip[4][4] = {{0, 0, W, hy}, {0, hy + hh, W, H - hy - hh}, {0, hy, hx, hh}, {hx + hw, hy, W - hx - hw, hh}};
    for (int i = 0; i < 4; i++) {
        int x = strip[i][0], y = strip[i][1], w = strip[i][2], h = strip[i][3];
        if (w <= 0 || h <= 0) continue;
        bi.bmiHeader.biHeight = -h;               /* (the strip's rows as a bitmap of their own: whole, from its top) */
        SetDIBitsToDevice(dc, x, y, (DWORD)w, (DWORD)h, x, 0, 0, (UINT)h, c + (size_t)y * (size_t)W, &bi, DIB_RGB_COLORS);
    }
}

static void menu_run(void) {
    while (menu_open && !quit) {
        pump();
        menu_pad();
        if (!menu_open) break;
        if (menu_binding >= 0 && GetForegroundWindow() == hwnd) poll_binding();
        if (gpu_show(1)) { Sleep(16); continue; }
        RECT cr;
        GetClientRect(hwnd, &cr);
        HDC dc = GetDC(hwnd);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, cr.right > 0 ? cr.right : 1, cr.bottom > 0 ? cr.bottom : 1);
        HGDIOBJ old = SelectObject(mem, bmp);
        paint(mem);
        menu_draw(mem);
        BitBlt(dc, 0, 0, cr.right, cr.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        ReleaseDC(hwnd, dc);
        Sleep(16);
    }
}

/* A movie, or a scene the player has no control in: TEST running
 * (0x8006C118 = 6), the player can't act (0x80062DEC), the status
 * screen isn't open (0x80063B5C), and a scene's script is running
 * (0x800BBB58 or 0x800BBB60). Being hit or grabbed also takes the
 * player's control away (game mode 2), but runs no script: it isn't
 * sped up, even with Space held as the action button. */
static int in_cutscene(void) {
    return g_frame - g_mdec_frame < 8 ||
           (MEM_R32(0x8006C118) == 6 && MEM_R8(0x80062DEC) == 0 && MEM_R16(0x80063B5C) == 0 &&
            MEM_R32(0x800BB19C) != 3 && (MEM_R32(0x800BBB58) || MEM_R32(0x800BBB60)));
}

static int extra_made, screen_hz;              /* extra pictures since the game's last frame; the screen's refresh rate */
static unsigned extra_sum;

/* Auto resolution: the game falling behind (most frames of the last few
 * seconds finished late) at a resolution above 1x: one step lower, with a
 * message. Never raised again by itself; F1 > Video sets it back. With the
 * graphics card, by the card's own work and not by late frames (those are
 * the CPU's as often, and lowering it to 1x on a fast PC helped nobody):
 * only when it needs nearly all of a frame's time with no extra pictures
 * made (smooth_pace), and to 2x at the lowest. */
static void auto_resolution(int late) {
    static int frames, lates, quiet = 300;
    int card = render_gpu_active();
    if (card) late = !extra_made && smooth_pace_card() > 1000.0 / 59.83 * 0.9;
    if (!g_cfg.auto_resolution || menu_open || render_scale() <= (card ? 2 : 1)) { frames = lates = 0; return; }
    if (quiet > 0) { quiet--; return; }                 /* just started or changed */
    frames++;
    lates += late;
    if (frames < 120) return;
    int drop = lates * 10 >= frames * 6;
    if (drop || !card) rt_log("auto resolution: %d of %d frames late at %dx", lates, frames, render_scale());
    frames = lates = 0;
    if (!drop) return;
    int s = render_scale() - 1;
    g_cfg.resolution_scale = s;
    render_set_scale(s);
    grab_frame();
    save_settings();
    char m[160];
    snprintf(m, sizeof m, tr("Resolution lowered to %dx to keep the game at full speed (Esc > Display)"), s);
    show_toast(m);
    quiet = 180;                                        /* (then looks again: 4x to 1x in seconds, not most of a minute) */
}

/* Called by the runtime at every vblank: show the frame, read input, and
 * wait for the next 1/59.94 s tick. */
/* Smooth camera on a screen faster than 60 Hz: between the game's own
 * frames, a picture for every refresh of the screen (smooth.c draws the
 * camera as it is by then). Each waits for the screen's refresh first
 * (DwmFlush), so each refresh gets one. */
static unsigned log_extra_pictures(void) { unsigned v = extra_sum; extra_sum = 0; return v; }
static int log_screen_hz(void) { return screen_hz; }
static int smooth_extra(LONGLONG left) {
    extern double g_smooth_lead;
    if ((!g_cfg.smooth_camera && !g_cfg.smooth_motion) || menu_open || !gpu_shows()) return 0;
    static DWORD checked;
    static int hz;
    if (!checked || GetTickCount() - checked > 2000) {
        checked = GetTickCount();
        MONITORINFOEXA mi;
        mi.cbSize = sizeof mi;
        DEVMODEA dm;
        memset(&dm, 0, sizeof dm);
        dm.dmSize = sizeof dm;
        hz = 60;
        if (GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), (MONITORINFO *)&mi) &&
            EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
            hz = (int)dm.dmDisplayFrequency;
        screen_hz = hz;
    }
    if (extra_made >= smooth_pace_cap()) return 0;   /* the card's busy enough */
    if (hz < 65) return 0;                       /* 60 Hz: the game's own refreshes are every one there is */
    LONGLONG rp = qpf.QuadPart / hz;
    /* Only one that's done before the game's next frame: the wait for the
     * refresh and the picture itself (as long as they've been taking). */
    static LARGE_INTEGER last;
    static double cost = 1;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double ms = 1000.0 / (double)qpf.QuadPart, to = (double)rp * ms;
    LONGLONG since = now.QuadPart - last.QuadPart;
    if (last.QuadPart && since < qpf.QuadPart / 5) to = (double)(rp - since % rp) * ms;
    if (!smooth_extra_fits((double)left * ms, to, cost)) return 0;   /* the game's next frame first */
    static HRESULT(WINAPI * flush)(void);
    static int loaded;
    if (!loaded) {
        loaded = 1;
        HMODULE m = LoadLibraryA("dwmapi.dll");
        if (m) flush = (HRESULT(WINAPI *)(void))(void *)GetProcAddress(m, "DwmFlush");
    }
    if (!flush || FAILED(flush())) {             /* no compositor to wait for: by the clock */
        QueryPerformanceCounter(&now);
        if (now.QuadPart - last.QuadPart < rp) return 0;
    }
    QueryPerformanceCounter(&last);
    smooth_even((double)last.QuadPart * ms);
    g_smooth_lead = 1.0 / hz;                     /* seen at the next refresh */
    grab_frame();
    gpu_show(0);
    g_smooth_lead = 0;
    QueryPerformanceCounter(&now);
    {
        double c = (double)(now.QuadPart - last.QuadPart) * ms;
        cost += ((c > 20 ? 20 : c) - cost) / 8;
    }
    extra_made++;
    fps_extra++;
    extra_sum++;
    return 1;
}

/* The window and the screen it's on, when they change. */
static void log_display(void) {
    static RECT was;
    static DWORD at;
    static int full = -1;
    if (at && GetTickCount() - at < 2000) return;
    at = GetTickCount();
    RECT r;
    GetClientRect(hwnd, &r);
    if (IsIconic(hwnd) || (EqualRect(&r, &was) && full == g_cfg.fullscreen)) return;
    was = r;
    full = g_cfg.fullscreen;
    MONITORINFOEXA mi;
    mi.cbSize = sizeof mi;
    DEVMODEA dm;
    memset(&dm, 0, sizeof dm);
    dm.dmSize = sizeof dm;
    if (!GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), (MONITORINFO *)&mi) || !EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm)) return;
    rt_log("display: the picture %ldx%ld, %s; the screen %lux%lu at %lu Hz, %d connected", r.right, r.bottom, full ? "fullscreen" : "in a window",
           dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency, GetSystemMetrics(SM_CMONITORS));
}

void plat_frame(void) {
    log_frame();
    log_display();
    if (g_frame == 1 || g_frame % 300 == 0)
        rt_log("frame %u (last loop %08X)", g_frame, g_poll_pc);
    { const char *cast_said(void); const char *c = g_frame > 1650 ? cast_said() : NULL; if (c) show_toast(c); }   /* (at the title: the BioRand folder's characters) */
    if (g_frame == 120) {                        /* mods in use (modfs.c): say so once */
        int modfs_used(void), modfs_mods(void), modfs_skipped(void), modfs_extracted(void);
        char m[192] = "";
        size_t l = 0;
        if (modfs_extracted()) l += (size_t)snprintf(m, sizeof m, tr("%d originals written to the extract folder. "), modfs_extracted());
        if (modfs_skipped())
            snprintf(m + l, sizeof m - l, tr("Mods: %d files from %d mods; %d not used (why: resurv.log)"), modfs_used(), modfs_mods(), modfs_skipped());
        else if (modfs_used())
            snprintf(m + l, sizeof m - l, tr("Mods: %d files from %d mods (details in resurv.log)"), modfs_used(), modfs_mods());
        if (m[0]) show_toast(m);
    }
    /* Fast start: run the boot (disc check, logos, warnings) flat out until
     * just before the title screen, unless a key is pressed. The boot takes
     * the same number of frames on every machine. */
    pad_update();
    {   /* L3 + R3: the settings panel */
        static int was;
        int both = pad_down(XINPUT_GAMEPAD_LEFT_THUMB) && pad_down(XINPUT_GAMEPAD_RIGHT_THUMB);
        if (both && !was && !menu_open) { menu_toggle(); pad_sprint = 0; }
        was = both;
    }
    int fast = g_cfg.skip_intro && g_frame < 1560 && !any_key_pressed;
    int blind = fast;                            /* skipped by a setting: not drawn or shown at all, so a slow machine is through it as soon as it can be */
    /* Space held during a door / room change: run it at full speed. The
     * room-change sequence (func_8009016C) keeps its step in 0x800B3D2C
     * (1-14) while it runs. */
    {
        int16_t step = (int16_t)MEM_R16(0x800B3D2C);
        if (step >= 1 && step <= 14 && ff_held()) fast = 1;
        /* Skip door transitions (the setting): the same by itself, but in
         * the last step (14, the fade in) only briefly: a room's opening
         * cutscene plays during it, and that's the other setting's. */
        static int in14;
        in14 = step == 14 ? in14 + 1 : 0;
        if (g_cfg.skip_doors && step >= 1 && (step <= 13 || in14 <= 30)) fast = blind = 1;
    }
    /* Space held during a cutscene or a movie: fast-forward it. */
    cutscene_frames = in_cutscene() ? cutscene_frames + 1 : 0;
    int skippable;
    {   /* An event the player started (picking up an item, checking
         * something: a button pressed just before it) isn't a cutscene to
         * skip: it waits for the player, who wants to see it. Unless the
         * camera then moves (GsWSMATRIX, the view): a scene the check
         * started, which is skipped from there. */
        extern uint32_t g_pickup_frame;               /* item_pickup.c */
        int picking = g_pickup_frame && g_frame - g_pickup_frame < 90;
        static uint32_t act_frame;
        static int player_event;
        static uint32_t view0[8];
        uint32_t view[8];
        for (int i = 0; i < 8; i++) view[i] = MEM_R32(0x80065BB0u + 4u * (uint32_t)i);
        if (game_player_in_control() && ((g_input.buttons & (PS_CROSS | PS_CIRCLE | PS_SQUARE | PS_TRIANGLE)) || g_input.mouse_left || g_input.gun_trigger)) act_frame = g_frame;   /* (the mouse or the gun: the game's OK, which picks things up) */
        if (cutscene_frames == 1) {
            player_event = g_frame - act_frame < 15 || game_item_at_hand(); memcpy(view0, view, sizeof view); cut_by_player = player_event;
            if (g_cfg.skip_cutscenes) rt_log("skip: a cutscene starts (a button %u frames before: %s)", (unsigned)(g_frame - act_frame), player_event ? "the player's, shown" : "skipped");
        }
        { static int was; if (was && !cutscene_frames && g_cfg.skip_cutscenes) rt_log("skip: the cutscene ends after %d frames", was); was = cutscene_frames; }
        if (!cutscene_frames) player_event = cut_by_player = 0;
        if (player_event) {
            int moved = 0;
            for (int i = 0; i < 9; i++) {                 /* the rotation (4096 = 1.0) */
                int d = (int16_t)(view[i / 2] >> (i % 2 * 16)) - (int16_t)(view0[i / 2] >> (i % 2 * 16));
                if (d > 40 || d < -40) moved = 1;
            }
            for (int i = 5; i < 8; i++) {                 /* the translation */
                int d = (int32_t)view[i] - (int32_t)view0[i];
                if (d > 300 || d < -300) moved = 1;
            }
            /* An item being picked up turns the camera to it and back: never
             * skipped (the screen went black for a moment, twice), so the
             * view a scene is told by is the one after that. The turn comes
             * first, up to 70 frames or so before the pick-up itself: only
             * what goes on for longer without one is a scene. */
            static int moved_for;
            if (picking) { memcpy(view0, view, sizeof view); moved = 0; }
            moved_for = !moved ? 0 : cutscene_frames == 1 ? 1 : moved_for + 1;
            if (moved_for >= 90) { player_event = 0; moved_for = 0; if (g_cfg.skip_cutscenes) rt_log("skip: the camera moved: skipped from here"); }
        }
        skippable = cutscene_frames && !player_event && !picking;
        cut_bars = g_widescreen && skippable;       /* draw_overlays: a cutscene is 4:3 */
    }
    if (cutscene_frames && (ff_held() || (g_cfg.skip_cutscenes && skippable))) fast = 1;   /* (the ones the game can't skip, with the setting) */
    if (skippable && g_cfg.skip_cutscenes) blind = 1;
    {   /* A message box waits for the player's button (an item's "you got",
         * a question, a line of a scene): it's shown, never run past or
         * blacked out, even in a cutscene being skipped (picking up the
         * key from the body: the walk up to it starts the scene, no button). */
        static uint32_t in_control_frame;
        static int msg_was, msg_player;
        int msg = MEM_R32(0x800BA9F4u) != 0;
        if (game_player_in_control()) in_control_frame = g_frame;
        if (msg && !msg_was) {
            msg_player = g_frame - in_control_frame < 30 || cut_by_player;
            if (g_cfg.skip_cutscenes && cutscene_frames)
                rt_log("skip: a message (control %u frames before, cutscene %s): shown", (unsigned)(g_frame - in_control_frame), cut_by_player ? "the player's" : "not the player's");
        }
        msg_was = msg;
        (void)msg_player;
        if (msg) { if (cutscene_frames && !ff_held()) fast = 0; blind = 0; }
        {   /* the 4:3 bars: none in a scene with the player's messages; and only
             * once the want has held for a moment (a scripted event's flags
             * come and go: the bars flickered) */
            static int msg_in_cut, bars_on, bars_count;
            if (!cutscene_frames) msg_in_cut = bars_on = bars_count = 0;
            else if (msg || (MEM_R32(0x800BBB64u) == 0 && MEM_R32(0x8006C118) == 6)) msg_in_cut = 1;   /* (an item being picked up: its message comes 50 frames later) */
            int want = cut_bars && !msg_in_cut && !blind;   /* (skipped: the screen is black, and what's shown next isn't a cutscene) */
            if (msg_in_cut || blind) bars_on = bars_count = 0;   /* (off at once: they'd stand over the message a moment) */
            else if (want != bars_on) { if (++bars_count >= (want ? 60 : 12)) { bars_on = want; bars_count = 0; } }   /* (on after 1 s: a scene's message can come that late) */
            else bars_count = 0;
            cut_bars = bars_on;
            { static int was; if (was != cut_bars) rt_log("bars: %s, %d frames into the cutscene", cut_bars ? "on" : "off", cutscene_frames); was = cut_bars; }
        }
        static int black_run;                    /* (a long skip, the screen black: a note that it's not frozen) */
        black_run = blind && cutscene_frames && skippable ? black_run + 1 : 0;
        if (black_run == 150) show_toast("Skipping the cutscene...");
    }
    if (inv_busy()) fast = 1;                    /* RESPeCt's inventory: the game carrying out a choice, as fast as it goes */
    if (ff_held() || !fast) blind = 0;           /* (held: fast-forward, to watch) */
    { extern int g_gpu_skip; g_gpu_skip = blind; }                          /* gpu.c */
    audio_silent = blind || inv_busy();          /* and not heard: scraps of every sound in it, run together, are no good to anyone (the inventory's quick work too) */
    if (first_start) {
        /* First start, and the graphics card can't draw for us (no double
         * precision in its shaders, say): the processor draws every pixel,
         * and the 4x picked for a PC that has a card to draw on is far too
         * much for it. Start low; the setting's the player's to raise. */
        first_start = 0;
        if (render_scale() > 2 && !render_gpu_active()) {
            g_cfg.resolution_scale = 2;
            render_set_scale(2);
            rt_log("settings: first start, and the graphics card can't be used: resolution 2x");
            save_settings();
        }
    }
    LARGE_INTEGER t0, t1;
    double game_ms = 0;
    QueryPerformanceCounter(&t0);
    int behind_now = last_end.QuadPart - next_frame.QuadPart > qpf.QuadPart / 250;   /* (this frame began late, not: the game took a while in it) */
    {   /* how long the game took since the last frame (for the log) */
        if (last_end.QuadPart) {
            double ms = (double)(t0.QuadPart - last_end.QuadPart) * 1000.0 / (double)qpf.QuadPart;
            game_ms = ms;
            sum_frame_ms += ms;
            n_frame_ms++;
        }
        if (last_end.QuadPart && !fast && !blind && !menu_open && (g_cfg.smooth_camera || g_cfg.smooth_motion) && gpu_shows() &&
            (!smooth_pace_cap() || screen_hz < 65)) {
            /* the picture at the same moment of every frame (smooth_pace.c) */
            LONGLONG at = last_end.QuadPart + (LONGLONG)(smooth_phase((double)(t0.QuadPart - last_end.QuadPart) * 1000.0 / (double)qpf.QuadPart) *
                                                         (double)qpf.QuadPart / 1000.0);
            while (t0.QuadPart < at) {
                if (at - t0.QuadPart > qpf.QuadPart / 500) Sleep(1);
                QueryPerformanceCounter(&t0);
            }
        }
        fps_frame(t0.QuadPart, qpf.QuadPart);
        rgpu_frame_tick();
        g_sync_count = g_sync_ops = 0;
    }
    /* fast-forwarding: still shown 60 times a second (wall clock), however
     * many game frames that is */
    static LARGE_INTEGER last_paint;
    /* The sound's queue is running low and the game is behind: a picture now
     * and then isn't shown. Where showing one waits for the screen (a driver's
     * vsync), the game could never go faster than the screen to make up for
     * a hitch: every one took a little more off the queue, until it ran dry. */
    static int since_skip;
    int late = !fast && !blind && wave && next_frame.QuadPart && ++since_skip >= 4
        && aout_low()
        && behind_now;
    if (late) since_skip = 0;
    /* (a skip by a setting: only a few pictures a second, which are the
     * black: gpu.c gives the display as off, in place of the last frame standing still) */
    if (late) {}
    else if (blind ? t0.QuadPart - last_paint.QuadPart >= qpf.QuadPart / 8 : (!fast || t0.QuadPart - last_paint.QuadPart >= qpf.QuadPart / 60)) {
        last_paint = t0;
        if (!fast) smooth_even((double)t0.QuadPart * 1000.0 / (double)qpf.QuadPart);
        grab_frame();
        if (!gpu_show(0)) {
            HDC dc = GetDC(hwnd);
            paint_whole(dc);
            ReleaseDC(hwnd, dc);
        }
    }
    QueryPerformanceCounter(&t1);
    {
        double ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)qpf.QuadPart;
        sum_paint_ms += ms;
        n_paint_ms++;
    }
    pump();
    {   /* RetroAchievements (ra.c): this vertical blank's checks; a new login token kept */
        void ra_frame(int paused);
        int ra_settings_changed(void);
        ra_frame(menu_open);
        if (ra_settings_changed()) save_settings();
    }
    shell_tick();
    int stopped = shell_mode() == SH_PAUSE || menu_open;   /* (not the game's own time: not for the log) */
    if (shell_mode() == SH_PAUSE) shell_run();   /* the pause menu */
    if (menu_open) menu_run();
    if (quit) {
        set_capture(0);
        rumble_apply();                          /* (quit: still) */
        if (n_frame_ms > 60) log_timing();       /* (a short session's, too) */
        log_close();
        ExitProcess(0);
    }
    read_input();
    if (blind) aout_quiet();
    if (fast) {
        /* Fast-forwarding (Space held at a door, in a cutscene): the sound
         * still goes out, as much of it as keeps the device playing, the
         * rest is skipped. Draining it all left the device with nothing:
         * a gap, and a crackle, at every door taken with Space (run) held. */
        audio_pump_to(audio_target);
        int16_t junk[1024 * 2];
        while (spu_take_samples(junk, 1024) > 0) {}
        next_frame.QuadPart = 0;
        last_end.QuadPart = 0;
        return;
    }
    audio_pump();
    /* Pace to the PS1's frame rate (263 lines of 2152 cycles at 33.8688 MHz,
     * about 59.83 Hz), nudged by the audio queue so sound never drifts. */
    LARGE_INTEGER now, worked;
    QueryPerformanceCounter(&now);
    worked = now;
    LONGLONG period = qpf.QuadPart * (263LL * 2152) / CPU_HZ;
    {
        /* (next_frame: still when this one began, so its end is a period on) */
        LONGLONG over = next_frame.QuadPart ? now.QuadPart - next_frame.QuadPart - period : 0;
        smooth_pace(rgpu_last_ms(), extra_made, (double)over * 1000.0 / (double)qpf.QuadPart);
        if (screen_hz >= 65 && (g_cfg.smooth_camera || g_cfg.smooth_motion) && !menu_open && !in_cutscene()) {
            int s = smooth_pace_advice(render_scale());
            if (s) { char m[240]; snprintf(m, sizeof m, tr("At %dx the graphics card has no time for more than 60 pictures a second. %dx: more, as smooth as your screen (Resolution, Esc > Display)"), render_scale(), s); show_toast(m); }
        }
        auto_resolution(over > period / 8);
        late_frames += over > period / 8;
        if (n_paint_ms >= 3600) log_timing();    /* about once a minute, whether anything's wrong or not */
        extra_made = 0;
    }
    int q = audio_queued();
    if (wave && q > audio_target + 2) period += period / 50;
    else if (wave && aout_low()) period -= period / 20;      /* (nearly dry: refill sooner) */
    else if (wave && q < audio_target - 2) period -= period / 50;
    if (next_frame.QuadPart == 0 || now.QuadPart - next_frame.QuadPart > period * 4)
        next_frame = now;                    /* fell far behind: don't try to catch up */
    next_frame.QuadPart += period;
    for (;;) {
        QueryPerformanceCounter(&now);
        LONGLONG left = next_frame.QuadPart - now.QuadPart;
        if (left <= 0) break;
        if (smooth_extra(left)) continue;
        if (left > qpf.QuadPart / 500) Sleep(1);
    }
    QueryPerformanceCounter(&now);
    if (last_end.QuadPart && !stopped) {         /* (audio_out.c's log: where a long frame's time went) */
        double k = 1000.0 / (double)qpf.QuadPart;
        aout_frame(game_ms, (double)(t1.QuadPart - t0.QuadPart) * k,
                   (double)(worked.QuadPart - t1.QuadPart) * k, (double)(now.QuadPart - last_end.QuadPart) * k);
    }
    last_end = now;
}

int plat_quit(void) { return quit; }

void plat_fatal(const char *msg) {
    char text[768];
    set_capture(0);
    snprintf(text, sizeof text,
             "The game hit something the PC port doesn't handle yet:\n\n%s\n\n"
             "Details are in resurv.log next to the program.", msg);
    MessageBoxA(hwnd, text, "RESPeCt", MB_ICONERROR);
}

/* HD texture pack: see setup_win32.c (a folder next to the exe, or the
 * archive it came in, or where the texture_pack setting says). */
int setup_texture_pack(HWND owner, const char *configured, char *out, size_t n);
/* RetroAchievements' web requests (ra.c): WinHTTP, on ra.c's threads. The
 * answer's HTTP status, or -1 if there was none. */
static int win_http(const char *url, const char *post, const char *ctype, const char *ua, char **body, size_t *len) {
    *body = NULL;
    *len = 0;
    wchar_t wurl[2048], wua[256], host[256], path[2048], extra[2048];
    MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048);
    MultiByteToWideChar(CP_UTF8, 0, ua, -1, wua, 256);
    URL_COMPONENTS uc = {0};
    uc.dwStructSize = sizeof uc;
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
    uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) return -1;
    wchar_t target[4096];
    _snwprintf(target, 4096, L"%ls%ls", path, extra);
    target[4095] = 0;
    int status = -1;
    HINTERNET s = WinHttpOpen(wua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, uc.nPort, 0) : NULL;
    HINTERNET r = c ? WinHttpOpenRequest(c, post ? L"POST" : L"GET", target, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                         uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
    if (r) {
        WinHttpSetTimeouts(s, 10000, 10000, 30000, 30000);
        wchar_t hdr[256] = L"";
        if (post) {
            wchar_t wct[128];
            MultiByteToWideChar(CP_UTF8, 0, ctype ? ctype : "application/x-www-form-urlencoded", -1, wct, 128);
            _snwprintf(hdr, 256, L"Content-Type: %ls\r\n", wct);
            hdr[255] = 0;
        }
        DWORD pl = post ? (DWORD)strlen(post) : 0;
        if (WinHttpSendRequest(r, post ? hdr : WINHTTP_NO_ADDITIONAL_HEADERS, post ? (DWORD)-1L : 0, (LPVOID)post, pl, pl, 0) &&
            WinHttpReceiveResponse(r, NULL)) {
            DWORD st = 0, sz = sizeof st;
            if (WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &sz,
                                    WINHTTP_NO_HEADER_INDEX))
                status = (int)st;
            size_t cap = 0;
            for (;;) {
                DWORD avail = 0, got = 0;
                if (!WinHttpQueryDataAvailable(r, &avail) || !avail) break;
                if (*len + avail + 1 > cap) { cap = (*len + avail + 1) * 2; *body = realloc(*body, cap); }
                if (!WinHttpReadData(r, *body + *len, avail, &got) || !got) break;
                *len += got;
            }
            if (*body) (*body)[*len] = 0;
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return status;
}

static void open_texture_pack(void) {
    char dir[MAX_PATH * 2];
    if (setup_texture_pack(hwnd, g_cfg.texture_pack, dir, sizeof dir)) texpack_open(dir);
}

/* Disc image: see setup_win32.c. */
int setup_find_disc(HWND owner, const char *arg, const char *ini, char *path, size_t n);
static int find_disc(char *path, size_t n, const char *cmdline_arg) {
    char ini[MAX_PATH];
    GetModuleFileNameA(NULL, ini, MAX_PATH);
    char *slash = strrchr(ini, '\\');
    if (slash) strcpy(slash + 1, "resurv.ini");
    return setup_find_disc(hwnd, cmdline_arg, ini, path, n);
}

int prepare_main(const char *base, int argc, char **argv,
                 int (*unpack)(const char *base, const char *archive, char *why, size_t wn));
int setup_unpack_hd(const char *base, const char *archive, char *why, size_t wn);

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev;
    if (__argc > 1 && !strcmp(__argv[1], "--prepare")) {   /* RecompLauncher's setup step: no window (prepare.c) */
        char base[MAX_PATH];
        GetModuleFileNameA(NULL, base, MAX_PATH);
        char *sl = strrchr(base, '\\');
        if (sl) sl[1] = 0;
        return prepare_main(base, __argc, __argv, setup_unpack_hd);
    }
    char disc[MAX_PATH];
    char arg[MAX_PATH] = "";
    if (cmd && *cmd) {
        snprintf(arg, sizeof arg, "%s", cmd);
        if (arg[0] == '"') { memmove(arg, arg + 1, strlen(arg)); char *q = strchr(arg, '"'); if (q) *q = 0; }
    }
    char logpath[MAX_PATH];
    GetModuleFileNameA(NULL, logpath, MAX_PATH);
    char *slash = strrchr(logpath, '\\');
    if (slash) strcpy(slash + 1, "resurv.log");
    log_open(logpath);

    {
        char ini[MAX_PATH];
        GetModuleFileNameA(NULL, ini, MAX_PATH);
        char *sl = strrchr(ini, '\\');
        if (sl) strcpy(sl + 1, "resurv.ini");
        snprintf(ini_path, sizeof ini_path, "%s", ini);
        int fresh = GetFileAttributesA(ini) == INVALID_FILE_ATTRIBUTES;
        first_start = fresh;
        config_load(ini);
        if (fresh) {
            /* First start: a resolution this CPU can draw (it draws every
             * frame; the graphics card doesn't help). */
            SYSTEM_INFO si0;
            GetSystemInfo(&si0);
            int n = (int)si0.dwNumberOfProcessors;
            g_cfg.resolution_scale = n >= 16 ? 4 : n >= 8 ? 3 : n >= 4 ? 2 : 1;
            rt_log("settings: first start, %d threads: resolution %dx", n, g_cfg.resolution_scale);
            save_settings();
        }
        config_log(1);
        load_bindings();
        rt_set_look_limit(g_cfg.look_limit);
        g_cheat_god = g_cfg.god_mode;
        { extern int g_exploding_heads, g_arms_off; g_exploding_heads = g_cfg.exploding_heads; g_arms_off = g_cfg.arms_off; }
        g_cheat_infinite_ammo = g_cfg.infinite_ammo;
        g_cheat_no_reload = g_cfg.no_reload;
    {   /* the modifiers and the debug menu (decomp/cheats.c) */
        extern int g_mod_enemy_health, g_mod_enemy_damage, g_mod_ammo, g_mod_player_speed;
        g_mod_enemy_health = g_cfg.enemy_health;
        g_mod_enemy_damage = g_cfg.enemy_damage;
        g_mod_ammo = g_cfg.ammo_found;
        g_mod_player_speed = g_cfg.player_speed;
    }
        g_opt_fov = g_cfg.field_of_view;
    { extern int g_opt_movie_upscale; g_opt_movie_upscale = g_cfg.movie_upscaling; g_depth_buffer = g_cfg.depth_buffer; g_gap_fill = g_cfg.gap_fill; { extern int g_smooth_camera, g_smooth_motion; g_smooth_camera = g_cfg.smooth_camera; g_smooth_motion = g_cfg.smooth_motion; } { extern int g_brightness, g_persp, g_smooth_tex, g_true_color; g_brightness = g_cfg.brightness; g_persp = g_cfg.perspective; g_smooth_tex = g_cfg.smooth_textures; g_true_color = g_cfg.true_color; } g_hd_textures = g_cfg.hd_textures; g_hd_budget = (size_t)g_cfg.hd_texture_memory << 20; }
        apply_audio();
        pick_latest_slot();
        extern int g_opt_scale, g_opt_threads;
        g_opt_scale = g_cfg.resolution_scale;
        { extern int g_gpu; g_gpu = g_cfg.graphics_card; }
        g_opt_widescreen = g_cfg.widescreen;
        g_subpixel = g_cfg.subpixel;
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        g_opt_threads = (int)si.dwNumberOfProcessors;
        frame_buf = calloc((size_t)2560 * 1920, sizeof *frame_buf);
    }
    SetUnhandledExceptionFilter(crash_handler);
    coro_init();
    SetProcessDPIAware();
    timeBeginPeriod(1);
    QueryPerformanceFrequency(&qpf);

    WNDCLASSA wc = {0};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(inst, MAKEINTRESOURCE(1));
    wc.lpszClassName = "resurv";
    RegisterClassA(&wc);
    RECT r = {0, 0, 1280, 960};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    hwnd = CreateWindowA("resurv", "RESPeCt - Resident Evil Survivor", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                         r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    ShowWindow(hwnd, show);
    if (g_cfg.fullscreen) toggle_fullscreen();

    RAWINPUTDEVICE rid = {0x01, 0x02, 0, hwnd};          /* generic desktop, mouse */
    RegisterRawInputDevices(&rid, 1, sizeof rid);

    if (!find_disc(disc, sizeof disc, arg)) return 0;
    {
        /* memory cards live next to the exe */
        static char dir[MAX_PATH];
        GetModuleFileNameA(NULL, dir, MAX_PATH);
        char *sl = strrchr(dir, '\\');
        if (sl) sl[1] = 0;
        card_set_dir(dir);
        extern char g_mods_dir[1024], g_movie_dump[1024];   /* mods: the mods folder next to the exe (modfs.c) */
        snprintf(g_mods_dir, sizeof g_mods_dir, "%smods", dir);
        snprintf(g_movie_dump, sizeof g_movie_dump, "%smovie_dump", dir);   /* when there's one: the movies' pictures */
        DWORD at = GetFileAttributesA(g_movie_dump);
        if (at == INVALID_FILE_ATTRIBUTES || !(at & FILE_ATTRIBUTE_DIRECTORY)) g_movie_dump[0] = 0;
        mods_folder(dir);
    }
    open_texture_pack();
    audio_init();
    {
        void ra_set_http(int (*fn)(const char *, const char *, const char *, const char *, char **, size_t *), const char *platform);
        void ra_set_toast(void (*fn)(const char *msg));
        ra_set_http(win_http, "Windows");
        ra_set_toast(show_toast);
    }
    log_watch(hwnd);
    if (!rt_boot(disc)) {
        char msg[512];
        snprintf(msg, sizeof msg, "Couldn't start the game from\n%s", disc);
        MessageBoxA(hwnd, msg, "RESPeCt", MB_ICONERROR);
        return 1;
    }
    return 0;
}
