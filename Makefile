# SoulFallCE: each native goal gets its own CEdev make invocation. The SDK
# selects flags and dependency files from MAKECMDGOALS for the entire build.
.DEFAULT_GOAL := all
.PHONY: all release debug clean version test test-rom release-check
.PHONY: bin/SOULFALLCE.8xp bin/debug/SOULFALLCE.8xp
all bin/SOULFALLCE.8xp: release
bin/debug/SOULFALLCE.8xp: debug

release:
	$(MAKE) --no-print-directory -f tools/ce.mk all
	python3 tools/verify.py

debug:
	$(MAKE) --no-print-directory -f tools/ce.mk debug
	python3 tools/verify.py --debug

version:
	@echo SoulFallCE $(file <VERSION)
	$(MAKE) --no-print-directory -f tools/ce.mk version

test: check

# Phase 20: host-only release validation. Builds both natives, runs the
# full sanitized suite, then audits the packaged ZIP, checksums, manifest
# and documentation. Never requires a TI-OS ROM or a calculator.
release-check: release debug check
	python3 tools/release_audit.py

test-rom: release
	@test -f "$$AUTOTESTER_ROM" && test -s "$$AUTOTESTER_ROM" || { echo 'Set AUTOTESTER_ROM to your own TI-84 Plus CE dump (see docs/BUILD.md).' >&2; exit 1; }
	$(MAKE) --no-print-directory -f tools/ce.mk test

# Host-only targets must also work with no SDK, or broken/stale .d files.
include tests/check.mk
clean:
	rm -rf bin obj
	rm -f build/check build/check-render

# Don't race a parallel clean against either compiler.
ifneq ($(filter clean,$(MAKECMDGOALS)),)
release debug check: | clean
endif
