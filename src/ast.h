/*
 * ast.h — Abstract Syntax Tree definitions for the Memory Description Language
 *
 * The AST is built bottom-up by Bison's semantic actions as it reduces
 * grammar rules. Each grammar rule fires a C action that allocates an
 * AST node and returns it as the rule's semantic value ($$).
 *
 * Tree shape:
 *
 *   ASTNode (program)
 *     └── MemoryBlock  "RAM"
 *           ├── Property  BASE  = 0x1000
 *           ├── Property  SIZE  = 4096
 *           └── Property  TYPE  = "rw"
 *     └── MemoryBlock  "ROM"
 *           └── ...
 */

#ifndef AST_H
#define AST_H

/* ── Property kinds ─────────────────────────────────────────────────── */

typedef enum {
    PROP_BASE,   /* integer: start address      */
    PROP_SIZE,   /* integer: byte count         */
    PROP_TYPE,   /* string:  "r" | "w" | "rw"  */
    PROP_ALIAS   /* string:  optional label     */
} PropertyKind;

/* ── A single key=value line inside a memory block ──────────────────── */

typedef struct Property {
    PropertyKind  kind;
    int           is_string;   /* 1 → str_val is valid, 0 → int_val */
    union {
        long long  int_val;
        char      *str_val;
    } value;
    int           line;        /* source line (for error messages)  */
    struct Property *next;     /* linked list within a block        */
} Property;

/* ── A memory { ... } block ─────────────────────────────────────────── */

typedef struct MemoryBlock {
    char            *name;
    Property        *props;    /* head of property linked list      */
    int              line;     /* line where 'memory' keyword appeared */
    struct MemoryBlock *next;  /* linked list of blocks in the file */
} MemoryBlock;

/* ── Root of the entire parse tree ─────────────────────────────────── */

typedef struct {
    MemoryBlock *blocks;       /* head of block linked list         */
} ASTProgram;

/* ── Constructor helpers (defined in ast.c) ─────────────────────────── */

ASTProgram *ast_make_program(MemoryBlock *blocks);
MemoryBlock *ast_make_block(char *name, Property *props, int line);
Property   *ast_make_int_prop(PropertyKind kind, long long val, int line);
Property   *ast_make_str_prop(PropertyKind kind, char *val,      int line);

/* Prepend helpers (build lists in parser, reversed, then reverse once) */
MemoryBlock *ast_prepend_block(MemoryBlock *head, MemoryBlock *block);
Property    *ast_prepend_prop(Property *head, Property *prop);
MemoryBlock *ast_reverse_blocks(MemoryBlock *head);
Property    *ast_reverse_props(Property *head);

/* Print & free */
void ast_print(ASTProgram *prog);
void ast_free_program(ASTProgram *prog);

#endif /* AST_H */
