#include "engine.h"
#include "game.h"
#include "render.h"

static Timing timer;
static bool active;

bool engine_init(unsigned fps) {
    /* Check all fallible configuration before taking over the LCD. */
    if (active || !timing_init(&timer, fps)) return false;
    game_init();
    render_init();
    active = true;
    return true;
}

bool engine_run(void) {
    if (!active || game.scene != BOOT) return false;
    Input input = {0};
    while (game.scene != EXIT) {
        uint8_t held = input_scan();
        if (game.scene == BOOT) input.held = held; /* Ignore launch edges. */
        input_update(&input, held);
        game_step(&input);
        if (game.scene == EXIT) break;
        if (game.redraw != STILL) render(&input, &timer);
        if (!timing_finish(&timer)) return false;
    }
    return true;
}

void engine_shutdown(void) {
    if (!active) return;
    screen(EXIT);
    render_shutdown();
    active = false;
}
