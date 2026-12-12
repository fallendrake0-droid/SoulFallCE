#ifndef ENGINE_H
#define ENGINE_H

#include <stdbool.h>

bool engine_init(unsigned fps);
bool engine_run(void);
void engine_shutdown(void);

#endif
