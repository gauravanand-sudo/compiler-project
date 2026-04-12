/*
 * semantic.c — Semantic validation for the Memory Description Language
 *
 * This is the compiler "front-end" work that happens after parsing:
 *
 *   Source text
 *       ↓  [Flex]  tokenise
 *   Token stream
 *       ↓  [Bison LALR]  parse & build AST
 *   AST
 *       ↓  [semantic_check]  validate
 *   Validated AST  (ready for code generation / output)
 *
 * We perform a single linear pass over the AST.  A real compiler would
 * use a symbol-table (hash map); here we use a simple array since the
 * number of memory blocks is small.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "ast.h"
#include "semantic.h"
#include "trace.h"

/* ── Error / warning helpers ─────────────────────────────────────────── */

#define MAX_ERRORS 64

typedef struct {
    int    errors;
    int    warnings;
} CheckState;

static void sem_error(CheckState *st, int line, const char *block,
                      const char *fmt, ...)
{
    char message[512];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(message, sizeof message, fmt, ap);
    va_end(ap);

    trace_add_diagnostic("semantic", "error", line, block, message);
    if (!trace_json_mode_enabled()) {
        fprintf(stderr, "semantic error");
        if (block) fprintf(stderr, " in block '%s'", block);
        if (line)  fprintf(stderr, " (line %d)", line);
        fprintf(stderr, ": %s\n", message);
    }
    st->errors++;
}

static void sem_warn(CheckState *st, int line, const char *block,
                     const char *fmt, ...)
{
    char message[512];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(message, sizeof message, fmt, ap);
    va_end(ap);

    trace_add_diagnostic("semantic", "warning", line, block, message);
    if (!trace_json_mode_enabled()) {
        fprintf(stderr, "semantic warning");
        if (block) fprintf(stderr, " in block '%s'", block);
        if (line)  fprintf(stderr, " (line %d)", line);
        fprintf(stderr, ": %s\n", message);
    }
    st->warnings++;
}

/* ── Symbol table (simple string array for block name uniqueness) ───── */

#define MAX_BLOCKS 256

typedef struct {
    const char *name;
    int         line;
} Symbol;

typedef struct {
    Symbol entries[MAX_BLOCKS];
    int    count;
} SymbolTable;

static int symtab_insert(SymbolTable *tbl, const char *name, int line,
                         CheckState *st)
{
    for (int i = 0; i < tbl->count; i++) {
        if (strcmp(tbl->entries[i].name, name) == 0) {
            char message[256];

            snprintf(message, sizeof message,
                     "duplicate memory block '%s' (first defined at line %d)",
                     name, tbl->entries[i].line);
            trace_add_diagnostic("semantic", "error", line, name, message);
            if (!trace_json_mode_enabled()) {
                fprintf(stderr,
                    "semantic error: duplicate memory block '%s' at line %d"
                    " (first defined at line %d)\n",
                    name, line, tbl->entries[i].line);
            }
            st->errors++;
            return 0;  /* not inserted */
        }
    }
    if (tbl->count >= MAX_BLOCKS) {
        fprintf(stderr, "internal error: too many memory blocks\n");
        exit(1);
    }
    tbl->entries[tbl->count].name = name;
    tbl->entries[tbl->count].line = line;
    tbl->count++;
    return 1;
}

/* ── Per-block validation ────────────────────────────────────────────── */

/*
 * Check one memory block.  We scan its property list once, collecting
 * which properties are present, then apply all rules.
 */
