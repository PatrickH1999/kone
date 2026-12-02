CC := gcc

# The display grid, for the VM and, through kasm -D, for klib/io/disp.kasm.
# The hardware is 20x4 regardless: the LCD2004 and the Logisim TTY.
DISP_NCOLS := 40
DISP_NROWS := 24

CPPFLAGS := -D_POSIX_C_SOURCE=200809L -D_GNU_SOURCE \
            -DDISP_NCOLS=$(DISP_NCOLS) -DDISP_NROWS=$(DISP_NROWS)

CFLAGS := -std=c2x -Wall -Wextra -Wpedantic -Wunused-function -O2

DEPFLAGS = -MMD -MP

TARGET := bin/kone

# The two programs are a directory each under src/; kasm has its own makefile.
KONE_DIR := src/kone
KASM_DIR := src/kasm

SRCS := $(wildcard $(KONE_DIR)/*.c)
OBJS := $(patsubst $(KONE_DIR)/%.c, obj/%.o, $(SRCS))
DEPS := $(OBJS:.o=.d)

TEST_SRCS := $(wildcard tests/*.c)
TEST_BINS := $(patsubst tests/%.c, bin/%, $(TEST_SRCS))
TEST_OBJS := $(filter-out obj/kone.o, $(OBJS))

EXAMPLE_SRCS := $(wildcard examples/*.kasm)
EXAMPLE_TARGETS := $(patsubst examples/%.kasm, bin/%.bin, $(EXAMPLE_SRCS))

# kasm emits no dependency files, so any klib change rebuilds every example.
KLIB_SRCS := $(wildcard klib/*.kasm klib/*/*.kasm)

