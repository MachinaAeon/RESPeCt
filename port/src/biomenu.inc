/* The settings panel's BioRand section (Mods page) and its list of
 * characters (a page of its own, WHO_PAGE, not in the tabs). Both main_*.c
 * include this after add_item. bio_folder(): each system's own dialog. */
#define WHO_PAGE NPAGES
int cast_count(void);
int cast_get(int i, char *name, size_t n, int **on, int *kind);
int cast_pack(int i, const char **name, int **on);
void cast_changed(int folder);
void cast_look(void);
static char bio_where[640]; static int bio_was[8], bio_folder_new;
static int bio_folder(char *out, size_t n);          /* 1: picked; 0: not; -1: no dialog here */
static void bio_now(int *v) { int now[8] = {g_cfg.biorand_on, g_cfg.biorand_seed, g_cfg.biorand_people, g_cfg.biorand_zombies, g_cfg.biorand_monsters, g_cfg.biorand_any, g_cfg.biorand_moves, 0}; memcpy(v, now, sizeof now); }
static void bio_say_where(void) {
    if (g_cfg.biorand[0]) snprintf(bio_where, sizeof bio_where, "%s %s", tr("The folder your BioRand packs are in, zipped or not. Now:"), g_cfg.biorand);
    else snprintf(bio_where, sizeof bio_where, "%s", tr("The folder your BioRand packs are in, zipped or not. Now: the biorand folder next to RESPeCt, or else BioRand's own."));
}
/* random encounters (encounters.c) */
int encounters_seed(void); void encounters_roll(void);
int items_state(void);
static char rnd_seed[320], rnd_items[400];
static const char *choice_name(const void *val, int i) {
    static const char *const level[] = {"Fair", "Hard", "Chaos"}, *const when[] = {"Every new game", "Every visit"};
    return val == &g_cfg.random_level ? level[i < 0 || i > 2 ? 0 : i] : val == &g_cfg.random_when ? when[i == 1] : lang_name(i);
}
static void rnd_say_seed(void) {
    int now = encounters_seed(), it = items_state(); if (!now && it > 0) now = it;
    snprintf(rnd_items, sizeof rnd_items, "%s %s", tr("Every pickup may be another: weapons, ammunition, herbs, files and the keys. The game can always be finished, whichever way you go. For a new game: one that has begun keeps its items."), tr(it > 0 ? "This game: shuffled." : it < 0 ? "This game: as on the disc." : ""));
    snprintf(rnd_seed, sizeof rnd_seed, "%s", tr("0: another seed every new game. A number: always the same enemies and items, on any computer."));
    if (now) { size_t n = strlen(rnd_seed); snprintf(rnd_seed + n, sizeof rnd_seed - n, " %s %d", tr("This game's seed:"), now); }
}
static void rnd_section(void) {
    sect("Randomizer"); rnd_say_seed();
    add_item(8, IT_BOOL, "Random encounters", &g_cfg.random_on, 0, 1, 1, "Which enemies a room has, how many and where, at random: dogs in the hospital, Lickers in the sewers. Each acts like itself. From the next room on.");
    add_item(8, IT_LANG, "Difficulty", &g_cfg.random_level, 0, 2, 1, "Fair: about as hard as the room was. Hard: more and worse. Chaos: anything, up to five kinds together.");
    add_item(8, IT_LANG, "When it rolls", &g_cfg.random_when, 0, 1, 1, "Every new game: a room stays as it is for that game, and cleared is cleared. Every visit: you never know what's behind a door.");
    add_item(8, IT_BOOL, "Shuffled items", &g_cfg.random_items, 0, 1, 1, rnd_items);
    add_item(8, IT_INT, "Game seed", &g_cfg.random_seed, 0, 999999, 1, rnd_seed);
    add_item(8, IT_ACTION, "Roll the enemies again", (void *)18, 0, 0, 0, "Other enemies for the game you're playing (or the seed above's, if it isn't 0), from the next room on. The items stay.");
}
static void bio_section(void) {
    rnd_section();
    sect("BioRand");
    add_item(8, IT_BOOL, "BioRand characters", &g_cfg.biorand_on, 0, 1, 1,
             "Characters from your own BioRand packs in the enemies' places. They fight as strong as the enemy they replace. Needs a render scale of 2x or more.");
    add_item(8, IT_ACTION, "Choose the BioRand folder", (void *)13, 0, 0, 0, bio_where);
    add_item(8, IT_INT, "Seed", &g_cfg.biorand_seed, 1, 999999, 1, "Another seed: other characters. The same packs and seed give the same ones on any computer.");
    add_item(8, IT_ACTION, "New seed", (void *)14, 0, 0, 0, "Picks a seed at random.");
    add_item(8, IT_BOOL, "People", &g_cfg.biorand_people, 0, 1, 1, "Heroes and everyone else from the games' stories.");
    add_item(8, IT_BOOL, "Zombies", &g_cfg.biorand_zombies, 0, 1, 1, "The other games' zombies.");
    add_item(8, IT_BOOL, "Monsters", &g_cfg.biorand_monsters, 0, 1, 1, "Tyrants, Hunters, sharks and the rest, each in the place of the enemy most like it.");
    add_item(8, IT_BOOL, "Anyone as anyone", &g_cfg.biorand_any, 0, 1, 1, "Anyone built like a person can take any such enemy's place: a zombie as a soldier, a hero as a Hunter.");
    add_item(8, IT_BOOL, "Their own movements", &g_cfg.biorand_moves, 0, 1, 1, "They stand, walk, attack and die as in their own games. Off: like the enemy whose place they take.");
    add_item(8, IT_ACTION, "Choose the characters", (void *)12, 0, 0, 0, "Every pack and character found, each on or off.");
}
static void bio_list(void) {
    static char (*names)[96]; static const char *kinds[3] = {"People", "Zombies", "Monsters"};
    int k = 0; for (int i = 0; i < nitems; i++) if (items[i].page != WHO_PAGE) items[k++] = items[i];
    nitems = k; int n = cast_count(); free(names); names = malloc((size_t)(n + 1) * sizeof *names); if (!names) return;
    sect("Everyone");
    add_item(WHO_PAGE, IT_ACTION, "Back to Mods", (void *)15, 0, 0, 0, "Back to the Mods page.");
    add_item(WHO_PAGE, IT_ACTION, "All on", (void *)16, 0, 0, 0, "Switches every pack and character on.");
    add_item(WHO_PAGE, IT_ACTION, "All off", (void *)17, 0, 0, 0, "Switches every character off, to pick a few by hand.");
    sect("Packs");
    for (int i = 0, *on, r; ; i++) { const char *nm; if (!(r = cast_pack(i, &nm, &on))) break; if (r > 0) add_item(WHO_PAGE, IT_BOOL, nm, on, 0, 1, 1, "Everyone from this pack."); }
    for (int g = 0; g < 3; g++) {
        sect(kinds[g]); int first = nitems;
        for (int i = 0; i < n; i++) { int *on, kind; if (!cast_get(i, names[i], sizeof *names, &on, &kind) || kind != g) continue; add_item(WHO_PAGE, IT_BOOL, names[i], on, 0, 1, 1, "Off: this one won't turn up."); }
        for (int i = first + 1; i < nitems; i++) { MenuItem t = items[i]; int j = i; for (; j > first && strcmp(items[j-1].label, t.label) > 0; j--) items[j] = items[j-1]; items[j] = t; }
    }
}
/* one of the actions above; 0: it isn't. The panel stays open. */
static int bio_action(int a) {
    if (a < 12 || a > 18) return 0;
    if (a == 18) { encounters_roll(); show_toast("Random encounters: rolled again"); return 1; }
    if (a == 12) {
        int on = g_cfg.biorand_on; g_cfg.biorand_on = 1; cast_look(); g_cfg.biorand_on = on;
        if (!cast_count()) { show_toast("BioRand: no characters found (resurv.log says where it looked)"); return 1; }
        bio_list(); menu_page = WHO_PAGE; menu_sel = first_on_page(WHO_PAGE); menu_scroll = 0;
    } else if (a == 13) {
        char p[512]; int r = bio_folder(p, sizeof p);
        if (r < 0) show_toast("No folder dialog here (install zenity or kdialog), or set biorand in resurv.ini");
        else if (r) { snprintf(g_cfg.biorand, sizeof g_cfg.biorand, "%s", p); g_cfg.biorand_on = 1; bio_folder_new = 1; bio_say_where(); }
    } else if (a == 14) { extern uint32_t g_frame; static uint32_t s; s = s * 1664525u + 1013904223u + (uint32_t)time(NULL) * 7919u + g_frame; g_cfg.biorand_seed = 1 + (int)((s >> 8) % 999999u); }
    else if (a == 15) { menu_page = 8; menu_sel = first_on_page(8); for (int i = 0; i < nitems; i++) if (items[i].type == IT_ACTION && items[i].val == (void *)12) menu_sel = i; menu_follow = 1; }
    else {
        int *on, kind; char nm[96]; const char *p;
        for (int i = 0; i < cast_count(); i++) if (cast_get(i, nm, sizeof nm, &on, &kind)) *on = a == 16;
        if (a == 16) for (int i = 0; cast_pack(i, &p, &on); i++) *on = 1;
    }
    return 1;
}
static void bio_opened(void) { if (menu_page == WHO_PAGE) menu_page = 8; bio_now(bio_was); bio_folder_new = 0; bio_say_where(); rnd_say_seed(); }
static void bio_closed(void) {
    static uint32_t was; uint32_t sum = 1; int *on, kind, now[8]; char nm[96]; const char *p;
    for (int i = 0; i < cast_count(); i++) if (cast_get(i, nm, sizeof nm, &on, &kind)) sum = sum * 31 + (uint32_t)*on + 7u;
    for (int i = 0; cast_pack(i, &p, &on); i++) sum = sum * 31 + (uint32_t)*on + 3u;
    bio_now(now); if (memcmp(now, bio_was, sizeof now) || bio_folder_new || sum != was) cast_changed(bio_folder_new);
    was = sum;
}
