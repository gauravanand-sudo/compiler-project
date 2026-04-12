#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "trace.h"

typedef struct {
    char *type;
    char *lexeme;
    int line;
} TraceToken;

typedef struct {
    char *rule;
    char *summary;
    int line;
} TraceParseEvent;

typedef struct {
    char *source_name;
    char *source_code;
    int json_mode;
    int capture_tokens;
    int tokenization_ok;
    int parsing_ok;
    int semantic_ok;
    TraceToken *tokens;
    size_t token_count;
    size_t token_cap;
    TraceParseEvent *parse_events;
    size_t parse_count;
    size_t parse_cap;
    TraceDiagnostic *diagnostics;
    size_t diag_count;
    size_t diag_cap;
} TraceState;

static TraceState g_trace = {0};

static void *xcalloc(size_t count, size_t size)
{
    void *ptr = calloc(count, size);
    if (!ptr) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    return ptr;
}

static void *xrealloc(void *ptr, size_t size)
{
    void *next = realloc(ptr, size);
    if (!next) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    return next;
}

static char *xstrdup(const char *s)
{
    size_t n;
    char *copy;

    if (!s) return NULL;
    n = strlen(s) + 1;
    copy = xcalloc(n, 1);
    memcpy(copy, s, n);
    return copy;
}

static void free_tokens(void)
{
    size_t i;

    for (i = 0; i < g_trace.token_count; i++) {
        free(g_trace.tokens[i].type);
        free(g_trace.tokens[i].lexeme);
    }
    free(g_trace.tokens);
}

static void free_parse_events(void)
{
    size_t i;

    for (i = 0; i < g_trace.parse_count; i++) {
        free(g_trace.parse_events[i].rule);
        free(g_trace.parse_events[i].summary);
    }
    free(g_trace.parse_events);
}

static void free_diagnostics(void)
{
    size_t i;

    for (i = 0; i < g_trace.diag_count; i++) {
        free(g_trace.diagnostics[i].stage);
        free(g_trace.diagnostics[i].severity);
        free(g_trace.diagnostics[i].message);
        free(g_trace.diagnostics[i].block);
    }
    free(g_trace.diagnostics);
}

void trace_reset(void)
{
    free(g_trace.source_name);
    free(g_trace.source_code);
    free_tokens();
    free_parse_events();
    free_diagnostics();
    memset(&g_trace, 0, sizeof g_trace);
}

void trace_enable_json_mode(void)
{
    g_trace.json_mode = 1;
}

int trace_json_mode_enabled(void)
{
    return g_trace.json_mode;
}

void trace_set_source_name(const char *name)
{
    free(g_trace.source_name);
    g_trace.source_name = xstrdup(name);
}

void trace_set_source_code(const char *code)
{
    free(g_trace.source_code);
    g_trace.source_code = xstrdup(code);
}

void trace_set_tokenization_status(int ok)
{
    g_trace.tokenization_ok = ok;
}

void trace_set_token_capture(int enabled)
{
    g_trace.capture_tokens = enabled;
}

void trace_set_parsing_status(int ok)
{
    g_trace.parsing_ok = ok;
}

void trace_set_semantic_status(int ok)
{
    g_trace.semantic_ok = ok;
}

static void ensure_token_cap(void)
{
    if (g_trace.token_count < g_trace.token_cap) return;
    g_trace.token_cap = g_trace.token_cap ? g_trace.token_cap * 2 : 16;
    g_trace.tokens = xrealloc(g_trace.tokens, g_trace.token_cap * sizeof *g_trace.tokens);
}

static void ensure_parse_cap(void)
{
    if (g_trace.parse_count < g_trace.parse_cap) return;
    g_trace.parse_cap = g_trace.parse_cap ? g_trace.parse_cap * 2 : 16;
    g_trace.parse_events = xrealloc(g_trace.parse_events,
                                    g_trace.parse_cap * sizeof *g_trace.parse_events);
}

static void ensure_diag_cap(void)
{
    if (g_trace.diag_count < g_trace.diag_cap) return;
    g_trace.diag_cap = g_trace.diag_cap ? g_trace.diag_cap * 2 : 16;
    g_trace.diagnostics = xrealloc(g_trace.diagnostics,
                                   g_trace.diag_cap * sizeof *g_trace.diagnostics);
}

void trace_add_token(const char *type, const char *lexeme, int line)
{
    TraceToken *token;

    if (!g_trace.json_mode || !g_trace.capture_tokens) return;

    ensure_token_cap();
    token = &g_trace.tokens[g_trace.token_count++];
    token->type = xstrdup(type);
    token->lexeme = xstrdup(lexeme);
    token->line = line;
}

void trace_add_parse_event(const char *rule, const char *summary, int line)
{
    TraceParseEvent *event;

    if (!g_trace.json_mode) return;

    ensure_parse_cap();
    event = &g_trace.parse_events[g_trace.parse_count++];
    event->rule = xstrdup(rule);
    event->summary = xstrdup(summary);
    event->line = line;
}

void trace_add_diagnostic(const char *stage,
                          const char *severity,
                          int line,
                          const char *block,
                          const char *message)
{
    TraceDiagnostic *diag;

    if (!g_trace.json_mode) return;

    ensure_diag_cap();
    diag = &g_trace.diagnostics[g_trace.diag_count++];
    diag->stage = xstrdup(stage);
    diag->severity = xstrdup(severity);
    diag->message = xstrdup(message);
    diag->block = xstrdup(block);
    diag->line = line;
}

