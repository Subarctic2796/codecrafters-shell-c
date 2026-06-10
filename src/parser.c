#include <stdarg.h>

#include "common.h"
#include "lexer.h"
#include "parser.h"
#include "redirects.h"

extern stringView HOME;
extern char COMMAND_BUFFER[COMMAND_BUFFER_MAX];
extern stringView COMMAND_BUFFER_SV;
extern char *COMMAND[1025];
extern stringView COMMAND_ARR_BUFFER[1025];
extern stringViews COMMAND_ARR;
extern Redirects REDIRECTS;
extern bool COMMAND_IN_BKG;

typedef struct Parser {
    bool hadError, panicMode;
    int offset;
    Lexer lexer;
    Token prv, cur;
} Parser;

static_assert(PARSER_SIZE_BYTES == sizeof(Parser), "Parse changed size");

Lexer *getLexer(Parser *p) { return &p->lexer; }

static void errorAt(Parser *p, Token tok, const char *msg) {
    if (p->panicMode) return;
    p->panicMode = true;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wswitch-enum"
    switch (tok.type) {
    case TOKEN_EOF:   fprintf(stderr, "Error at end: %s\n", msg); break;
    case TOKEN_ERROR: fprintf(stderr, "Error: %s\n", msg); break;
    default:
        fprintf(stderr, "Error at '%.*s': %s\n", (int)tok.cnt, tok.items, msg);
        break;
    }
#pragma GCC diagnostic pop

    p->hadError = true;
}

static inline void error(Parser *p, const char *msg) {
    errorAt(p, p->prv, msg);
}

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

static inline bool checkAny(Parser *p, int n, ...) {
    va_list ap;
    va_start(ap, n);
    bool found = false;
    for (int i = 0; i < n; i++) {
        TokenType t = va_arg(ap, TokenType);
        if (p->cur.type == t) {
            found = true;
            break;
        }
    }
    va_end(ap);
    return found;
}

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

// if buf is NULL only returns length, doesn't write to buf
// returns lenght of the unescaped string
static inline int unescapeString(const stringView s, char *buf) {
    int n = 0;
    for (size_t i = 0; i < s.cnt;) {
        if (s.items[i] == '\\') i++;
        if (buf != NULL) buf[n] = s.items[i];
        i++;
        n++;
    }
    return n;
}

// returns len added
static inline int emitToken(Parser *p, Token tok) {
    if (tok.type != TOKEN_DOUBLE_QUOTE) {
        snprintf(COMMAND_BUFFER + p->offset, tok.cnt + 1, "%.*s", (int)tok.cnt,
                 tok.items);
        return tok.cnt;
    }
    return unescapeString(tok.lexeme, COMMAND_BUFFER + p->offset);
}

static inline void addCommand(const Parser *p, const stringView cmd) {
    UNUSED(p);
    da_append(&COMMAND_ARR, cmd);
    COMMAND[COMMAND_ARR.cnt - 1] = (char *)cmd.items;
}

// do double or single quote
// returns true if need to ignore quoting
static bool parseQuoting(Parser *p, TokenType type) {
    Token quoted = p->prv;
    if (quoted.cnt == 0) return true;

    const char *start = COMMAND_BUFFER + p->offset;
    int n = emitToken(p, quoted);
    p->offset += n;

    while (check(p, type) && !check(p, TOKEN_EOF)) {
        advance(p);
        int tn = emitToken(p, p->prv);
        p->offset += tn;
        n += tn;
    }

    addCommand(p, svLit(start, n));
    COMMAND_BUFFER_SV.cnt += n;
    return false;
}

static inline void resetParser(Parser *p, const stringView src) {
    *p = (Parser){0};
    initLexer(&p->lexer, src);
}

