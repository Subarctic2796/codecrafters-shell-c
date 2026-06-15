#include "lexer.h"
#include "common.h"

static inline bool isAtEnd(const Lexer *l) { return *l->cur == '\0'; }
static inline char advance(Lexer *l) { return *(l->cur++); }
static inline char peek(const Lexer *l) { return *l->cur; }
// static inline char peekNext(const Lexer *l) {
//     return isAtEnd(l) ? '\0' : l->cur[1];
// }

static inline bool match(Lexer *l, char expected) {
    if (isAtEnd(l)) return false;
    if (*l->cur != expected) return false;
    l->cur++;
    return true;
}

static inline Token makeToken(const Lexer *l, TokenType type) {
    switch (type) {
    case TOKEN_DOUBLE_QUOTE:
    case TOKEN_SINGLE_QUOTE:
        return (Token){type, .lexeme = {l->start + 1, (l->cur - l->start) - 2}};
    case TOKEN_VAR_X:
        return (Token){TOKEN_VAR_X,
                       .lexeme = {l->start + 2, (l->cur - l->start) - 3}};
    case TOKEN_VAR:
        return (Token){TOKEN_VAR,
                       .lexeme = {l->start + 1, (l->cur - l->start) - 1}};
    case TOKEN_ESCAPED_CHAR:
        return (Token){TOKEN_IDENT,
                       .lexeme = {l->start + 1, (l->cur - l->start) - 1}};
    case TOKEN_AMPERSAND:
    case TOKEN_PIPE:
    case TOKEN_DOUBLE_REDIRECT:
    case TOKEN_SINGLE_REDIRECT:
    case TOKEN_SPACE:
    case TOKEN_IDENT:
    case TOKEN_EOF:
        return (Token){type, .lexeme = {l->start, l->cur - l->start}};
    case TOKEN_ERROR:
    default:
        UNREACHABLE(
            "should call errorToken if you want to make an error token");
        return (Token){0};
    }
}

static inline Token matchMakeToken(Lexer *l, char expected, TokenType t1,
                                   TokenType t2) {
    return makeToken(l, match(l, expected) ? t1 : t2);
}

static inline Token errorToken(const Lexer *l, stringView msg) {
    UNUSED(l);
    return (Token){TOKEN_ERROR, .lexeme = {msg.items, msg.cnt}};
}

static inline Token makeQuote(Lexer *l) {
    while (peek(l) != '\'' && !isAtEnd(l)) {
        advance(l);
    }
    if (isAtEnd(l)) return errorToken(l, svConst("Unterminated quoting"));
    // closing quote
    advance(l);
    return makeToken(l, TOKEN_SINGLE_QUOTE);
}

static inline Token makeDblQuote(Lexer *l) {
    while (!isAtEnd(l)) {
        char c = peek(l);
        if (c == '"') break;
        if (c == '\\') {
            advance(l);
            switch (peek(l)) {
            case '"':
            case '\\': advance(l); break;
            default:   return errorToken(l, svConst("Invalid escape sequence"));
            }
        } else {
            advance(l);
        }
    }
    if (isAtEnd(l)) return errorToken(l, svConst("Unterminated quoting"));
    advance(l);
    return makeToken(l, TOKEN_DOUBLE_QUOTE);
}

Token scanToken(Lexer *l) {
    l->start = l->cur;

    if (isAtEnd(l)) return makeToken(l, TOKEN_EOF);

    char c = advance(l);
    if (isspace(c)) {
        while (isspace(peek(l)) && !isAtEnd(l)) {
            advance(l);
        }
        return makeToken(l, TOKEN_SPACE);
    }

    if (isdigit(c) && peek(l) == '>') {
        advance(l);
        return matchMakeToken(l, '>', TOKEN_DOUBLE_REDIRECT,
                              TOKEN_SINGLE_REDIRECT);
    }

    switch (c) {
    case '\'': return makeQuote(l);
    case '"':  return makeDblQuote(l);
    case '|':  return makeToken(l, TOKEN_PIPE);
    case '&':  return makeToken(l, TOKEN_AMPERSAND);
    case '\\':
        // add the next character
        advance(l);
        return makeToken(l, TOKEN_ESCAPED_CHAR);
    case '>':
        return matchMakeToken(l, '>', TOKEN_DOUBLE_REDIRECT,
                              TOKEN_SINGLE_REDIRECT);
    case '$': {
        if (peek(l) == '{') {
            advance(l);
            while (peek(l) != '}' && !isAtEnd(l)) {
                advance(l);
            }
            advance(l); // the closing }
            return makeToken(l, TOKEN_VAR_X);
        }

        while (!isspace(peek(l)) && !isAtEnd(l)) {
            advance(l);
        }
        return makeToken(l, TOKEN_VAR);
    }
    default: {
        bool stop = false;
        while (!isAtEnd(l)) {
            char pk = peek(l);
            if (isspace(pk)) break;
            switch (pk) {
            case '$':
            case '"':
            case '\'':
            case '\\': stop = true; break;
            }
            if (stop) break;
            advance(l);
        }
        return makeToken(l, TOKEN_IDENT);
    }
    }
}
