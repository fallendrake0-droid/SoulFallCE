/* Script the CE crystal counter, not the Linux process clock. */
#ifndef FAKE_TIME_H
#define FAKE_TIME_H

#include <stdint.h>

typedef uint32_t clock_t;
#define CLOCKS_PER_SEC 32768UL
#define clock test_clock
clock_t test_clock(void);

#endif
