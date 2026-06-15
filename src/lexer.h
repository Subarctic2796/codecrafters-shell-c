#ifndef INCLUDE_SRC_LEXER_H_
#define INCLUDE_SRC_LEXER_H_

#include "common.h"

typedef enum {
    TOKEN_ERROR,
    TOKEN_AMPERSAND,
    TOKEN_PIPE,
    TOKEN_SPACE,
    TOKEN_IDENT,
    TOKEN_VAR,
    TOKEN_VAR_X,
    TOKEN_SINGLE_REDIRECT,
    TOKEN_DOUBLE_REDIRECT,
    TOKEN_SINGLE_QUOTE,
    TOKEN_DOUBLE_QUOTE,
    TOKEN_ESCAPED_CHAR,
    TOKEN_EOF,
} TokenType;

static inline const char *TokenTypeString(const TokenType t) {
    static const char *strings[] = {
        "TOKEN_ERROR",        "TOKEN_AMPERSAND",       "TOKEN_PIPE",
        "TOKEN_SPACE",        "TOKEN_IDENT",           "TOKEN_VAR",
        "TOKEN_VAR_X",        "TOKEN_SINGLE_REDIRECT", "TOKEN_DOUBLE_REDIRECT",
        "TOKEN_SINGLE_QUOTE", "TOKEN_DOUBLE_QUOTE",    "TOKEN_ESCAPED_CHAR",
        "TOKEN_EOF",
    };
    return strings[t];
}

typedef struct {
    TokenType type;
    union {
        struct {
            const char *items;
            size_t cnt;
        };
        stringView lexeme;
    };
} Token;

static inline void printToken(const Token t) {
    printf("%s '%.*s'", TokenTypeString(t.type), (int)t.cnt, t.items);
}

typedef struct {
    const char *start;
    const char *cur;
} Lexer;

static inline void initLexer(Lexer *l, const stringView src) {
    l->start = src.items;
    l->cur = src.items;
}

Token scanToken(Lexer *l);

#endif // INCLUDE_SRC_LEXER_H_
