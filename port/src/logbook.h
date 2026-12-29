/* What resurv.log says of the PC, the rooms, crashes and freezes (logbook.c). */
#ifndef LOGBOOK_H
#define LOGBOOK_H
void log_open(const char *path);                 /* the log, new; the last run's end in it if that went wrong */
void log_close(void);
void log_went_wrong(void);                       /* it won't be closed properly */
void log_watch(void *window);                    /* look out for freezes (and on Linux, crashes) from now on */
void log_crash(void *exception);                 /* Windows: an EXCEPTION_POINTERS */
void log_frame(void);                            /* a frame of the game's */
void log_beat(void);                             /* it's still running (its menus) */
void log_spot(const char *why);                  /* the room, and where the player stands */
#define LOG_LINE 2048                            /* the longest line */
void log_private(char *line);                    /* no user's name in the paths, nor the account's */
void log_hide_name(int k, const char *name);     /* the account's name: 0 as in the settings, 1 as it's shown */
void config_log(int all);                        /* config.c: the settings that aren't the default, or what changed since */
#endif
