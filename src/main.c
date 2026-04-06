/*
 * main.c — Driver for the MDL compiler front-end
 *
 * Pipeline:
 *   1. Open .mdl source file  → set yyin for Flex
 *   2. Call yyparse()         → Flex + Bison co-routine fills parse_result
 *   3. Print the AST          → confirms what was parsed
 *   4. Run semantic_check()   → validates the AST
 *   5. Exit 0 on success, 1 on any error
 *
 * Usage:
 *   ./mdlc  <source.mdl>
 *   ./mdlc  --help
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "semantic.h"

/* Provided by the generated parser (parser.tab.c) */
extern int       yyparse(void);
extern FILE     *yyin;
extern ASTProgram *parse_result;

static void usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s <file.mdl>\n\n"
        "Memory Description Language compiler front-end.\n"
        "Validates .mdl configuration files using an LALR(1) parser.\n",
        prog);
}

int main(int argc, char *argv[])
{
    if (argc < 2) { usage(argv[0]); return 1; }
    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        usage(argv[0]);
        return 0;
    }

    /* ── 1. Open source file ──────────────────────────────────────────── */
    yyin = fopen(argv[1], "r");
    if (!yyin) {
        perror(argv[1]);
        return 1;
    }

    printf("=== Parsing: %s ===\n\n", argv[1]);

    /* ── 2. Parse (Flex + Bison LALR) ────────────────────────────────── */
    int parse_status = yyparse();
    fclose(yyin);

    if (parse_status != 0 || !parse_result) {
        fprintf(stderr, "parsing failed\n");
        return 1;
    }

    /* ── 3. Print AST ────────────────────────────────────────────────── */
    printf("\n--- Abstract Syntax Tree ---\n");
    ast_print(parse_result);

    /* ── 4. Semantic validation ──────────────────────────────────────── */
    printf("\n--- Semantic Analysis ---\n");
    int sem_status = semantic_check(parse_result);

    /* ── 5. Cleanup & exit ───────────────────────────────────────────── */
    ast_free_program(parse_result);
    return sem_status;
}
