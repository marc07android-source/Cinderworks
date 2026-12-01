#ifndef APP_H
#define APP_H
#include "plat.h"
void app_init(const char *save_path);
void app_input(const Pad *pad, float dt);
void app_tick(void);
void app_draw(float dt);
int app_wants_quit(void);
void app_shutdown(void);
#endif
