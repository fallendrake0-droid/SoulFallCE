#include <keypadc.h>
#include "input.h"

_Static_assert(DOWN == kb_Down && UP == kb_Up && LEFT == kb_Left && RIGHT == kb_Right,
               "Movement bits must match KeypadC group 7");
_Static_assert(SECOND == kb_2nd && BACK == kb_Del && CLEAR == kb_Clear,
               "Only Enter needs remapping");

uint8_t input_scan(void) {
    kb_Scan();
    uint8_t group1 = kb_Data[1], group6 = kb_Data[6];
    uint8_t held = kb_Data[7] & (DOWN | LEFT | RIGHT | UP);
    held |= group1 & (kb_2nd | kb_Del);
    held |= group6 & kb_Clear;
    if (group6 & kb_Enter) held |= ENTER;
    return held;
}

void input_update(Input *input, uint8_t held) {
    uint8_t changed = input->held ^ held;
    input->pressed = changed & held;
    input->released = changed & input->held;
    input->held = held;
}