KLIB_TEST_SRCS := $(wildcard tests/klib/*.kasm)
KLIB_TEST_BINS := $(patsubst tests/klib/test_%.kasm, bin/test_klib_%.bin, \
                            $(KLIB_TEST_SRCS))

# A klib test never halts, so its display is polled for the summary row for
# this long.
KLIB_TEST_TIMEOUT := 20

KASM := bin/kasm
KASMFLAGS := -D DISP_NCOLS=$(DISP_NCOLS) -D DISP_NROWS=$(DISP_NROWS)
KASM_SRCS := $(wildcard $(KASM_DIR)/*.c) $(wildcard $(KASM_DIR)/*.h)
KASM_OBJS := obj/assembler.o obj/isa.o obj/symtab.o
KASM_TEST_BIN := bin/test_kasm

# Typed into the python example, each case's display is compared with its .out.
PYTHON_TEST_CASES := $(wildcard tests/python/*.in)

TEST_GROUPS := test-kone test-kasm test-klib test-python

include tools/test.mk

PREFIX ?= $(HOME)/.local

$(shell mkdir -p bin obj)

.PHONY: all check clean clean-build debug examples format hooks install kasm kone test \
        $(TEST_GROUPS)

# Main targets.

all: $(TARGET) $(KASM) $(EXAMPLE_TARGETS)

check: format all

# The circuits and the boards are a directory each, with a makefile each.
logisim_%:
	@$(MAKE) -C logisim $*

kicad_%:
	@$(MAKE) -C kicad $*

# Takes the routed boards with it, about 25 minutes of Freerouting.
clean: clean-build logisim_clean kicad_clean
	@targets='.ruff_cache'; $(RM_RF)
	rm -f $(PREFIX)/bin/kone $(PREFIX)/bin/kasm

# Only the C build, so a debug build leaves the boards alone.
clean-build:
	$(MAKE) -C $(KASM_DIR) clean
	@targets='bin obj'; $(RM_RF)

debug: CFLAGS += -g -O0 -DDEBUG
debug: clean-build all

examples: $(EXAMPLE_TARGETS)

# C with clang-format, python with ruff or black -- neither is a build
# dependency, so a missing formatter is reported rather than fatal.
PYTHON_SRCS := $(shell find logisim kicad -name '*.py' \
                     -not -path '*__pycache__*')

format:
	clang-format -i $$(find . -name '*.c' -or -name '*.h')
	@if command -v ruff > /dev/null 2>&1; then \
		ruff format $(PYTHON_SRCS); \
	elif command -v black > /dev/null 2>&1; then \
		black $(PYTHON_SRCS); \
	else \
		printf 'format: no ruff or black, python left alone '; \
		printf '(pacman -S python-ruff)\n'; \
	fi

# The pre-commit hook lives in tools/hooks and is copied in, since .git is
# not under version control.
hooks:
	install -m755 tools/hooks/pre-commit .git/hooks/pre-commit
	@echo 'pre-commit hook installed'

install: $(TARGET) $(KASM) examples
	mkdir -p $(PREFIX)/bin
	install -Dm755 $(TARGET) $(PREFIX)/bin/kone
	install -Dm755 $(KASM) $(PREFIX)/bin/kasm

kasm: $(KASM)

kone: $(TARGET)

# Sub makes, not prerequisites: a failing group must not stop the others.
test:
	@$(TEST_COLORS); \
	passed=0; failed=0; \
	for g in $(TEST_GROUPS); do \
		if $(MAKE) --no-print-directory $$g; then \
			passed=$$((passed + 1)); \
		else \
			failed=$$((failed + 1)); \
		fi; \
	done; \
	group='test groups'; \
	$(TEST_SUMMARY)

# Rules they build through.

$(KASM): $(KASM_SRCS)
	$(MAKE) -C $(KASM_DIR)

$(KASM_TEST_BIN): tests/kasm/test_kasm.c $(KASM)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(KASM_OBJS) -o $@

$(TARGET): $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

bin/%: tests/%.c $(TEST_OBJS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(TEST_OBJS) -o $@

bin/%.bin: examples/%.kasm $(KLIB_SRCS) $(KASM)
	$(KASM) $(KASMFLAGS) -i $< -o $@

bin/test_klib_%.bin: tests/klib/test_%.kasm $(KLIB_SRCS) $(KASM)
	$(KASM) $(KASMFLAGS) -i $< -o $@

bin/test_klib_euler.bin: examples/euler.kasm

# $(shell mkdir) above runs once, before `debug` deletes both mid-run.
obj bin:
	mkdir -p $@

obj/%.o: $(KONE_DIR)/%.c | obj bin
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

test-kasm: $(KASM_TEST_BIN)
	@$(TEST_COLORS); \
	passed=0; failed=0; \
	printf "\n"; \
	if ./$(KASM_TEST_BIN); then \
		printf "$${bld}$${grn}[ PASS ] $${dflt}%s$${rst}\n\n" "$(KASM_TEST_BIN)"; \
		passed=1; \
	else \
		printf "$${bld}$${red}[ FAIL ] $${dflt}%s$${rst}\n\n" "$(KASM_TEST_BIN)"; \
		failed=1; \
	fi; \
	group=kasm; \
	$(TEST_SUMMARY)

# A kone program never halts, so every case here has to be killed. The VM forks
# a display and a keyboard child, and an interrupted make would orphan the lot:
# they keep bin/kone and their redirected output open, which on a FUSE mount
# leaves .fuse_hidden entries that make `clean` fail on a non-empty bin/.
test-klib: $(KLIB_TEST_BINS) $(TARGET)
	@$(TEST_COLORS); \
	trap 'pkill -f "$(TARGET) -b bin/test_klib[_]" > /dev/null 2>&1' \
		INT TERM HUP EXIT; \
	passed=0; failed=0; \
	printf "\n"; \
	for t in $(KLIB_TEST_BINS); do \
		name=$$(basename $$t .bin | sed 's/^test_klib_//'); \
		stem=tests/klib/test_$$name; \
		if [ -f $$stem.in ]; then in=$$stem.in; else in=/dev/null; fi; \
		out=$$t.out; \
		./$(TARGET) -b $$t < $$in > $$out 2>&1 & \
		pid=$$!; \
		i=0; \
		while [ $$i -lt $$(($(KLIB_TEST_TIMEOUT) * 5)) ]; do \
			if grep -aqE 'ALL PASS|FAILED' $$out; then break; fi; \
			i=$$((i + 1)); \
			sleep 0.2; \
		done; \
		sleep 0.4; \
		pkill -P $$pid > /dev/null 2>&1; \
		kill $$pid > /dev/null 2>&1; \
		wait $$pid 2>/dev/null; \
		pkill -f "$(TARGET) -b $$t" > /dev/null 2>&1; \
		a='BEGIN{RS="\033\\[3J"}{p=c;c=$$0}END{n=gsub(/\n/,"&",c);m=gsub(/\n/,"&",p);printf "%s",n>=m?c:p}'; \
		awk "$$a" $$out | sed 's/\x1b\[[0-9;]*[A-Za-z]//g; s/[[:space:]]*$$//' \
			> $$out.frame; \
		grep -aoE '(PASS|FAIL):[a-z0-9_]+' $$out | awk '!seen[$$0]++' | \
		while IFS=: read -r r c; do \
			if [ "$$r" = PASS ]; then col=$$dgrn; else col=$$dred; fi; \
			printf "$$col[ %s ] $${rst}$${wht}%s$${rst}\n" "$$r" "$$c"; \
		done; \
		expect_failed=0; \
		if [ -f $$stem.expect ]; then \
			while IFS= read -r row; do \
				if [ -z "$$row" ]; then continue; fi; \
				if grep -Fxq -- "$$row" $$out.frame; then \
					printf "$$dgrn[ PASS ] $${rst}$${wht}%s_printed_%s$${rst}\n" \
						"$$name" "$$row"; \
				else \
					printf "$$dred[ FAIL ] $${rst}$${wht}%s: no display row '%s'$${rst}\n" \
						"$$name" "$$row"; \
					expect_failed=1; \
				fi; \
			done < $$stem.expect; \
		fi; \
		if ! grep -aq 'ALL PASS' $$out; then \
			if ! grep -aq 'FAILED' $$out; then \
				printf "$$dred[ FAIL ] $${rst}$${wht}%s: no summary within %ss$${rst}\n" \
					"$$t" "$(KLIB_TEST_TIMEOUT)"; \
			fi; \
			failed=$$((failed + 1)); \
		elif [ $$expect_failed -ne 0 ]; then \
			failed=$$((failed + 1)); \
		else \
			passed=$$((passed + 1)); \
		fi; \
		rm -f $$out $$out.frame; \
	done; \
	printf "\n"; \
	group=klib; \
	$(TEST_SUMMARY)

# A case waits out each line's run, so a few seconds each.
test-python: bin/python.bin $(TARGET)
	@$(TEST_COLORS); \
	trap 'pkill -f "$(TARGET) -b bin/python[.]bin" > /dev/null 2>&1' \
		INT TERM HUP; \
	passed=0; failed=0; \
	printf "\n"; \
	for c in $(PYTHON_TEST_CASES); do \
		name=$$(basename $$c .in); \
		if d=$$(tests/python/run.sh ./$(TARGET) bin/python.bin $$c | \
				diff -u tests/python/$$name.out -); then \
			printf "$$dgrn[ PASS ] $${rst}$${wht}python_%s$${rst}\n" "$$name"; \
			passed=$$((passed + 1)); \
		else \
			printf "$$dred[ FAIL ] $${rst}$${wht}python_%s$${rst}\n" "$$name"; \
			printf '%s\n' "$$d"; \
			failed=$$((failed + 1)); \
		fi; \
	done; \
	printf "\n"; \
	group=python; \
	$(TEST_SUMMARY)

test-kone: $(TEST_BINS)
	@$(TEST_COLORS); \
	passed=0; failed=0; \
	printf "\n"; \
	for t in $(TEST_BINS); do \
		if ./$$t; then \
			printf "$${bld}$${grn}[ PASS ] $${dflt}%s$${rst}\n\n" "$$t"; \
			passed=$$((passed + 1)); \
		else \
			printf "$${bld}$${red}[ FAIL ] $${dflt}%s$${rst}\n\n" "$$t"; \
			failed=$$((failed + 1)); \
		fi; \
	done; \
	group=kone; \
	$(TEST_SUMMARY)

-include $(DEPS)
