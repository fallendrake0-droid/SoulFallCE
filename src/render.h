#ifndef RENDER_H
#define RENDER_H

#include "input.h"
#include "timing.h"

void render_init(void);
/* Call once per dirty update. A STILL or exit step must not rotate pages. */
void render(const Input *input, const Timing *timer);
void render_shutdown(void);

#endif
