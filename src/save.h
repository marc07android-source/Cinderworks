#ifndef SAVE_H
#define SAVE_H
#include <stddef.h>
typedef struct { int exists, valid, mode, land; char name[24]; double played, money, saved_at; } SaveInfo;
int save_game(const char *path);  /* also stamps the clock for offline gains */
int save_game_keep_clock(const char *path); /* same, but leaves the saved time alone (renaming a world) */
int load_game(const char *path);  /* 1 ok, 2 upgraded from an older format, 0 no valid save */
size_t save_v2_size(void);
int save_exists(const char *path);
int save_peek(const char *path,SaveInfo *si);   /* name, mode, play time, without loading */
void save_delete(const char *path);
const char *slot_path(const char *base,int slot,char *out,size_t n);
double wall_clock(void);          /* seconds */
extern double clock_skew;         /* tests move time forward with this */
#endif
