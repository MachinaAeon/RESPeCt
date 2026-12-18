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
 * since the launcher runs it again after every update. */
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
int cd_read_sector_raw(uint32_t lba, uint8_t out[2352]);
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
};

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

static int code_for(const char *why) {
    if (strstr(why, "European")) return PREP_EUROPE;
    if (strstr(why, "Japanese")) return PREP_JAPAN;
    if (strstr(why, "different PlayStation game") || strstr(why, "isn't a PlayStation disc")) return PREP_OTHER_GAME;
    if (strstr(why, "incomplete") || strstr(why, "exact copy") || strstr(why, "read to the end")) return PREP_BAD_COPY;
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

/* base: the program's folder, ending in a separator. */
int prepare_main(const char *base, int argc, char **argv) {
    const char *game = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strncmp(argv[i], "--game=", 7)) game = argv[i] + 7;
        else if (!strcmp(argv[i], "--game") && i + 1 < argc) game = argv[++i];
    }
    char data[1200], fin[1300], tmp[1300], why[512];
    snprintf(data, sizeof data, "%sdata", base);
    snprintf(fin, sizeof fin, "%s/disc.bin", data);
    snprintf(tmp, sizeof tmp, "%s/disc.bin.part", data);

    say("progress 0 Checking your disc image");
    FILE *have = fopen(fin, "rb");
    if (have) {
        fclose(have);
        if (disc_image_open(fin, why, sizeof why) && disc_verify(why, sizeof why)) {
            say("progress 1 Already set up");
            return PREP_OK;
        }
        say("The installed copy can't be used (%s): installing it again.", why);
    }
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
        ok = cd_read_sector_raw(lba, s) && fwrite(s, 1, sizeof s, f) == sizeof s;
        int pct = (int)((unsigned long long)lba * 100 / total);
        if (pct != last) { last = pct; say("progress %.2f Installing the game's data", pct / 100.0 * 0.95); }
    }
    ok &= fclose(f) == 0;
    if (!ok) { remove(tmp); say("Copying the disc image failed (is the disk full?)."); return PREP_WRITE; }
    remove(fin);
    if (rename(tmp, fin)) { remove(tmp); say("The data folder couldn't be written (%s).", data); return PREP_WRITE; }
    say("progress 0.97 Checking the installed copy");
    if (!disc_image_open(fin, why, sizeof why) || !disc_verify(why, sizeof why)) {
        remove(fin);
        say("The installed copy can't be used: %s.", why);
        return PREP_BAD_COPY;
    }
    say("progress 1 Installed");
    return PREP_OK;
}
