HOST_CC ?= cc
GAME_LOGIC := src/engine.c src/input.c src/timing.c src/game.c \
              src/world.c src/dialogue.c src/battle.c src/enemies.c src/soul.c src/save.c
.PHONY: check
check:
	@mkdir -p build
	$(HOST_CC) -std=c11 -O1 -g -Wall -Wextra -Wshadow -Werror -Isrc -Itests/fakes \
		-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie \
		$(GAME_LOGIC) tests/test_engine.c tests/test_game.c tests/test_save.c -o build/check
	./build/check
