/* v13 key groups used by input.c. Only on the host include path. */
#ifndef FAKE_KEYPADC_H
#define FAKE_KEYPADC_H

#include <stdint.h>

#define kb_2nd   0x20
#define kb_Mode  0x40
#define kb_Del   0x80
#define kb_Enter 0x01
#define kb_Clear 0x40
#define kb_Down  0x01
#define kb_Left  0x02
#define kb_Right 0x04
#define kb_Up    0x08

extern uint8_t kb_Data[8];
void kb_Scan(void);

#endif
