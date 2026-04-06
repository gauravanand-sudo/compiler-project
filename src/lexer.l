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
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "parser.tab.h"

/* Forward-declared so yyerror in parser.y can use it */
extern int yylineno;
%}

%option noyywrap
%option yylineno

/* Start condition for block comments */
%x BLOCK_COMMENT

%%

 /* ── Keywords ──────────────────────────────────────────────────────── */
"memory"        { return MEMORY; }
"base"          { return BASE;   }
"size"          { return SIZE;   }
"type"          { return TYPE;   }
"alias"         { return ALIAS;  }

 /* ── Integer literals ───────────────────────────────────────────────── */
 /* Hex must come before decimal so 0x… isn't tokenised as '0' + 'x…'   */
0[xX][0-9a-fA-F]+  {
    yylval.ival = strtoll(yytext, NULL, 16);
    return NUMBER;
}
[0-9]+  {
    yylval.ival = strtoll(yytext, NULL, 10);
    return NUMBER;
}

 /* ── String literals (no escape sequences for simplicity) ───────────── */
\"[^\"\\n]*\"  {
    /* Strip surrounding quotes before storing */
    yylval.sval = strndup(yytext + 1, yyleng - 2);
    return STRING;
}

 /* ── Identifiers ────────────────────────────────────────────────────── */
[a-zA-Z_][a-zA-Z0-9_]*  {
    yylval.sval = strdup(yytext);
    return IDENT;
}

 /* ── Single-character punctuation ──────────────────────────────────── */
[{}=;]          { return yytext[0]; }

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
    fprintf(stderr, "error: unterminated block comment\n");
    return 0;
}

 /* ── Anything else is an error ──────────────────────────────────────── */
.  {
    fprintf(stderr, "lexical error at line %d: unexpected character '%s'\n",
            yylineno, yytext);
}

%%
