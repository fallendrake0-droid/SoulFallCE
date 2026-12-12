# SoulFallCE: each native goal gets its own CEdev make invocation. The SDK
# selects flags and dependency files from MAKECMDGOALS for the entire build.
.DEFAULT_GOAL := all
.PHONY: all release debug clean version test
.PHONY: bin/SOULFALL.8xp bin/debug/SOULFALL.8xp
all bin/SOULFALL.8xp: release
bin/debug/SOULFALL.8xp: debug

release:
	$(MAKE) --no-print-directory -f tools/ce.mk all
	python3 tools/verify.py

debug:
	$(MAKE) --no-print-directory -f tools/ce.mk debug
	python3 tools/verify.py --debug

version:
	@echo SoulFallCE $(file <VERSION)
	$(MAKE) --no-print-directory -f tools/ce.mk version

test: release
	@test -s "$$AUTOTESTER_ROM" || { echo 'Set AUTOTESTER_ROM to your own TI-84 Plus CE dump (see docs/BUILD.md).' >&2; exit 1; }
	$(MAKE) --no-print-directory -f tools/ce.mk test

# Host-only targets must also work with no SDK, or broken/stale .d files.
include tests/check.mk
clean:
	rm -rf bin obj
	rm -f build/check

# Don't race a parallel clean against either compiler.
ifneq ($(filter clean,$(MAKECMDGOALS)),)
release debug check: | clean
endif
