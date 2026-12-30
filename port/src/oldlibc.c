/* Linux release only: built on a system with glibc 2.38 or later, two
 * functions would ask for that version. The older ones do the same here, so
 * the program runs from glibc 2.34 on (SteamOS 3.5, Debian 12, Ubuntu 22.04). */
#ifdef RT_OLDLIBC
double old_fmod(double, double);
long old_strtol(const char *, char **, int);
__asm__(".symver old_fmod,fmod@GLIBC_2.2.5");
__asm__(".symver old_strtol,strtol@GLIBC_2.2.5");
double fmod(double a, double b);
double fmod(double a, double b) { return old_fmod(a, b); }
long __isoc23_strtol(const char *s, char **e, int base);
long __isoc23_strtol(const char *s, char **e, int base) { return old_strtol(s, e, base); }
#endif
