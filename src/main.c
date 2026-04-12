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
#include "trace.h"

/* Provided by the generated parser (parser.tab.c) */
extern int       yyparse(void);
extern int       yylex(void);
extern FILE     *yyin;
extern ASTProgram *parse_result;
extern int       yylineno;
extern void      yyrestart(FILE *input_file);

static void usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s <file.mdl>\n"
        "       %s --json-stages <file.mdl>\n\n"
        "Memory Description Language compiler front-end.\n"
        "Validates .mdl configuration files using an LALR(1) parser.\n",
        prog, prog);
}

static char *read_file(const char *path)
{
    FILE *fp;
    long size;
    char *buffer;

    fp = fopen(path, "rb");
    if (!fp) return NULL;

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }

    size = ftell(fp);
    if (size < 0) {
        fclose(fp);
        return NULL;
    }

    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return NULL;
    }

    buffer = malloc((size_t)size + 1);
    if (!buffer) {
        fclose(fp);
        fprintf(stderr, "out of memory\n");
        exit(1);
    }

    if (fread(buffer, 1, (size_t)size, fp) != (size_t)size) {
        fclose(fp);
        free(buffer);
        return NULL;
    }

    buffer[size] = '\0';
    fclose(fp);
    return buffer;
}

static int run_tokenization_pass(const char *path)
{
    int token;

    yyin = fopen(path, "r");
    if (!yyin) {
        perror(path);
        return 0;
    }

    yylineno = 1;
    yyrestart(yyin);
    while ((token = yylex()) != 0) {
        (void)token;
    }
    fclose(yyin);
    yyin = NULL;
    return 1;
}

int main(int argc, char *argv[])
{
    const char *source_path;
    int json_mode = 0;
    int parse_status;
    int sem_status = 1;

    if (argc < 2) { usage(argv[0]); return 1; }
    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        usage(argv[0]);
        return 0;
    }

    if (argc == 3 && strcmp(argv[1], "--json-stages") == 0) {
        json_mode = 1;
        source_path = argv[2];
    } else if (argc == 2) {
        source_path = argv[1];
    } else {
        usage(argv[0]);
        return 1;
    }

    parse_result = NULL;

    if (json_mode) {
        char *source_code = read_file(source_path);

        if (!source_code) {
            perror(source_path);
            return 1;
        }

        trace_reset();
        trace_enable_json_mode();
        trace_set_source_name(source_path);
        trace_set_source_code(source_code);
        trace_set_token_capture(1);
        trace_set_tokenization_status(1);
        trace_set_parsing_status(0);
        trace_set_semantic_status(0);

        free(source_code);

        if (!run_tokenization_pass(source_path)) {
            return 1;
        }
    }

    /* ── 1. Open source file ──────────────────────────────────────────── */
    yyin = fopen(source_path, "r");
    if (!yyin) {
        perror(source_path);
        return 1;
    }

    yylineno = 1;
    yyrestart(yyin);
    if (json_mode)
        trace_set_token_capture(0);

    if (!json_mode)
        printf("=== Parsing: %s ===\n\n", source_path);

    /* ── 2. Parse (Flex + Bison LALR) ────────────────────────────────── */
    parse_status = yyparse();
    fclose(yyin);
    yyin = NULL;

    if (json_mode)
        trace_set_parsing_status(parse_status == 0 && parse_result != NULL);

    if (parse_status != 0 || !parse_result) {
        if (json_mode) {
            trace_print_json(parse_result);
            trace_reset();
        } else {
            fprintf(stderr, "parsing failed\n");
        }
        return 1;
    }

    /* ── 3. Print AST ────────────────────────────────────────────────── */
    if (!json_mode) {
        printf("\n--- Abstract Syntax Tree ---\n");
        ast_print(parse_result);
    }

    /* ── 4. Semantic validation ──────────────────────────────────────── */
    if (!json_mode)
        printf("\n--- Semantic Analysis ---\n");
    sem_status = semantic_check(parse_result);

    if (json_mode) {
        trace_set_semantic_status(sem_status == 0);
        trace_print_json(parse_result);
    }

    /* ── 5. Cleanup & exit ───────────────────────────────────────────── */
    ast_free_program(parse_result);
    parse_result = NULL;
    if (json_mode)
        trace_reset();
    return sem_status;
}
