/*
 * semantic.h — Semantic analysis pass for the Memory Description Language
 *
 * After the LALR parser builds the AST, we walk it to enforce rules that
 * cannot be expressed in a context-free grammar, e.g.:
 *   • duplicate block names        (context-sensitive: needs a symbol table)
 *   • required properties present  (structural constraint)
 *   • value range checks            (value-dependent constraint)
 *   • valid "type" strings          (domain constraint)
 *
 * Returns 0 on success, non-zero if any error was found.
 */

#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast.h"

int semantic_check(ASTProgram *prog);

#endif /* SEMANTIC_H */
