#include <graphx.h>
#include <keypadc.h>
#include <time.h>
#include "game.h"
#include "render.h"

_Static_assert(sizeof(int) == 3 && sizeof(void *) == 3, "Requires the CE eZ80 ABI");
_Static_assert(GFX_LCD_WIDTH == 320 && GFX_LCD_HEIGHT == 240, "Unexpected LCD size");
_Static_assert(DOWN == kb_Down && UP == kb_Up && LEFT == kb_Left && RIGHT == kb_Right,
               "Movement bits must match KeypadC group 7");

static uint8_t read_keys(void) {
    kb_Scan();
    uint8_t keys = kb_Data[7] & (kb_Down | kb_Left | kb_Right | kb_Up);
    if ((kb_Data[1] & kb_2nd) || (kb_Data[6] & kb_Enter)) keys |= OK;
    if (kb_Data[1] & kb_Del) keys |= BACK;
    if (kb_Data[6] & kb_Clear) keys |= CLEAR;
    return keys;
}

int main(void) {
    gfx_Begin();
    gfx_SetDrawBuffer();
    render_init();
    game_init(read_keys()); /* Don't treat the launch key as a selection. */
    render();
    for (;;) {
        clock_t start = clock();
        game_step(read_keys());
        if (game.scene == QUIT) break;
        if (game.redraw) render();
        /* Unsigned elapsed time tolerates wrap. Never skip simulation steps
           to catch up after an unusually expensive room or save operation. */
        while (clock() - start < CLOCKS_PER_SEC / 30) {}
    }
    gfx_End();
    return 0;
}
