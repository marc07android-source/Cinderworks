#ifndef SAVE_H
#define SAVE_H
int save_game(const char *path);  /* also stamps the clock for offline gains */
int load_game(const char *path);  /* 1 ok, 2 upgraded from v1, 0 no valid save */
int save_exists(const char *path);
double wall_clock(void);          /* seconds */
extern double clock_skew;         /* tests move time forward with this */
#endif
