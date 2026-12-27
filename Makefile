CC ?= gcc
CFLAGS ?= -std=c17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wshadow
CPPFLAGS ?= -Iinclude
LDLIBS ?= -lm
NODE ?= node
ifeq ($(OS),Windows_NT)
EXE := .exe
ENTRY := -municode
PYTHON ?= py -3
else
EXE :=
ENTRY :=
PYTHON ?= python3
endif

CORE = src/board.c src/ga.c src/logging.c
APP = $(CORE) src/config_io.c src/experiment.c src/path_io.c src/cli.c src/main.c
HEADERS = $(wildcard include/*.h)
SANFLAGS = -std=c17 -g -O1 -Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-omit-frame-pointer
.PHONY: all test test-all experiments clean sanitize
all: crownlab$(EXE)

crownlab$(EXE): $(APP) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ENTRY) $(APP) -o $@ $(LDLIBS)

unit_tests$(EXE): $(CORE) tests/test_ga.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CORE) tests/test_ga.c -o $@ $(LDLIBS)

extra_tests$(EXE): $(CORE) tests/test_ga_extra.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CORE) tests/test_ga_extra.c -o $@ $(LDLIBS)

timing_tests$(EXE): $(CORE) tests/test_timing.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CORE) tests/test_timing.c -o $@ $(LDLIBS)

test: crownlab$(EXE) unit_tests$(EXE) extra_tests$(EXE) timing_tests$(EXE)
	./unit_tests$(EXE)
	./extra_tests$(EXE)
	$(PYTHON) -B tests/test_cli.py ./crownlab$(EXE)
	./timing_tests$(EXE)
	$(PYTHON) -B tests/test_paths.py ./crownlab$(EXE)
	$(PYTHON) -B tests/test_audit.py
	$(PYTHON) -B tests/test_dashboard.py

test-all: test
	$(NODE) tests/test_dashboard.js

experiments: crownlab$(EXE)
	$(PYTHON) -B tools/audit.py --replay ./crownlab$(EXE)
	$(PYTHON) -B tools/analyze.py

sanitize:
	$(CC) $(CPPFLAGS) $(SANFLAGS) $(CORE) tests/test_ga.c -o unit_tests_san$(EXE) $(LDLIBS)
	./unit_tests_san$(EXE)
	$(CC) $(CPPFLAGS) $(SANFLAGS) $(CORE) tests/test_ga_extra.c -o extra_tests_san$(EXE) $(LDLIBS)
	./extra_tests_san$(EXE)
	$(CC) $(CPPFLAGS) $(SANFLAGS) $(ENTRY) $(APP) -o crownlab_san$(EXE) $(LDLIBS)
	$(PYTHON) -B tests/test_cli.py ./crownlab_san$(EXE)
	$(PYTHON) -B tests/test_paths.py ./crownlab_san$(EXE)

clean:
	$(PYTHON) -c "from pathlib import Path; [Path(p+'$(EXE)').unlink(missing_ok=True) for p in 'crownlab unit_tests extra_tests timing_tests unit_tests_san extra_tests_san crownlab_san'.split()]"
