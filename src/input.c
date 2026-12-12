#include <keypadc.h>
#include "input.h"

_Static_assert(DOWN == kb_Down && UP == kb_Up && LEFT == kb_Left && RIGHT == kb_Right,
               "Movement bits must match KeypadC group 7");
_Static_assert(SECOND == kb_2nd && BACK == kb_Del && CLEAR == kb_Clear && AUX_MODE == kb_Mode,
               "Expected KeypadC action bits");

void input_scan(Input *input) {
    kb_Scan();
    uint8_t group1 = kb_Data[1], group6 = kb_Data[6];
    uint8_t held = kb_Data[7] & ARROWS;
    held |= group1 & (kb_2nd | kb_Del);
    held |= group6 & kb_Clear;
    if (group6 & kb_Enter) held |= ENTER;
    input_update(&input->play, held);
    input_update(&input->aux, group1 & kb_Mode);
}

void input_update(KeyState *input, uint8_t held) {
    input->changed = input->held ^ held;
    input->held = held;
}
