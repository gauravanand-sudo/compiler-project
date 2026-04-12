/*
 * lexer.l — Flex lexer for the Memory Description Language (MDL)
 *
 * Flex generates a DFA-based scanner.  Each rule is a regex → action pair.
 * Rules are tried in order; the longest match wins (maximal munch rule).
 *
 * Tokens returned here are consumed by Bison's LALR parser (parser.y).
 * The token constants (MEMORY, IDENT, …) are #defined by Bison in
 * parser.tab.h.
 *
 * %option yylineno  tells Flex to maintain the global yylineno counter
 * automatically, incrementing it on every '\n' in any matched token.
 */

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "parser.tab.h"
#include "trace.h"

/* Forward-declared so yyerror in parser.y can use it */
extern int yylineno;
%}

%option noyywrap
%option yylineno

/* Start condition for block comments */
%x BLOCK_COMMENT

%%

 /* ── Keywords ──────────────────────────────────────────────────────── */
"memory"        { trace_add_token("MEMORY", yytext, yylineno); return MEMORY; }
"base"          { trace_add_token("BASE", yytext, yylineno); return BASE;   }
"size"          { trace_add_token("SIZE", yytext, yylineno); return SIZE;   }
"type"          { trace_add_token("TYPE", yytext, yylineno); return TYPE;   }
"alias"         { trace_add_token("ALIAS", yytext, yylineno); return ALIAS;  }

 /* ── Integer literals ───────────────────────────────────────────────── */
 /* Hex must come before decimal so 0x… isn't tokenised as '0' + 'x…'   */
0[xX][0-9a-fA-F]+  {
    yylval.ival = strtoll(yytext, NULL, 16);
    trace_add_token("NUMBER", yytext, yylineno);
    return NUMBER;
}
[0-9]+  {
    yylval.ival = strtoll(yytext, NULL, 10);
    trace_add_token("NUMBER", yytext, yylineno);
    return NUMBER;
}

 /* ── String literals (no escape sequences for simplicity) ───────────── */
\"[^\"\\n]*\"  {
    /* Strip surrounding quotes before storing */
    yylval.sval = strndup(yytext + 1, yyleng - 2);
    trace_add_token("STRING", yytext, yylineno);
    return STRING;
}

 /* ── Identifiers ────────────────────────────────────────────────────── */
[a-zA-Z_][a-zA-Z0-9_]*  {
    yylval.sval = strdup(yytext);
    trace_add_token("IDENT", yytext, yylineno);
    return IDENT;
}

 /* ── Single-character punctuation ──────────────────────────────────── */
[{}=;]          {
    char punct_name[16];
    snprintf(punct_name, sizeof punct_name, "'%c'", yytext[0]);
    trace_add_token(punct_name, yytext, yylineno);
    return yytext[0];
}

 /* ── Whitespace (ignored) ────────────────────────────────────────────── */
[ \t\r\n]+      { /* skip — yylineno counts the newlines for us */ }

 /* ── Line comments  // … ────────────────────────────────────────────── */
\/\/[^\n]*      { /* discard to end of line */ }

 /* Block comments */
"/*"            { BEGIN(BLOCK_COMMENT); }
<BLOCK_COMMENT>"*/"   { BEGIN(INITIAL); }
<BLOCK_COMMENT>\n     { /* yylineno counts it */ }
<BLOCK_COMMENT>.      { /* discard body */ }
<BLOCK_COMMENT><<EOF>> {
    trace_add_diagnostic("tokenization", "error", yylineno, NULL,
                         "Unterminated block comment");
    if (!trace_json_mode_enabled())
        fprintf(stderr, "error: unterminated block comment\n");
    return 0;
}

 /* ── Anything else is an error ──────────────────────────────────────── */
.  {
    trace_record_lexical_error(yylineno, yytext);
    if (!trace_json_mode_enabled()) {
        fprintf(stderr, "lexical error at line %d: unexpected character '%s'\n",
                yylineno, yytext);
    }
}

%%
