CFLAGS     ?= -std=c11 -O2 -g -Wall -Wextra -Wpedantic
CPPFLAGS   := -Isrc

ifdef INT_BITS
CPPFLAGS   += -DZIP_IMAGE_INTEGER_BITS=$(INT_BITS)
endif
SANFLAGS   ?= -fsanitize=address,undefined -fno-omit-frame-pointer

SCRYER     ?= scryer-prolog

# make V=1 prints the full commands
ifeq ($(V),1)
Q   :=
say := @:
else
Q   := @
say := @printf '  %-9s %s\n'
endif

BUILD := build
GEN   := $(BUILD)/gen
VM    := src/zip.c src/builtin.c src/error.c src/atoms.c
SRCS  := $(VM) src/image.c src/main.c
HDRS  := src/zip.h src/image.h src/atoms.h src/unify.h
PROLOG := zipc $(wildcard prolog/*.pl)

.PHONY: all test sanitize bench clean format format-check

all: $(BUILD)/zip $(GEN)/gen.pl $(GEN)/concat.bin

$(BUILD)/codegen: src/codegen.c $(VM) $(HDRS) | $(BUILD)
	$(say) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ src/codegen.c $(VM)

$(GEN)/gen.pl: $(BUILD)/codegen | $(GEN)
	$(say) CODEGEN $@
	$(Q)$(BUILD)/codegen > $@.tmp
	$(Q)mv $@.tmp $@

$(GEN)/%.bin: test/%.pl $(PROLOG) $(GEN)/gen.pl | $(GEN)
	$(Q)SCRYER=$(SCRYER) ./zipc $< $@

$(GEN)/asm/%.bin: test/%.asm.pl $(PROLOG) $(GEN)/gen.pl | $(GEN)/asm
	$(Q)SCRYER=$(SCRYER) ./zipc -a $< $@

$(BUILD)/zip: $(SRCS) $(HDRS) | $(BUILD)
	$(say) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SRCS)

# Stacks big enough for trilog's benchmarks, with no GC.
BENCHFLAGS ?= -DZIP_LOCAL_STACK_WORDS=65536 -DZIP_GLOBAL_STACK_WORDS=1048576 \
              -DZIP_TRAIL_WORDS=65536 -DZIP_ATOMS=32768 -DZIP_ATOM_BYTES=262144

$(BUILD)/zip-bench: $(SRCS) $(HDRS) | $(BUILD)
	$(say) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) $(BENCHFLAGS) -o $@ $(SRCS)

bench: $(BUILD)/zip-bench $(GEN)/gen.pl
	$(say) BENCH bench
	$(Q)SCRYER=$(SCRYER) ZIP=$(BUILD)/zip-bench bench/run.sh

$(BUILD)/zip-san: $(SRCS) $(HDRS) | $(BUILD)
	$(say) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) $(SANFLAGS) -o $@ $(SRCS)

test: $(BUILD)/zip $(GEN)/gen.pl
	$(say) BATS test
	$(Q)SCRYER=$(SCRYER) bats test

sanitize: $(BUILD)/zip-san $(GEN)/gen.pl
	$(say) BATS "test (zip-san)"
	$(Q)SCRYER=$(SCRYER) ZIP=$(BUILD)/zip-san bats test

$(BUILD) $(GEN) $(GEN)/asm:
	$(Q)mkdir -p $@

clean:
	rm -rf $(BUILD)

format:
	clang-format -i $(wildcard src/*.c) $(wildcard src/*.h)

format-check:
	clang-format --dry-run --Werror $(wildcard src/*.c) $(wildcard src/*.h)
