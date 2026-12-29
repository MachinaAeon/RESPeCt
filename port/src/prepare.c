/* RecompLauncher's setup step, without a window:
 *
 *     RESPeCt --prepare --game=<disc image>
 *
 * checks the player's disc image (.cue/.bin, .chd), copies it into
 * data/disc.bin next to the program, as the first start does, and exits.
 * The game then plays from data/disc.bin and the image isn't needed. Lines
 * "progress <0..1> <text>" go to standard output for the launcher's setup
 * screen; the exit code says what was wrong (recomplauncher.json's
 * exit_codes has the messages). Already installed, it says so at once,
 * since the launcher runs it again after every update.
 *
 * --hd-pack=<archive> (an optional file on the setup screen): an HD texture
 * pack the player downloaded (Leigiboy's .rar, say), unpacked into
 * "textures" by the program's own unpacker (the unpack argument), unless a
 * pack is there already. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/statvfs.h>
#endif

int disc_image_open(const char *path, char *err, size_t n);
int disc_verify(char *err, size_t n);
int disc_copy_sector(uint32_t lba, uint8_t out[2352]);
uint32_t disc_expected_sectors(void);

enum {                               /* exit codes (recomplauncher.json) */
    PREP_OK = 0,
    PREP_NO_DISC = 2,                /* no --game, and nothing installed */
    PREP_EUROPE = 3,
    PREP_JAPAN = 4,
    PREP_OTHER_GAME = 5,
    PREP_UNREADABLE = 6,             /* an ISO, or not a CD image it can read */
    PREP_BAD_COPY = 7,               /* incomplete, or not an exact copy */
    PREP_WRITE = 8,                  /* disk full, or the folder can't be written */
    PREP_HD = 9,                     /* the HD texture pack couldn't be unpacked (the game is installed) */
};

static double prog_lo = 0, prog_hi = 1;      /* this part's share of the setup screen's bar */

static void say(const char *fmt, ...) {
    char line[1400];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof line - 1, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > (int)sizeof line - 2) n = (int)sizeof line - 2;
    line[n++] = '\n';
#ifdef _WIN32
    /* a windowed program: its C streams may not reach the launcher's pipe */
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD w;
    if (h && h != INVALID_HANDLE_VALUE) WriteFile(h, line, (DWORD)n, &w, NULL);
#else
    fwrite(line, 1, (size_t)n, stdout);
    fflush(stdout);
#endif
}

/* Progress through the current part, 0..1 (the unpackers call it too). */
void prepare_progress(double f, const char *text) {
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    say("progress %.3f %s", prog_lo + f * (prog_hi - prog_lo), text);
}

static int code_for(const char *why) {
    /* (discimg.c's words; most name the releases it does take too) */
    if (strstr(why, "the Japanese release")) return PREP_JAPAN;
    if (strstr(why, "a European release")) return PREP_EUROPE;
    if (strstr(why, "different PlayStation game") || strstr(why, "isn't a PlayStation disc")) return PREP_OTHER_GAME;
    if (strstr(why, "incomplete") || strstr(why, "exact copy") || strstr(why, "read to the end") || strstr(why, "good copy")) return PREP_BAD_COPY;
    return PREP_UNREADABLE;
}

static unsigned long long free_bytes(const char *dir) {
#ifdef _WIN32
    ULARGE_INTEGER avail;
    if (GetDiskFreeSpaceExA(dir, &avail, NULL, NULL)) return avail.QuadPart;
#else
    struct statvfs v;
    if (!statvfs(dir, &v)) return (unsigned long long)v.f_bavail * v.f_frsize;
#endif
    return ~0ull;                    /* unknown: try */
}

/* base: the program's folder, ending in a separator. unpack: the front
 * end's HD pack unpacker (2: a pack is there already; 1: unpacked; 0 or
 * -1: why says why not), or NULL. */