bool parse(Parser *p, const stringView src) {
    // reset stuff
    COMMAND_IN_BKG = false;
    COMMAND_BUFFER_SV.cnt = 0;
    COMMAND_ARR.cnt = 0;
    memset(COMMAND, 0, sizeof(COMMAND));
    memset(COMMAND_BUFFER, 0, sizeof(COMMAND_BUFFER));
    resetRedirects(&REDIRECTS);
    resetParser(p, src);

    advance(p);
    bool ignoredQuote = false;
    while (!match(p, TOKEN_EOF)) {
        if (match(p, TOKEN_SPACE)) {
            if (!checkAny(p, 3, TOKEN_DOUBLE_REDIRECT, TOKEN_SINGLE_REDIRECT,
                          TOKEN_AMPERSAND)) {
                COMMAND_BUFFER[p->offset++] = '\0';
                COMMAND_BUFFER_SV.cnt++;
            }
            ignoredQuote = false;
        } else if (match(p, TOKEN_IDENT)) {
            Token ident = p->prv;
            int n = 0;
            const char *start = COMMAND_BUFFER + p->offset;
            if (stringsEqual(ident.lexeme, svConst("~"))) {
                n = emitString(p, HOME);
            } else {
                n = emitToken(p, ident);
            }

            p->offset += n;

            while (check(p, TOKEN_IDENT) && !check(p, TOKEN_EOF)) {
                advance(p);
                int tn = emitToken(p, p->prv);
                p->offset += tn;
                n += tn;
            }

            if (checkAny(p, 2, TOKEN_SINGLE_QUOTE, TOKEN_DOUBLE_QUOTE) &&
                p->cur.cnt != 0) {
                advance(p);
                int tn = emitToken(p, p->prv);
                p->offset += tn;
                n += tn;
            }

            if (ignoredQuote) {
                COMMAND_ARR.items[COMMAND_ARR.cnt - 1].cnt += n;
                ignoredQuote = false;
            } else {
                addCommand(p, svLit(start, n));
            }
            COMMAND_BUFFER_SV.cnt += n;
        } else if (match(p, TOKEN_DOUBLE_QUOTE)) {
            ignoredQuote = parseQuoting(p, TOKEN_DOUBLE_QUOTE);
        } else if (match(p, TOKEN_SINGLE_QUOTE)) {
            ignoredQuote = parseQuoting(p, TOKEN_SINGLE_QUOTE);
        } else if (match(p, TOKEN_DOUBLE_REDIRECT)) {
            Token redirect = p->prv;
            bool isStdout = stringsEqual(redirect.lexeme, svConst(">>")) ||
                            stringsEqual(redirect.lexeme, svConst("1>>"));

            if (check(p, TOKEN_EOF)) {
                error(p, "expected file name after redirect");
            }
            match(p, TOKEN_SPACE);

            advance(p);
            Token file = p->prv;

            size_t len = unescapeString(file.lexeme, NULL);
            if (isStdout) {
                REDIRECTS.stdoutAppend = true;
                da_reserve(&REDIRECTS.stdoutFile, len + 1);
                unescapeString(file.lexeme, REDIRECTS.stdoutFile.items);
                REDIRECTS.stdoutFile.cnt = len;
                da_append(&REDIRECTS.stdoutFile, '\0');
            } else {
                REDIRECTS.stderrAppend = true;
                da_reserve(&REDIRECTS.stderrFile, len + 1);
                unescapeString(file.lexeme, REDIRECTS.stderrFile.items);
                REDIRECTS.stderrFile.cnt = len;
                da_append(&REDIRECTS.stderrFile, '\0');
            }
        } else if (match(p, TOKEN_SINGLE_REDIRECT)) {
            Token redirect = p->prv;
            bool isStdout = stringsEqual(redirect.lexeme, svConst(">")) ||
                            stringsEqual(redirect.lexeme, svConst("1>"));

            if (check(p, TOKEN_EOF)) {
                error(p, "expected file name after redirect");
                return !p->hadError;
            }
            match(p, TOKEN_SPACE);

            advance(p);
            Token file = p->prv;

            size_t len = unescapeString(file.lexeme, NULL);
            if (isStdout) {
                da_reserve(&REDIRECTS.stdoutFile, len + 1);
                unescapeString(file.lexeme, REDIRECTS.stdoutFile.items);
                REDIRECTS.stdoutFile.cnt = len;
                da_append(&REDIRECTS.stdoutFile, '\0');
            } else {
                da_reserve(&REDIRECTS.stderrFile, len + 1);
                unescapeString(file.lexeme, REDIRECTS.stderrFile.items);
                REDIRECTS.stderrFile.cnt = len;
                da_append(&REDIRECTS.stderrFile, '\0');
            }
        } else if (match(p, TOKEN_AMPERSAND)) {
            COMMAND_IN_BKG = true;
        } else {
            TODO(TokenTypeString(p->cur.type));
        }
    }
    COMMAND_BUFFER[COMMAND_BUFFER_SV.cnt++] = '\0';

    COMMAND_ARR.cnt = 0;
    for (size_t i = 0; i < COMMAND_BUFFER_SV.cnt;) {
        int len = strnlen(COMMAND_BUFFER + i, 1024);
        addCommand(p, svLit(COMMAND_BUFFER + i, len));
        i += len + 1;
    }
    addCommand(p, (stringView){0});

    return !p->hadError;
}
