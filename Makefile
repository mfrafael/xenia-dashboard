# Xenia Dashboard 2.0: the unit tests and the desktop app.
.PHONY: test app test-core

NODE ?= $(shell command -v node || echo $(HOME)/.local/opt/node/bin/node)

test-core:
	@$(NODE) --test core/*.test.js

test: test-core
	@bash tools/build-tests.sh
	@ASAN_OPTIONS=detect_leaks=1 LSAN_OPTIONS=suppressions=tests/unit/lsan.supp \
		UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
		build/tests/unit_tests --gtest_brief=1 $(GTEST_ARGS)

app:
	@bash tools/build-app.sh
