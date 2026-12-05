#ifndef APP_H
#define APP_H
#include "plat.h"
extern int plat_pc; /* 1 on the desktop build: mouse + keyboard, key names in text */
void app_init(const char *save_path);
void app_input(const Pad *pad, float dt);
void app_tick(void);
void app_draw(float dt);
int app_wants_quit(void);
void app_shutdown(void);
void app_save_now(void); /* power switch / sleep: keep the factory and the clock */
#endif
