/* RetroAchievements (retroachievements.org), through its library rcheevos
 * (third_party/rcheevos, MIT). The set made for the original game is used
 * as it is: its conditions read the PlayStation's memory, and the game's
 * memory here is the original's. As RetroAchievements asks of decomp and
 * recomp ports: casual mode only (never hardcore), the existing set as is,
 * and a User-Agent that says what this is.
 *
 * The front end gives a way to make web requests (ra_set_http) and to show
 * a message (ra_set_toast), and calls ra_frame() once a vertical blank.
 * Requests run on threads of their own; their answers are handed to
 * rcheevos here, on the game's thread, in ra_frame. */
#ifdef _WIN32
#include <windows.h>                  /* before rt.h: its R macro clashes with winnt.h */
#else
#include <pthread.h>
#endif
#include "rt.h"
#include "logbook.h"
#include "config.h"
#include "lang.h"
#include "rc_client.h"
#include "rc_hash.h"
#include "ra_popup.h"
#include "rl_achievements.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef RESPECT_VERSION
#define RESPECT_VERSION "dev"
#endif

typedef int (*RaHttpFn)(const char *url, const char *post, const char *content_type, const char *user_agent,
                        char **body, size_t *len);
static RaHttpFn http;
static void (*toast)(const char *msg);
static const char *platform = "";

void ra_set_http(RaHttpFn fn, const char *platform_name) { http = fn; platform = platform_name ? platform_name : ""; }
void ra_set_toast(void (*fn)(const char *msg)) { toast = fn; }

