HOST_CC ?= cc
HOST_FLAGS := -std=c11 -O1 -g -Wall -Wextra -Wshadow -Werror -Isrc -Itests/fakes \
              -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie
GAME_LOGIC := src/game.c src/world.c src/dialogue.c src/battle.c src/enemies.c src/soul.c
.PHONY: check
check:
	@mkdir -p build
	$(HOST_CC) $(HOST_FLAGS) $(GAME_LOGIC) src/engine.c src/input.c src/timing.c src/save.c \
		src/archive.c tests/test_engine.c tests/test_game.c tests/test_save.c -o build/check
	./build/check
	$(HOST_CC) $(HOST_FLAGS) -DSF_VERSION=\"$(file <VERSION)\" $(GAME_LOGIC) \
		src/render.c src/field.c src/arena.c src/ui.c src/art.c \
		tests/graphx.c tests/test_render.c -o build/check-render
	./build/check-render
