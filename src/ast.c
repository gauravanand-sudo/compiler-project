/*
 * ast.c — AST node allocation, reversal, printing, and freeing.
 *
 * Why reversal?
 *   Bison's left-recursive rules (block_list → block_list block) build
 *   lists in source order, but right-recursive rules (block_list → block
 *   block_list) would cause a stack overflow on large inputs.  We use
 *   left-recursion and reverse the resulting linked list once at the end.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"

/* ── Helpers ─────────────────────────────────────────────────────────── */

static void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if (!p) { fprintf(stderr, "out of memory\n"); exit(1); }
    return p;
}

/* ── Constructors ────────────────────────────────────────────────────── */

ASTProgram *ast_make_program(MemoryBlock *blocks)
{
    ASTProgram *prog = xmalloc(sizeof *prog);
    prog->blocks = blocks;
    return prog;
}

MemoryBlock *ast_make_block(char *name, Property *props, int line)
{
    MemoryBlock *b = xmalloc(sizeof *b);
    b->name  = name;   /* already strdup'd by the lexer */
    b->props = props;
    b->line  = line;
    b->next  = NULL;
    return b;
}

Property *ast_make_int_prop(PropertyKind kind, long long val, int line)
{
    Property *p = xmalloc(sizeof *p);
    p->kind      = kind;
    p->is_string = 0;
    p->value.int_val = val;
    p->line = line;
    p->next = NULL;
    return p;
}

Property *ast_make_str_prop(PropertyKind kind, char *val, int line)
{
    Property *p = xmalloc(sizeof *p);
    p->kind      = kind;
    p->is_string = 1;
    p->value.str_val = val;  /* already strdup'd by the lexer */
    p->line = line;
    p->next = NULL;
    return p;
}

/* ── List helpers ────────────────────────────────────────────────────── */

MemoryBlock *ast_prepend_block(MemoryBlock *head, MemoryBlock *block)
{
    block->next = head;
    return block;
}

Property *ast_prepend_prop(Property *head, Property *prop)
{
    prop->next = head;
    return prop;
}

MemoryBlock *ast_reverse_blocks(MemoryBlock *head)
{
    MemoryBlock *prev = NULL, *cur = head, *next;
    while (cur) { next = cur->next; cur->next = prev; prev = cur; cur = next; }
    return prev;
}

Property *ast_reverse_props(Property *head)
{
    Property *prev = NULL, *cur = head, *next;
    while (cur) { next = cur->next; cur->next = prev; prev = cur; cur = next; }
    return prev;
}

/* ── Printing (pretty-print the AST) ────────────────────────────────── */

static const char *prop_kind_name(PropertyKind k)
{
    switch (k) {
        case PROP_BASE:  return "base";
        case PROP_SIZE:  return "size";
        case PROP_TYPE:  return "type";
        case PROP_ALIAS: return "alias";
    }
    return "?";
}

void ast_print(ASTProgram *prog)
{
    if (!prog) return;
    printf("AST: program\n");
    for (MemoryBlock *b = prog->blocks; b; b = b->next) {
        printf("  memory \"%s\"  (line %d)\n", b->name, b->line);
        for (Property *p = b->props; p; p = p->next) {
            printf("    %s = ", prop_kind_name(p->kind));
            if (p->is_string)
                printf("\"%s\"\n", p->value.str_val);
            else
                printf("0x%llx  (%lld)\n", p->value.int_val, p->value.int_val);
        }
    }
}

/* ── Freeing ─────────────────────────────────────────────────────────── */

static void free_props(Property *p)
{
    while (p) {
        Property *next = p->next;
        if (p->is_string) free(p->value.str_val);
        free(p);
        p = next;
    }
}

void ast_free_program(ASTProgram *prog)
{
    if (!prog) return;
    MemoryBlock *b = prog->blocks;
    while (b) {
        MemoryBlock *next = b->next;
        free(b->name);
        free_props(b->props);
        free(b);
        b = next;
    }
    free(prog);
}
