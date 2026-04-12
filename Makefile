# Makefile — Memory Description Language compiler
#
# Build steps:
#   1. bison  → generates parser.tab.c  parser.tab.h  (LALR tables + actions)
#   2. flex   → generates lex.yy.c                    (DFA scanner)
#   3. gcc    → compiles all .c files into the 'mdlc' binary

CC      = gcc
CFLAGS  = -Wall -Wextra -g -Isrc

BISON   = bison
FLEX    = flex

# Generated files land in build/
BUILD   = build
BIN     = mdlc

SRCS    = $(BUILD)/parser.tab.c \
          $(BUILD)/lex.yy.c     \
          src/ast.c             \
          src/trace.c           \
          src/semantic.c        \
          src/main.c

.PHONY: all clean test test-valid test-invalid web-demo

# ── Default target ─────────────────────────────────────────────────────
all: $(BUILD)/$(BIN)

$(BUILD):
	mkdir -p $(BUILD)

# ── Bison: generate LALR parser ────────────────────────────────────────
#   -d  → emit parser.tab.h  (token #defines consumed by the lexer)
#   -v  → emit parser.output (human-readable LALR state table — educational!)
$(BUILD)/parser.tab.c $(BUILD)/parser.tab.h: src/parser.y | $(BUILD)
	$(BISON) -d -v -o $(BUILD)/parser.tab.c src/parser.y
	@echo "[bison] LALR tables written to $(BUILD)/parser.output"

# ── Flex: generate DFA scanner ─────────────────────────────────────────
$(BUILD)/lex.yy.c: src/lexer.l $(BUILD)/parser.tab.h | $(BUILD)
	$(FLEX) -o $(BUILD)/lex.yy.c src/lexer.l

# ── Compile everything ─────────────────────────────────────────────────
$(BUILD)/$(BIN): $(SRCS) | $(BUILD)
	$(CC) $(CFLAGS) -I$(BUILD) -o $@ $(SRCS)
	@echo "[gcc]  binary → $@"

# ── Test targets ───────────────────────────────────────────────────────
test: test-valid test-invalid

test-valid: $(BUILD)/$(BIN)
	@echo ""
	@echo "=== TEST: valid.mdl (expect: success) ==="
	$(BUILD)/$(BIN) tests/valid.mdl && echo "PASS" || echo "FAIL"

test-invalid: $(BUILD)/$(BIN)
	@echo ""
	@echo "=== TEST: invalid.mdl (expect: errors reported) ==="
	$(BUILD)/$(BIN) tests/invalid.mdl ; \
	  [ $$? -ne 0 ] && echo "PASS (errors detected as expected)" || echo "FAIL (errors not detected)"

# ── Clean ──────────────────────────────────────────────────────────────
clean:
	rm -rf $(BUILD)

web-demo: $(BUILD)/$(BIN)
	python3 scripts/serve_demo.py