static rc_client_t *client;
static int started, settings_changed, game_loaded;
static char user_agent[160];

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...) {
    char m[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(m, sizeof m, fmt, ap);
    va_end(ap);
    rt_log("achievements: %s", m);           /* (the log: in English) */
    va_start(ap, fmt);
    vsnprintf(m, sizeof m, tr(fmt), ap);
    va_end(ap);
    if (toast) toast(m);
}

int ra_settings_changed(void) { int c = settings_changed; settings_changed = 0; return c; }
int ra_active(void) { return client != NULL && game_loaded; }

/* ------------------------------------------------------------ memory
 * The PlayStation's memory as RetroAchievements numbers it: RAM from 0
 * (2 MB), then the scratchpad at 0x200000. */
/* The GPU driver's queue (0x8006A210, 64 entries of 0x60 bytes, the
 * function first): on the console commands wait there while the GPU is
 * busy, and the game's set checks a byte of the first one (0x6A212 = 3:
 * a function at 0x8003xxxx, "the game is running"). Here they run at once
 * and the queue stays empty, so an empty entry reads as the console's
 * would: the last function handed to it since the driver's reset. */
static uint8_t queue_byte(uint32_t a) {
    extern uint32_t g_gpu_queued_func;
    uint8_t v = MEM_R8(0x80000000u + a);
    uint32_t off = (a - 0x6A210u) % 0x60u, entry = a - off;
    if (off < 4 && g_gpu_queued_func && !MEM_R32(0x80000000u + entry)) v = (uint8_t)(g_gpu_queued_func >> (8 * off));
    return v;
}

static uint32_t read_memory(uint32_t address, uint8_t *buffer, uint32_t num_bytes, rc_client_t *c) {
    (void)c;
    for (uint32_t i = 0; i < num_bytes; i++) {
        uint32_t a = address + i;
        if (a >= 0x6A210u && a < 0x6A210u + 64 * 0x60u) buffer[i] = queue_byte(a);
        else if (a < 0x200000u) buffer[i] = MEM_R8(0x80000000u + a);
        else if (a < 0x200400u) buffer[i] = MEM_R8(0x1F800000u + (a - 0x200000u));
        else return i;
    }
    return num_bytes;
}

/* ------------------------------------------------------------ Recomp Achievements
 * RecompLauncher's own achievements (third_party/rl_achievements): its list's
 * rules read the same memory as RetroAchievements' (read_memory, with the
 * GPU queue's byte), once a frame. Started outside RecompLauncher, every
 * call does nothing. Its unlocks go to the launcher, never to RA. */
static uint32_t rla_read(uint32_t address, uint8_t *buffer, uint32_t num_bytes, void *ud) {
    (void)ud;
    return read_memory(address, buffer, num_bytes, NULL);
}

/* Recomp Launcher's list, for the Achievements page: its entries and what
 * was earned here (resurv.ini, recomp_launcher_unlocked, kept as they come). */
static const struct { int id, points; const char *title, *text; } rl_entries[] = {
#include "rl_list.inc"
};
#define RL_N ((int)(sizeof rl_entries / sizeof rl_entries[0]))

static int rl_has(int id) {
    const char *s = g_cfg.rl_unlocked;
    while (*s) {
        if (atoi(s) == id) return 1;
        s = strchr(s, ',');
        if (!s) break;
        s++;
    }
    return 0;
}

static void rl_unlocked(uint32_t id, void *ud) {
    (void)ud;
    if (rl_has((int)id)) return;
    size_t len = strlen(g_cfg.rl_unlocked);
    snprintf(g_cfg.rl_unlocked + len, sizeof g_cfg.rl_unlocked - len, "%s%u", len ? "," : "", id);
    settings_changed = 1;                        /* (kept in resurv.ini) */
}

int rl_list(RaEntry *out, int max, char *summary, size_t n) {
    int k = 0, got = 0, pts = 0, all = 0;
    for (int pass = 0; pass < 2; pass++)           /* the locked ones first, then the unlocked, as RetroAchievements' list */
        for (int i = 0; i < RL_N && k < max; i++) {
            int u = rl_has(rl_entries[i].id);
            if (u != pass) continue;
            RaEntry *e = &out[k++];
            memset(e, 0, sizeof *e);
            e->section = u ? "Unlocked" : "Locked";
            snprintf(e->title, sizeof e->title, "%s", rl_entries[i].title);
            snprintf(e->text, sizeof e->text, "%s", rl_entries[i].text);
            e->points = (unsigned)rl_entries[i].points;
            e->unlocked = u;
        }
    for (int i = 0; i < RL_N; i++) {
        all += rl_entries[i].points;
        if (rl_has(rl_entries[i].id)) { got++; pts += rl_entries[i].points; }
    }
    if (summary && n)
        snprintf(summary, n, tr(rl_ach_connected() ? "%d of %d achievements, %d of %d points" : "%d of %d, %d of %d points (earned when started from Recomp Launcher)"),
                 got, RL_N, pts, all);
    return k;
}

static void rla_frame(void) {
    static int started, casual;
    if (!started) {
        started = 1;
        rl_ach_on_unlock(rl_unlocked, NULL);
        rl_ach_set_info("respect", RESPECT_VERSION);
        const char *session = getenv("RL_SESSION");
        rt_log("achievements: RESPeCt %s, %s", RESPECT_VERSION,
               session && *session ? "started by RecompLauncher (achievements on)" : "not started by RecompLauncher");
        if (rl_ach_init("psx", rla_read, NULL)) rt_log("achievements: connected to RecompLauncher");
    }
    {   /* the connection coming and going, for resurv.log */
        static int was = -1;
        int now = rl_ach_connected();
        if (now != was && was >= 0) rt_log("achievements: %s RecompLauncher", now ? "connected to" : "lost the connection to");
        was = now;
    }
    extern int g_cheat_god, g_cheat_infinite_ammo, g_cheat_no_reload;   /* decomp/cheats.c */
    extern int mods_changed(void);                                       /* the modifiers and the debug menu */
    if (!casual && (g_cheat_god || g_cheat_infinite_ammo || g_cheat_no_reload || mods_changed())) {
        casual = 1;
        rl_ach_casual("cheats");
    }
    rl_ach_frame();
}

/* ------------------------------------------------------------ the web */
typedef struct Req {
    char *url, *post, *ctype;
    rc_client_server_callback_t callback;
    void *callback_data;
    int status;
    char *body;
    size_t len;
    struct Req *next;
} Req;
static Req *done;                     /* answered, for ra_frame */
#ifdef _WIN32
static CRITICAL_SECTION lock;
static void lock_init(void) { static int done; if (!done) { done = 1; InitializeCriticalSection(&lock); } }
static void lock_on(void) { EnterCriticalSection(&lock); }
static void lock_off(void) { LeaveCriticalSection(&lock); }
#else
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void lock_init(void) {}
static void lock_on(void) { pthread_mutex_lock(&lock); }
static void lock_off(void) { pthread_mutex_unlock(&lock); }
#endif

#ifdef _WIN32
static DWORD WINAPI request_thread(LPVOID arg) {
#else
static void *request_thread(void *arg) {
#endif
    Req *r = arg;
    r->status = http ? http(r->url, r->post, r->ctype, user_agent, &r->body, &r->len) : -1;
    lock_on();
    Req **end = &done;                /* in the order they were answered */
    while (*end) end = &(*end)->next;
    *end = r;
    lock_off();
    return 0;
}

static char *dup(const char *s) { return s ? strdup(s) : NULL; }

static void server_call(const rc_api_request_t *request, rc_client_server_callback_t callback, void *callback_data,
                        rc_client_t *c) {
    (void)c;
    Req *r = calloc(1, sizeof *r);
    r->url = dup(request->url);
    r->post = dup(request->post_data);
    r->ctype = dup(request->content_type);
    r->callback = callback;
    r->callback_data = callback_data;
#ifdef _WIN32
    HANDLE t = CreateThread(NULL, 0, request_thread, r, 0, NULL);
    if (t) { CloseHandle(t); return; }
#else
    pthread_t t;
    if (!pthread_create(&t, NULL, request_thread, r)) { pthread_detach(t); return; }
#endif
    r->status = -1;                   /* no thread: answered as failed */
    lock_on();
    r->next = done;
    done = r;
    lock_off();
}

static int has_text(const char *b, size_t n, const char *t) {
    size_t k = strlen(t);
    for (size_t i = 0; i + k <= n; i++) if (!memcmp(b + i, t, k)) return 1;
    return 0;
}

static void answer_requests(void) {
    lock_on();
    Req *r = done;
    done = NULL;
    lock_off();
    while (r) {
        Req *next = r->next;
        if (r->body && r->len > 0 && has_text(r->body, r->len, "\"MemAddr\"")) {   /* the set's definition: for finding why one doesn't unlock */
            extern char g_mods_dir[1024];
            char p[1100];
            snprintf(p, sizeof p, "%s", g_mods_dir);
            char *m = strrchr(p, '/'), *mw = strrchr(p, '\\');
            if (mw > m) m = mw;
            if (m) snprintf(m + 1, sizeof p - (size_t)(m + 1 - p), "ra_set.json");
            else snprintf(p, sizeof p, "ra_set.json");
            FILE *f = fopen(p, "wb");
            if (f) { fwrite(r->body, 1, r->len, f); fclose(f); rt_log("achievements: the set's definition written to %s", p); }
        }
        rc_api_server_response_t resp = {0};
        resp.body = r->body;
        resp.body_length = r->len;
        resp.http_status_code = r->status < 0 ? RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR : r->status;
        r->callback(&resp, r->callback_data);
        free(r->url); free(r->post); free(r->ctype); free(r->body); free(r);
        r = next;
    }
}

/* ------------------------------------------------------------ the disc
 * The game's hash, as RetroAchievements makes it for a PlayStation disc
 * (its boot program's name and bytes), read through the disc image this
 * plays from (any of its formats). */
int cd_read_sector_raw(uint32_t lba, uint8_t out[2352]);
static int track_handle = 1;
static void *ra_cd_open(const char *path, uint32_t track) { (void)path; (void)track; return &track_handle; }
static size_t ra_cd_read(void *h, uint32_t sector, void *buffer, size_t n) {
    (void)h;
    uint8_t raw[2352];
    if (!cd_read_sector_raw(sector, raw)) return 0;
    if (n > 2048) n = 2048;
    memcpy(buffer, raw + 24, n);      /* (mode 2, form 1: the data after the header and subheader) */
    return n;
}
static void ra_cd_close(void *h) { (void)h; }
static uint32_t ra_cd_first(void *h) { (void)h; return 0; }

/* ------------------------------------------------------------ pop-ups
 * An unlock (and the game's own summary at the start) as a pop-up with its
 * badge, fetched from the badge's address on a thread of its own; shown a
 * few seconds each, one after another (ra_popup.h). */
unsigned char *stbi_load_from_memory(const unsigned char *buffer, int len, int *x, int *y, int *comp, int req_comp);
void stbi_image_free(void *p);

#define POPUP_MS 5000u
#define BADGE_WAIT_MS 2000u          /* (a slow badge: shown without it) */
typedef struct {
    RaPopup p;
    char url[256];
    uint8_t *px;                     /* the badge, once fetched (under the lock) */
    int w, h, fetched;
} Slot;
static Slot slots[8];
static int nslots;
static unsigned serials;
static uint32_t shown_at, queued_at;

#ifdef _WIN32
static DWORD WINAPI badge_thread(LPVOID arg) {
#else
static void *badge_thread(void *arg) {
#endif
    char *url = arg, *body = NULL;
    size_t len = 0;
    int st = -1;
    if (url[0] == '/') {                         /* (a file: RT_RA_POPUP_TEST) */
        FILE *f = fopen(url, "rb");
        if (f && !fseek(f, 0, SEEK_END)) {
            long n = ftell(f);
            rewind(f);
            if (n > 0 && (body = malloc((size_t)n)) && fread(body, 1, (size_t)n, f) == (size_t)n) { len = (size_t)n; st = 200; }
        }
        if (f) fclose(f);
    } else if (http) st = http(url, NULL, NULL, user_agent, &body, &len);
    int w = 0, h = 0, c = 0;
    uint8_t *px = st == 200 && body && len ? stbi_load_from_memory((const unsigned char *)body, (int)len, &w, &h, &c, 4) : NULL;
    free(body);
    lock_on();
    int done = 0;
    for (int i = 0; i < nslots && !done; i++)
        if (!slots[i].fetched && !strcmp(slots[i].url, url)) {
            slots[i].px = px; slots[i].w = w; slots[i].h = h; slots[i].fetched = 1;
            done = 1;
        }
    lock_off();
    if (!done && px) stbi_image_free(px);
    free(url);
    return 0;
}

static void popup(const char *header, const char *title, const char *text, unsigned points, const char *badge_url) {
    lock_on();
    if (nslots == 8) { lock_off(); return; }
    Slot *s = &slots[nslots++];
    memset(s, 0, sizeof *s);
    snprintf(s->p.header, sizeof s->p.header, "%s", header);
    snprintf(s->p.title, sizeof s->p.title, "%s", title ? title : "");
    snprintf(s->p.text, sizeof s->p.text, "%s", text ? text : "");
    if (points) snprintf(s->p.points, sizeof s->p.points, tr(points == 1 ? "%u point" : "%u points"), points);
    s->p.serial = ++serials;
    snprintf(s->url, sizeof s->url, "%s", badge_url ? badge_url : "");
    s->fetched = !s->url[0];
    lock_off();
    if (!s->url[0]) return;
    char *u = strdup(badge_url);
#ifdef _WIN32
    HANDLE t = CreateThread(NULL, 0, badge_thread, u, 0, NULL);
    if (t) { CloseHandle(t); return; }
#else
    pthread_t t;
    if (!pthread_create(&t, NULL, badge_thread, u)) { pthread_detach(t); return; }
#endif
    free(u);
    lock_on();
    s->fetched = 1;
    lock_off();
}

const RaPopup *ra_popup_current(uint32_t now, float *t) {
    static RaPopup cur;
    if (!nslots) return NULL;
    lock_on();
    if (shown_at && now - shown_at >= POPUP_MS) {   /* this one's done: the next */
        if (slots[0].px) stbi_image_free(slots[0].px);
        memmove(slots, slots + 1, (size_t)(nslots - 1) * sizeof slots[0]);
        nslots--;
        shown_at = 0;
        queued_at = now;
    }
    if (!nslots) { lock_off(); return NULL; }
    if (!shown_at) {                             /* the next one starts once its badge is here (or late) */
        if (!queued_at) queued_at = now;
        if (!slots[0].fetched && now - queued_at < BADGE_WAIT_MS) { lock_off(); return NULL; }
        shown_at = now ? now : 1;
    }
    cur = slots[0].p;
    cur.badge = slots[0].px;
    cur.bw = slots[0].w;
    cur.bh = slots[0].h;
    lock_off();
    *t = (float)(now - shown_at) / (float)POPUP_MS;
    return &cur;
}

/* ------------------------------------------------------------ the list
 * Every achievement with its badge (unlocked or locked), fetched one after
 * another on a thread of their own the first time the list is shown. */
typedef struct { uint32_t id; int unlocked; char url[256]; uint8_t *px; int w, h, state; } Badge;   /* state 0 to fetch, 1 fetching, 2 done */
static Badge badges[128];
static int nbadges, badge_worker;

#ifdef _WIN32
static DWORD WINAPI badges_thread(LPVOID arg) {
#else
static void *badges_thread(void *arg) {
#endif
    (void)arg;
    for (;;) {
        char url[256];
        int k = -1;
        lock_on();
        for (int i = 0; i < nbadges && k < 0; i++)
            if (badges[i].state == 0) { k = i; badges[i].state = 1; snprintf(url, sizeof url, "%s", badges[i].url); }
        if (k < 0) badge_worker = 0;
        lock_off();
        if (k < 0) return 0;
        char *body = NULL;
        size_t len = 0;
        int st = http ? http(url, NULL, NULL, user_agent, &body, &len) : -1;
        int w = 0, h = 0, c = 0;
        uint8_t *px = st == 200 && body && len ? stbi_load_from_memory((const unsigned char *)body, (int)len, &w, &h, &c, 4) : NULL;
        free(body);
        lock_on();
        badges[k].px = px; badges[k].w = w; badges[k].h = h; badges[k].state = 2;
        lock_off();
    }
}

static const Badge *badge_for(const rc_client_achievement_t *a) {
    int unlocked = a->state == RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED;
    for (int i = 0; i < nbadges; i++)
        if (badges[i].id == a->id && badges[i].unlocked == unlocked) return badges[i].state == 2 ? &badges[i] : NULL;
    if (nbadges == 128) return NULL;
    Badge *b = &badges[nbadges];
    memset(b, 0, sizeof *b);
    b->id = a->id;
    b->unlocked = unlocked;
    if (rc_client_achievement_get_image_url(a, unlocked ? RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED : RC_CLIENT_ACHIEVEMENT_STATE_ACTIVE,
                                            b->url, sizeof b->url) != RC_OK || !b->url[0])
        b->state = 2;
    nbadges++;
    if (!badge_worker && b->state == 0) {
        badge_worker = 1;
#ifdef _WIN32
        HANDLE t = CreateThread(NULL, 0, badges_thread, NULL, 0, NULL);
        if (t) CloseHandle(t); else badge_worker = 0;
#else
        pthread_t t;
        if (!pthread_create(&t, NULL, badges_thread, NULL)) pthread_detach(t); else badge_worker = 0;
#endif
    }
    return NULL;
}

int ra_list(RaEntry *out, int max, char *summary, size_t n) {
    if (summary && n) summary[0] = 0;
    const char *test = getenv("RT_RA_LIST_TEST");   /* =badge.png: a made-up list, for trying the page out */
    if (test && (!client || !game_loaded)) {
        static uint8_t *px;
        static int w, h, tried;
        if (!tried) {
            tried = 1;
            FILE *f = fopen(test, "rb");
            static unsigned char buf[1 << 20];
            size_t got = f ? fread(buf, 1, sizeof buf, f) : 0;
            if (f) fclose(f);
            int c;
            if (got) px = stbi_load_from_memory(buf, (int)got, &w, &h, &c, 4);
        }
        static const char *names[] = {"The Keys to Heaven and Hell", "Pretty Expensive for a Plate of Spaghetti", "Where's the Popcorn?",
                                      "Czech Mate", "Aw Sweet, Free Video Games!", "Just Making It Easier for the Nuke",
                                      "Tyrant Terrorist", "Oh Joy! Reading!", "Sheena Souvenirs", "I Got a Shotgun"};
        int k = 0;
        for (int i = 0; i < 20 && k < max; i++, k++) {
            RaEntry *e = &out[k];
            memset(e, 0, sizeof *e);
            e->section = i < 3 ? "Almost There" : i < 15 ? "Locked" : "Unlocked";
            snprintf(e->title, sizeof e->title, "%s", names[i % 10]);
            snprintf(e->text, sizeof e->text, "Acquire the Chapel Key and the Church's Rear Key. NOTE: Equipping the Rocket Launcher will void any achievements.");
            if (i < 3) { snprintf(e->progress, sizeof e->progress, "%d/13", 4 + i * 3); e->percent = (4 + i * 3) * 100.0f / 13; }
            e->points = i % 3 ? 5 : 25;
            e->unlocked = i >= 15;
            e->badge = px; e->bw = w; e->bh = h;
        }
        if (summary && n) snprintf(summary, n, "5 of 45 achievements, 45 of 400 points (casual mode)");
        return k;
    }
    if (!client || !game_loaded) return 0;
    rc_client_achievement_list_t *l = rc_client_create_achievement_list(client, RC_CLIENT_ACHIEVEMENT_CATEGORY_PROMOTED,
                                                                        RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_PROGRESS);
    if (!l) return 0;
    int k = 0;
    lock_on();
    for (uint32_t b = 0; b < l->num_buckets; b++)
        for (uint32_t i = 0; i < l->buckets[b].num_achievements && k < max; i++) {
            const rc_client_achievement_t *a = l->buckets[b].achievements[i];
            if (a->id >= 100000000u) continue;   /* (the server's own notes: "Unknown Emulator") */
            RaEntry *e = &out[k++];
            memset(e, 0, sizeof *e);
            e->section = l->buckets[b].label;
            snprintf(e->title, sizeof e->title, "%s", a->title ? a->title : "");
            snprintf(e->text, sizeof e->text, "%s", a->description ? a->description : "");
            snprintf(e->progress, sizeof e->progress, "%s", a->measured_progress);
            e->percent = a->measured_percent;
            e->points = a->points;
            e->unlocked = a->state == RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED;
            const Badge *bd = badge_for(a);
            if (bd && bd->px) { e->badge = bd->px; e->bw = bd->w; e->bh = bd->h; }
        }
    lock_off();
    rc_client_destroy_achievement_list(l);
    if (summary && n) {
        rc_client_user_game_summary_t s;
        rc_client_get_user_game_summary(client, &s);
        snprintf(summary, n, tr("%u of %u achievements, %u of %u points (casual mode)"), s.num_unlocked_achievements,
                 s.num_promoted_achievements, s.points_unlocked, s.points_available);
    }
    return k;
}

/* ------------------------------------------------------------ events */
static void event_handler(const rc_client_event_t *e, rc_client_t *c) {
    switch (e->type) {
    case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED: {
        char url[256] = "";
        rt_log("achievements: Achievement unlocked: %s (%u points)", e->achievement->title, e->achievement->points);
        rc_client_achievement_get_image_url(e->achievement, RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED, url, sizeof url);
        popup("Achievement unlocked", e->achievement->title, e->achievement->description, e->achievement->points, url);
        break;
    }
    case RC_CLIENT_EVENT_GAME_COMPLETED: {
        const rc_client_game_t *g = rc_client_get_game_info(c);
        char url[256] = "";
        if (g) rc_client_game_get_image_url(g, url, sizeof url);
        rt_log("achievements: every achievement of %s unlocked", g ? g->title : "the game");
        popup("Game mastered", g ? g->title : "Resident Evil: Survivor", "Every achievement unlocked!", 0, url);
        break;
    }
    case RC_CLIENT_EVENT_SERVER_ERROR:
        rt_log("achievements: server error for %s: %s", e->server_error->api, e->server_error->error_message);
        break;
    case RC_CLIENT_EVENT_DISCONNECTED: say("RetroAchievements can't be reached: unlocks are kept and sent later"); break;
    case RC_CLIENT_EVENT_RECONNECTED: say("RetroAchievements reached again: unlocks sent"); break;
    case RC_CLIENT_EVENT_RESET: rc_client_reset(c); break;
    case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_SHOW:
    case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_SHOW:
    case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_UPDATE:
        if (e->achievement) rt_log("achievements: %u \"%s\" %s %s", e->achievement->id, e->achievement->title,
                                   e->type == RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_SHOW ? "primed (all but its trigger met)" : "progress",
                                   e->achievement->measured_progress);
        break;
    case RC_CLIENT_EVENT_LEADERBOARD_STARTED: if (e->leaderboard) rt_log("achievements: leaderboard \"%s\" started", e->leaderboard->title); break;
    default: break;
    }
}

static void log_message(const char *message, const rc_client_t *c) {
    (void)c;
    rt_log("rcheevos: %s", strstr(message, "logged in successfully") ? "logged in successfully" : message);   /* (without the name: log_hide_name) */
}

/* ------------------------------------------------------------ start */
/* For tests (resurv_headless, RT_RA_HASH): the disc's hash in the log. */
void ra_log_hash(void) {
    struct rc_hash_cdreader reader = {ra_cd_open, ra_cd_read, ra_cd_close, ra_cd_first, NULL};
    rc_hash_init_custom_cdreader(&reader);
    char hash[33];
    if (rc_hash_generate_from_file(hash, RC_CONSOLE_PLAYSTATION, "disc")) rt_log("achievements: the disc's hash %s", hash);
    else rt_log("achievements: the disc's hash couldn't be made");
}

static void game_loaded_cb(int result, const char *error, rc_client_t *c, void *ud) {
    (void)ud;
    if (result != RC_OK) {
        if (result == RC_NO_GAME_LOADED) say("RetroAchievements doesn't know this disc (its hash: see resurv.log)");
        else say("Achievements couldn't be loaded: %s", error && *error ? error : rc_error_str(result));
        return;
    }
    game_loaded = 1;
    const rc_client_game_t *g = rc_client_get_game_info(c);
    rc_client_user_game_summary_t s;
    rc_client_get_user_game_summary(c, &s);
    if (!s.num_promoted_achievements) say("RetroAchievements: %s has no achievements yet", g ? g->title : "this game");
    else {
        char url[256] = "", text[256];
        if (g) rc_client_game_get_image_url(g, url, sizeof url);
        snprintf(text, sizeof text, tr("%u of %u achievements unlocked (casual mode)"), s.num_unlocked_achievements, s.num_promoted_achievements);
        rt_log("achievements: %s, %s", g ? g->title : "the game", text);
        popup("RetroAchievements", g ? g->title : "Resident Evil: Survivor", text, 0, url);
    }
}

static void load_game(void) {
    struct rc_hash_cdreader reader = {ra_cd_open, ra_cd_read, ra_cd_close, ra_cd_first, NULL};
    rc_hash_init_custom_cdreader(&reader);
    char hash[33];
    if (!rc_hash_generate_from_file(hash, RC_CONSOLE_PLAYSTATION, "disc")) {
        say("Achievements: the disc's hash couldn't be made (resurv.log)");
        return;
    }
    rt_log("achievements: the disc's hash %s", hash);
    rc_client_begin_load_game(client, hash, game_loaded_cb, NULL);
}

static void logged_in(int result, const char *error, rc_client_t *c, void *ud) {
    (void)ud;
    if (result != RC_OK) {
        const char *why = error && *error ? error : result == RC_NO_RESPONSE || result == RC_API_FAILURE
                          ? "retroachievements.org didn't answer (offline?)" : rc_error_str(result);
        rt_log("achievements: login result %d", result);
        say("RetroAchievements: couldn't log in as %s: %s", g_cfg.ra_user, why);
        if (result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN) {
            g_cfg.ra_token[0] = 0;    /* (the password stays out: give it again) */
            g_cfg.ra_password[0] = 0;
            settings_changed = 1;
        }
        return;
    }
    const rc_client_user_t *u = rc_client_get_user_info(c);
    if (u && u->token && strcmp(u->token, g_cfg.ra_token)) {
        snprintf(g_cfg.ra_token, sizeof g_cfg.ra_token, "%s", u->token);
        settings_changed = 1;
    }
    if (g_cfg.ra_password[0]) { g_cfg.ra_password[0] = 0; settings_changed = 1; }   /* the token from now on */
    log_hide_name(1, u ? u->display_name : NULL);
    say("RetroAchievements: logged in as %s", u && u->display_name ? u->display_name : g_cfg.ra_user);
    load_game();
}

static void start(void) {
    started = 1;
    if (!g_cfg.achievements) return;
    if (!http) { rt_log("achievements: no web requests here"); return; }
    if (!g_cfg.ra_user[0] || (!g_cfg.ra_token[0] && !g_cfg.ra_password[0])) {
        say("Achievements are on, but resurv.ini has no RetroAchievements account yet (ra_user, ra_password)");
        return;
    }
    log_hide_name(0, g_cfg.ra_user);
    lock_init();
    client = rc_client_create(read_memory, server_call);
    if (!client) return;
    rc_client_enable_logging(client, RC_CLIENT_LOG_LEVEL_INFO, log_message);
    rc_client_set_hardcore_enabled(client, 0);          /* casual only, as RetroAchievements asks of ports */
    rc_client_set_event_handler(client, event_handler);
    char clause[64] = "";
    rc_client_get_user_agent_clause(client, clause, sizeof clause);
    snprintf(user_agent, sizeof user_agent, "RESPeCt/%s (%s; Resident Evil Survivor decompilation) %s", RESPECT_VERSION,
             platform, clause);
    rt_log("achievements: as %s", user_agent);
    if (g_cfg.ra_token[0]) rc_client_begin_login_with_token(client, g_cfg.ra_user, g_cfg.ra_token, logged_in, NULL);
    else rc_client_begin_login_with_password(client, g_cfg.ra_user, g_cfg.ra_password, logged_in, NULL);
}

/* Once a vertical blank (the game's frame for the achievements' conditions). */
/* Each achievement's state and progress into resurv.log when they change
 * (every second): which ones the game's memory moves, and which stay put. */
static void watch_states(void) {
    static uint32_t ids[64];
    static uint8_t states[64];
    static char progress[64][24];
    static int n, first = 1;
    rc_client_achievement_list_t *l = rc_client_create_achievement_list(client, RC_CLIENT_ACHIEVEMENT_CATEGORY_PROMOTED,
                                                                        RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
    if (!l) return;
    for (uint32_t b = 0; b < l->num_buckets; b++)
        for (uint32_t i = 0; i < l->buckets[b].num_achievements; i++) {
            const rc_client_achievement_t *a = l->buckets[b].achievements[i];
            int k = 0;
            while (k < n && ids[k] != a->id) k++;
            if (k == n) { if (n == 64) continue; ids[n] = a->id; states[n] = 0xFF; progress[n][0] = 0; n++; }
            if (states[k] != a->state || strcmp(progress[k], a->measured_progress)) {
                static const char *names[] = {"inactive", "active", "unlocked", "disabled (memory it can't read)"};
                if (!first || a->state != 1 || a->measured_progress[0])
                    rt_log("achievements: %u \"%s\": %s%s%s", a->id, a->title, a->state < 4 ? names[a->state] : "?",
                           a->measured_progress[0] ? ", " : "", a->measured_progress);
                states[k] = a->state;
                snprintf(progress[k], sizeof progress[k], "%s", a->measured_progress);
            }
        }
    first = 0;
    rc_client_destroy_achievement_list(l);
}

void ra_frame(int paused) {
    rla_frame();
    if (!started) {
        /* RT_RA_POPUP_TEST=title|text|points|badge.png: a pop-up, for trying them out */
        const char *pt = getenv("RT_RA_POPUP_TEST");
        if (pt) {
            char b[600], *f[4] = {0};
            snprintf(b, sizeof b, "%s", pt);
            int n = 0;
            for (char *q = strtok(b, "|"); q && n < 4; q = strtok(NULL, "|")) f[n++] = q;
            lock_init();
            popup("Achievement unlocked", f[0], f[1], f[2] ? (unsigned)atoi(f[2]) : 0, f[3]);
        }
        start();
    }
    if (!client) return;
    answer_requests();
    if (game_loaded && !paused) {
        rc_client_do_frame(client);
        static unsigned frames;
        if (++frames % 60 == 0) watch_states();
    } else rc_client_idle(client);
}

/* Quick saves (savestate.c): where the achievements' conditions stood. */
uint32_t ra_progress(uint8_t **out) {
    *out = NULL;
    if (!client || !game_loaded) return 0;
    size_t n = rc_client_progress_size(client);
    if (!n || !(*out = malloc(n))) return 0;
    if (rc_client_serialize_progress(client, *out) != RC_OK) { free(*out); *out = NULL; return 0; }
    return (uint32_t)n;
}

void ra_restore(const uint8_t *p, uint32_t n) {
    rl_ach_save_loaded();                          /* (Recomp Achievements: a save's unlocks aren't Ranked) */
    if (!client || !game_loaded) return;
    if (p && n) rc_client_deserialize_progress(client, p);
    else rc_client_deserialize_progress(client, NULL);   /* (a save from before: start them over) */
}