void trace_record_lexical_error(int line, const char *lexeme)
{
    char message[256];

    if (g_trace.json_mode && !g_trace.capture_tokens) {
        g_trace.parsing_ok = 0;
        return;
    }

    snprintf(message, sizeof message,
             "Unexpected character '%s' during tokenization", lexeme);
    trace_add_diagnostic("tokenization", "error", line, NULL, message);
    g_trace.tokenization_ok = 0;
}

void trace_record_syntax_error(int line, const char *message)
{
    trace_add_diagnostic("parsing", "error", line, NULL, message);
    g_trace.parsing_ok = 0;
}

static void print_json_string(const char *s)
{
    const unsigned char *p = (const unsigned char *)(s ? s : "");

    putchar('"');
    while (*p) {
        switch (*p) {
            case '\\': fputs("\\\\", stdout); break;
            case '"':  fputs("\\\"", stdout); break;
            case '\n': fputs("\\n", stdout); break;
            case '\r': fputs("\\r", stdout); break;
            case '\t': fputs("\\t", stdout); break;
            default:
                if (*p < 0x20) {
                    printf("\\u%04x", *p);
                } else {
                    putchar(*p);
                }
        }
        p++;
    }
    putchar('"');
}

static const char *prop_kind_name(PropertyKind kind)
{
    switch (kind) {
        case PROP_BASE: return "base";
        case PROP_SIZE: return "size";
        case PROP_TYPE: return "type";
        case PROP_ALIAS: return "alias";
    }
    return "unknown";
}

static void print_ast_json(const ASTProgram *prog)
{
    const MemoryBlock *block;
    int first_block = 1;

    if (!prog) {
        fputs("null", stdout);
        return;
    }

    fputs("{\"type\":\"program\",\"blocks\":[", stdout);
    for (block = prog->blocks; block; block = block->next) {
        const Property *prop;
        int first_prop = 1;

        if (!first_block) putchar(',');
        first_block = 0;

        fputs("{\"type\":\"memory\",\"name\":", stdout);
        print_json_string(block->name);
        printf(",\"line\":%d,\"properties\":[", block->line);

        for (prop = block->props; prop; prop = prop->next) {
            if (!first_prop) putchar(',');
            first_prop = 0;

            fputs("{\"kind\":", stdout);
            print_json_string(prop_kind_name(prop->kind));
            printf(",\"line\":%d,\"valueType\":", prop->line);
            print_json_string(prop->is_string ? "string" : "number");
            fputs(",\"value\":", stdout);
            if (prop->is_string) {
                print_json_string(prop->value.str_val);
            } else {
                printf("%lld", prop->value.int_val);
            }
            putchar('}');
        }

        fputs("]}", stdout);
    }
    fputs("]}", stdout);
}

void trace_print_json(const ASTProgram *prog)
{
    size_t i;

    fputs("{\"sourceName\":", stdout);
    print_json_string(g_trace.source_name ? g_trace.source_name : "input.mdl");
    fputs(",\"sourceCode\":", stdout);
    print_json_string(g_trace.source_code ? g_trace.source_code : "");

    printf(",\"status\":{\"tokenization\":%s,\"parsing\":%s,\"semantic\":%s}",
           g_trace.tokenization_ok ? "true" : "false",
           g_trace.parsing_ok ? "true" : "false",
           g_trace.semantic_ok ? "true" : "false");

    fputs(",\"tokens\":[", stdout);
    for (i = 0; i < g_trace.token_count; i++) {
        if (i) putchar(',');
        fputs("{\"type\":", stdout);
        print_json_string(g_trace.tokens[i].type);
        fputs(",\"lexeme\":", stdout);
        print_json_string(g_trace.tokens[i].lexeme);
        printf(",\"line\":%d}", g_trace.tokens[i].line);
    }
    putchar(']');

    fputs(",\"parseEvents\":[", stdout);
    for (i = 0; i < g_trace.parse_count; i++) {
        if (i) putchar(',');
        fputs("{\"rule\":", stdout);
        print_json_string(g_trace.parse_events[i].rule);
        fputs(",\"summary\":", stdout);
        print_json_string(g_trace.parse_events[i].summary);
        printf(",\"line\":%d}", g_trace.parse_events[i].line);
    }
    putchar(']');

    fputs(",\"ast\":", stdout);
    print_ast_json(prog);

    fputs(",\"diagnostics\":[", stdout);
    for (i = 0; i < g_trace.diag_count; i++) {
        if (i) putchar(',');
        fputs("{\"stage\":", stdout);
        print_json_string(g_trace.diagnostics[i].stage);
        fputs(",\"severity\":", stdout);
        print_json_string(g_trace.diagnostics[i].severity);
        fputs(",\"message\":", stdout);
        print_json_string(g_trace.diagnostics[i].message);
        fputs(",\"block\":", stdout);
        if (g_trace.diagnostics[i].block) {
            print_json_string(g_trace.diagnostics[i].block);
        } else {
            fputs("null", stdout);
        }
        printf(",\"line\":%d}", g_trace.diagnostics[i].line);
    }
    putchar(']');

    fputs("}\n", stdout);
}
