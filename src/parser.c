#include "parser.h"
#include "common.h"
#include "lexer.h"

static void errorAt(Parser *p, Token tok, const char *msg) {
    if (p->panicMode) return;
    p->panicMode = true;
    switch (tok.type) {
    case TOKEN_EOF:   fprintf(stderr, "Error at end: %s\n", msg); break;
    case TOKEN_ERROR: fprintf(stderr, "Error: %s\n", msg); break;
    case TOKEN_SPACE:
    case TOKEN_IDENT:
    case TOKEN_SINGLE_QUOTE:
    default:
        fprintf(stderr, "Error at '%.*s': %s\n", (int)tok.cnt, tok.items, msg);
        break;
    }
    p->hadError = true;
}

// static inline void error(Parser *p, const char *msg) {
//     errorAt(p, p->prv, msg);
// }

static inline void errorAtCur(Parser *p, const char *msg) {
    errorAt(p, p->cur, msg);
}

static void advance(Parser *p) {
    p->prv = p->cur;
    for (;;) {
        p->cur = scanToken(&p->lexer);
        if (p->cur.type != TOKEN_ERROR) break;
        errorAtCur(p, p->cur.items);
    }
}

// static void consume(Parser *p, TokenType t, const char *msg) {
//     if (p->cur.type == t) {
//         advance(p);
//         return;
//     }
//     errorAtCur(p, msg);
// }

static inline bool check(Parser *p, TokenType t) { return p->cur.type == t; }

static bool match(Parser *p, TokenType t) {
    if (!check(p, t)) return false;
    advance(p);
    return true;
}

// returns len added
static inline int emitString(Parser *p, const stringView s) {
    snprintf(COMMAND_BUFFER + p->offset, s.cnt + 1, "%s", s.items);
    return s.cnt;
}

// returns len added
static inline int emitToken(Parser *p, Token tok) {
    snprintf(COMMAND_BUFFER + p->offset, tok.cnt + 1, "%.*s", (int)tok.cnt,
             tok.items);
    return tok.cnt;
}

// command : echo 'shell     example' 'script''world' test''hello
// Expected: shell     example scriptworld testhello
// Received: shell     example scriptworld tes

bool parse(Parser *p, const stringView src) {
    COMMAND_BUFFER_SV.cnt = 0;
    COMMAND_ARR.cnt = 0;
    memset(COMMAND, 0, sizeof(COMMAND));
    memset(COMMAND_BUFFER, 0, sizeof(COMMAND_BUFFER));
    memset(p, 0, sizeof(*p));

    initLexer(&p->lexer, src);

    advance(p);
    bool ignoredSingleQuote = false;
    while (!match(p, TOKEN_EOF)) {
        if (match(p, TOKEN_SPACE)) {
            COMMAND_BUFFER[p->offset++] = '\0';
            COMMAND_BUFFER_SV.cnt++;
            ignoredSingleQuote = false;
        } else if (match(p, TOKEN_IDENT)) {
            Token ident = p->prv;
            int n = 0;
            if (stringsEqual(ident.lexeme, svConst("~"))) {
                n = emitString(p, HOME);
            } else {
                n = emitToken(p, ident);
            }

            if (ignoredSingleQuote) {
                COMMAND_ARR.items[COMMAND_ARR.cnt - 1].cnt += n;
                ignoredSingleQuote = false;
            } else {
                da_append(&COMMAND_ARR, svLit(COMMAND_BUFFER + p->offset, n));
            }
            p->offset += n;
            COMMAND_BUFFER_SV.cnt += n;
        } else if (match(p, TOKEN_SINGLE_QUOTE)) {
            Token quoted = p->prv;
            if (quoted.cnt == 0) {
                ignoredSingleQuote = true;
                continue;
            }

            const char *start = COMMAND_BUFFER + p->offset;
            int n = emitToken(p, quoted);
            p->offset += n;

            while (check(p, TOKEN_SINGLE_QUOTE) && !check(p, TOKEN_EOF)) {
                advance(p);
                int tn = emitToken(p, p->prv);
                p->offset += tn;
                n += tn;
            }

            da_append(&COMMAND_ARR, svLit(start, n));
            COMMAND_BUFFER_SV.cnt += n;
        }
    }
    COMMAND_BUFFER[COMMAND_BUFFER_SV.cnt++] = '\0';

    da_append(&COMMAND_ARR, ((stringView){0}));

    // TODO: add the pointers while building the command line
    for (size_t i = 0; i < COMMAND_ARR.cnt; i++) {
        COMMAND[i] = (char *)COMMAND_ARR.items[i].items;
    }
    return !p->hadError;
}
