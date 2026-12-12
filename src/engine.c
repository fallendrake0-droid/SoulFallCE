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
    do {
        input_scan(&input);
        /* Sample launch holds, but do not generate menu presses. */
        if (game.scene == BOOT) input.play.changed = input.aux.changed = 0;
        if (!game_step(&input)) return false;
        if (game.scene == EXIT) return true;
        if (game.redraw != STILL) render(&input, &timer);
    } while (timing_finish(&timer));
    return false;
}

void engine_shutdown(void) {
    if (!active) return;
    screen(EXIT);
    render_shutdown();
    active = false;
}
