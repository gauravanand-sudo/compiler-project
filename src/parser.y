/*
 * parser.y — Bison LALR(1) grammar for the Memory Description Language
 *
 * ── What is an LALR parser? ──────────────────────────────────────────
 *
 * LALR stands for "Look-Ahead Left-to-right Rightmost-derivation".
 *
 *   L  → input is scanned Left to right
 *   A  → states are Amalgamated (merged) from the canonical LR(1) automaton
 *        to keep the table small (that's the difference from full LR(1))
 *   L  → the parse corresponds to a Left-recursive grammar in reverse
 *        (we build Rightmost derivations, then read the reductions bottom-up)
 *   R  → Rightmost derivation: at each step the rightmost non-terminal
 *        is expanded
 *  (1) → 1 token of Look-Ahead is sufficient to decide which action to take
 *
 * Bison works with a shift/reduce automaton:
 *   SHIFT  → push the next token onto the stack (move forward in input)
 *   REDUCE → pop RHS symbols, push the LHS non-terminal (fire a grammar rule)
 *   ACCEPT → the start symbol covers the whole input — done!
 *
 * The generated parser table is written to parser.tab.c / parser.tab.h.
 *
 * ── Grammar for MDL ──────────────────────────────────────────────────
 *
 *   program    → block_list
 *   block_list → block_list block   (left-recursive — O(1) stack)
 *              | block
 *   block      → MEMORY IDENT '{' prop_list '}'
 *   prop_list  → prop_list prop
 *              | prop
 *   prop       → BASE  '=' NUMBER ';'
 *              | SIZE  '=' NUMBER ';'
 *              | TYPE  '=' STRING ';'
 *              | ALIAS '=' STRING ';'
 */

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "trace.h"

/* The finished AST root is stored here for main() to consume */
ASTProgram *parse_result = NULL;

/* Provided by Flex */
extern int  yylex(void);
extern int  yylineno;

void yyerror(const char *msg);
%}

/* ── Tell Bison 2.3 to include verbose error messages ──────────────── */
%error-verbose

/* ── Semantic value types ────────────────────────────────────────────── */
/*
 * %union declares the C union that Bison uses for $$ / $1 / … values.
 * Each terminal or non-terminal that carries a value is tagged with
 * one of these fields via %token<tag> or %type<tag>.
 */
%union {
    long long    ival;   /* for NUMBER tokens and integer properties */
    char        *sval;   /* for STRING / IDENT tokens                */
    Property    *prop;   /* for a single property node               */
    MemoryBlock *block;  /* for a memory block node                  */
}

/* ── Terminal declarations ───────────────────────────────────────────── */
%token MEMORY BASE SIZE TYPE ALIAS
%token <ival> NUMBER
%token <sval> STRING IDENT

/* ── Non-terminal types ──────────────────────────────────────────────── */
%type <block> block block_list
%type <prop>  prop  prop_list

/* ── Start symbol ───────────────────────────────────────────────────── */
%start program

%%

/* ── Grammar rules with AST-building actions ────────────────────────── */

/*
 * program: the top-level rule.
 * After parsing completes we reverse the block list (which was built
 * in reverse order by the left-recursive block_list rule) and store
 * the root in parse_result.
 */
program
    : block_list
        {
            MemoryBlock *in_order = ast_reverse_blocks($1);
            parse_result = ast_make_program(in_order);
            trace_add_parse_event("program -> block_list",
                                  "Completed top-level program node",
                                  yylineno);
        }
    ;

/*
 * block_list: left-recursive so the Bison stack stays O(1).
 *
 * Left-recursion is LALR-friendly; right-recursion would require
 * the entire input to live on the stack simultaneously.
 *
 * After reduction, the list is in *reverse* source order.
 * ast_reverse_blocks() in the program rule fixes that.
 */
block_list
    : block_list block   {
            $$ = ast_prepend_block($1, $2);
            trace_add_parse_event("block_list -> block_list block",
                                  "Appended memory block to the program list",
                                  yylineno);
        }
    | block              {
            $$ = $1;
            trace_add_parse_event("block_list -> block",
                                  "Started the program block list",
                                  yylineno);
        }
    ;

/*
 * block: one memory { … } declaration.
 * $2 = IDENT (block name), $4 = prop_list (reversed).
 */
block
    : MEMORY IDENT '{' prop_list '}'
        {
            Property *in_order = ast_reverse_props($4);
            $$ = ast_make_block($2, in_order, yylineno);
            trace_add_parse_event("block -> MEMORY IDENT '{' prop_list '}'",
                                  "Built a memory block node in the AST",
                                  yylineno);
        }
    ;

/*
 * prop_list: left-recursive list of property assignments.
 * Also built in reverse; ast_reverse_props() in block rule fixes it.
 */
prop_list
    : prop_list prop  {
            $$ = ast_prepend_prop($1, $2);
            trace_add_parse_event("prop_list -> prop_list prop",
                                  "Attached another property to the block",
                                  yylineno);
        }
    | prop            {
            $$ = $1;
            trace_add_parse_event("prop_list -> prop",
                                  "Started a property list for the block",
                                  yylineno);
        }
    ;

/*
 * prop: one key = value ; line.
 * We record yylineno so semantic errors can cite the exact source line.
 */
prop
    : BASE  '=' NUMBER ';'  {
            $$ = ast_make_int_prop(PROP_BASE,  $3, yylineno);
            trace_add_parse_event("prop -> BASE '=' NUMBER ';'",
                                  "Reduced a base assignment",
                                  yylineno);
        }
    | SIZE  '=' NUMBER ';'  {
            $$ = ast_make_int_prop(PROP_SIZE,  $3, yylineno);
            trace_add_parse_event("prop -> SIZE '=' NUMBER ';'",
                                  "Reduced a size assignment",
                                  yylineno);
        }
    | TYPE  '=' STRING ';'  {
            $$ = ast_make_str_prop(PROP_TYPE,  $3, yylineno);
            trace_add_parse_event("prop -> TYPE '=' STRING ';'",
                                  "Reduced a type assignment",
                                  yylineno);
        }
    | ALIAS '=' STRING ';'  {
            $$ = ast_make_str_prop(PROP_ALIAS, $3, yylineno);
            trace_add_parse_event("prop -> ALIAS '=' STRING ';'",
                                  "Reduced an alias assignment",
                                  yylineno);
        }
    ;

%%

/* ── Error reporting ─────────────────────────────────────────────────── */

/*
 * yyerror is called by the generated parser whenever a syntax error is
 * detected.  With %error-verbose, Bison fills in a helpful message like
 * "expected '}' before 'base'".
 */
void yyerror(const char *msg)
{
    trace_record_syntax_error(yylineno, msg);
    if (!trace_json_mode_enabled())
        fprintf(stderr, "syntax error at line %d: %s\n", yylineno, msg);
}
