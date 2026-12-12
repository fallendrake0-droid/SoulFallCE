#include "engine.h"
#include "timing.h"

_Static_assert(sizeof(int) == 3 && sizeof(void *) == 3, "Requires the CE eZ80 ABI");
_Static_assert(SF_FPS >= MIN_FPS && SF_FPS <= MAX_FPS, "FPS must be 20 to 30");

int main(void) {
    if (!engine_init(SF_FPS)) return 1;
    bool ok = engine_run();
    engine_shutdown();
    return ok ? 0 : 1;
}
