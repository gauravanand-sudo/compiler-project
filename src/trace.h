#ifndef TRACE_H
#define TRACE_H

#include "ast.h"

typedef struct {
    char *stage;
    char *severity;
    char *message;
    char *block;
    int line;
} TraceDiagnostic;

void trace_reset(void);
void trace_enable_json_mode(void);
int trace_json_mode_enabled(void);

void trace_set_source_name(const char *name);
void trace_set_source_code(const char *code);

void trace_set_tokenization_status(int ok);
void trace_set_parsing_status(int ok);
void trace_set_semantic_status(int ok);
void trace_set_token_capture(int enabled);

void trace_add_token(const char *type, const char *lexeme, int line);
void trace_add_parse_event(const char *rule, const char *summary, int line);
void trace_add_diagnostic(const char *stage,
                          const char *severity,
                          int line,
                          const char *block,
                          const char *message);

void trace_record_lexical_error(int line, const char *lexeme);
void trace_record_syntax_error(int line, const char *message);

void trace_print_json(const ASTProgram *prog);

#endif