static void check_block(MemoryBlock *b, CheckState *st)
{
    /* Track which properties were seen */
    int      has_base = 0, has_size = 0, has_type = 0;
    long long base_val = 0, size_val = 0;
    char     *type_val = NULL;
    int       dup_error = 0;  /* suppress cascading dup warnings */

    /* Bitmask to detect duplicates within the same block */
    int seen[4] = {0, 0, 0, 0};  /* indexed by PropertyKind */

    for (Property *p = b->props; p; p = p->next) {
        /* Duplicate property check */
        if (seen[p->kind]) {
            sem_error(st, p->line, b->name,
                      "duplicate property '%s'",
                      p->kind == PROP_BASE  ? "base"  :
                      p->kind == PROP_SIZE  ? "size"  :
                      p->kind == PROP_TYPE  ? "type"  : "alias");
            dup_error = 1;
            continue;
        }
        seen[p->kind] = 1;

        switch (p->kind) {
        case PROP_BASE:
            has_base  = 1;
            base_val  = p->value.int_val;
            if (base_val < 0)
                sem_error(st, p->line, b->name,
                          "base address must be >= 0, got %lld", base_val);
            break;

        case PROP_SIZE:
            has_size = 1;
            size_val = p->value.int_val;
            if (size_val <= 0)
                sem_error(st, p->line, b->name,
                          "size must be > 0, got %lld", size_val);
            else if (size_val % 4 != 0)
                sem_warn(st, p->line, b->name,
                         "size %lld is not a multiple of 4 (may cause alignment issues)",
                         size_val);
            break;

        case PROP_TYPE:
            has_type  = 1;
            type_val  = p->value.str_val;
            if (strcmp(type_val, "r")   != 0 &&
                strcmp(type_val, "w")   != 0 &&
                strcmp(type_val, "rw")  != 0 &&
                strcmp(type_val, "rwx") != 0)
            {
                sem_error(st, p->line, b->name,
                          "invalid type \"%s\"; must be one of: r, w, rw, rwx",
                          type_val);
            }
            break;

        case PROP_ALIAS:
            if (strlen(p->value.str_val) == 0)
                sem_warn(st, p->line, b->name, "alias is an empty string");
            break;
        }
    }

    /* Required-field checks */
    if (!has_base)
        sem_error(st, b->line, b->name, "missing required property 'base'");
    if (!has_size)
        sem_error(st, b->line, b->name, "missing required property 'size'");
    if (!has_type)
        sem_error(st, b->line, b->name, "missing required property 'type'");

    /* Overlap check: warn if base+size wraps around (overflow) */
    if (has_base && has_size && size_val > 0) {
        unsigned long long end =
            (unsigned long long)base_val + (unsigned long long)size_val;
        if (end < (unsigned long long)base_val)
            sem_warn(st, b->line, b->name,
                     "base (0x%llx) + size (%lld) overflows address space",
                     (long long)base_val, size_val);
    }

    (void)dup_error;  /* suppress unused-variable warning */
}

/* ── Cross-block validation ──────────────────────────────────────────── */

/*
 * Check for overlapping address ranges between blocks.
 * O(n²) — acceptable for a small number of regions.
 */
static void check_overlaps(ASTProgram *prog, CheckState *st)
{
    /* Collect (base, size, name) for blocks that have both */
    typedef struct { long long base, size; const char *name; int line; } Range;
    Range ranges[MAX_BLOCKS];
    int   nranges = 0;

    for (MemoryBlock *b = prog->blocks; b; b = b->next) {
        long long base = -1, size = -1;
        for (Property *p = b->props; p; p = p->next) {
            if (p->kind == PROP_BASE) base = p->value.int_val;
            if (p->kind == PROP_SIZE) size = p->value.int_val;
        }
        if (base >= 0 && size > 0 && nranges < MAX_BLOCKS) {
            ranges[nranges].base = base;
            ranges[nranges].size = size;
            ranges[nranges].name = b->name;
            ranges[nranges].line = b->line;
            nranges++;
        }
    }

    for (int i = 0; i < nranges; i++) {
        for (int j = i + 1; j < nranges; j++) {
            long long ai = ranges[i].base, bi = ranges[i].base + ranges[i].size;
            long long aj = ranges[j].base, bj = ranges[j].base + ranges[j].size;
            /* Ranges overlap when ai < bj && aj < bi */
            if (ai < bj && aj < bi) {
                sem_error(st, ranges[j].line, NULL,
                    "memory regions '%s' (0x%llx–0x%llx) and "
                    "'%s' (0x%llx–0x%llx) overlap",
                    ranges[i].name, ai, bi - 1,
                    ranges[j].name, aj, bj - 1);
            }
        }
    }
}

/* ── Public entry point ──────────────────────────────────────────────── */

int semantic_check(ASTProgram *prog)
{
    CheckState  st  = {0, 0};
    SymbolTable sym = {{}, 0};

    for (MemoryBlock *b = prog->blocks; b; b = b->next) {
        symtab_insert(&sym, b->name, b->line, &st);
        check_block(b, &st);
    }

    check_overlaps(prog, &st);

    if (st.warnings > 0 && !trace_json_mode_enabled())
        fprintf(stderr, "%d warning(s)\n", st.warnings);
    if (st.errors > 0) {
        if (!trace_json_mode_enabled())
            fprintf(stderr, "%d semantic error(s) — validation failed\n", st.errors);
        return 1;
    }

    if (!trace_json_mode_enabled()) {
        printf("semantic check passed (%d block(s) validated)\n",
               sym.count);
    }
    return 0;
}