int prepare_main(const char *base, int argc, char **argv,
                 int (*unpack)(const char *base, const char *archive, char *why, size_t wn)) {
    const char *game = NULL, *hd = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strncmp(argv[i], "--game=", 7)) game = argv[i] + 7;
        else if (!strcmp(argv[i], "--game") && i + 1 < argc) game = argv[++i];
        else if (!strncmp(argv[i], "--hd-pack=", 10)) hd = argv[i] + 10;
    }
    if (hd && !*hd) hd = NULL;
    char data[1200], fin[1300], tmp[1300], why[512];
    snprintf(data, sizeof data, "%sdata", base);
    snprintf(fin, sizeof fin, "%s/disc.bin", data);
    snprintf(tmp, sizeof tmp, "%s/disc.bin.part", data);

    prog_lo = 0, prog_hi = hd ? 0.2 : 0.95;
    prepare_progress(0, "Checking your disc image");
    int installed = 0;
    FILE *have = fopen(fin, "rb");
    if (have) {
        fclose(have);
        if (disc_image_open(fin, why, sizeof why) && disc_verify(why, sizeof why)) installed = 1;
        else say("The installed copy can't be used (%s): installing it again.", why);
    }
    if (!installed) {
        if (!game || !*game) {
            say("No disc image given (--game=<your .cue or .chd>), and the game isn't installed yet.");
            return PREP_NO_DISC;
        }
        if (!disc_image_open(game, why, sizeof why) || !disc_verify(why, sizeof why)) {
            say("%s can't be used: %s.", game, why);
            return code_for(why);
        }
        uint32_t total = disc_expected_sectors();
        unsigned long long need = (unsigned long long)total * 2352 + (16u << 20);
#ifdef _WIN32
        CreateDirectoryA(data, NULL);
#else
        mkdir(data, 0755);
#endif
        if (free_bytes(data) < need) {
            say("There isn't enough free disk space for the game's data (%u MB needed).", (unsigned)(need >> 20));
            return PREP_WRITE;
        }
        FILE *f = fopen(tmp, "wb");
        if (!f) { say("The data folder couldn't be written (%s).", data); return PREP_WRITE; }
        uint8_t s[2352];
        int ok = 1, last = -1;
        for (uint32_t lba = 0; lba < total && ok; lba++) {
            ok = disc_copy_sector(lba, s) && fwrite(s, 1, sizeof s, f) == sizeof s;
            int pct = (int)((unsigned long long)lba * 100 / total);
            if (pct != last) { last = pct; prepare_progress(pct / 100.0, "Installing the game's data"); }
        }
        ok &= fclose(f) == 0;
        if (!ok) { remove(tmp); say("Copying the disc image failed (is the disk full?)."); return PREP_WRITE; }
        remove(fin);
        if (rename(tmp, fin)) { remove(tmp); say("The data folder couldn't be written (%s).", data); return PREP_WRITE; }
        prepare_progress(1, "Checking the installed copy");
        if (!disc_image_open(fin, why, sizeof why) || !disc_verify(why, sizeof why)) {
            remove(fin);
            say("The installed copy can't be used: %s.", why);
            return PREP_BAD_COPY;
        }
    }

    int hd_new = 0;
    if (hd) {
        prog_lo = prog_hi, prog_hi = 0.99;
        prepare_progress(0, "Unpacking the HD texture pack");
        why[0] = 0;
        int r = unpack ? unpack(base, hd, why, sizeof why) : 0;
        if (r <= 0) {
            say("The HD texture pack couldn't be unpacked: %s. The game is installed and plays without it.",
                why[0] ? why : "this version can't unpack it");
            return PREP_HD;
        }
        prepare_progress(1, r == 2 ? "The HD texture pack is there already" : "HD texture pack unpacked");
        hd_new = r == 1;
    }
    prog_lo = 0, prog_hi = 1;
    prepare_progress(1, installed && !hd_new ? "Already set up" : "Installed");
    return PREP_OK;
}
