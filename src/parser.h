#ifndef INCLUDE_SRC_PARSER_H_
#define INCLUDE_SRC_PARSER_H_

#include "common.h"
#include "lexer.h"

extern stringView HOME;
extern char COMMAND_BUFFER[COMMAND_BUFFER_MAX];
extern stringView COMMAND_BUFFER_SV;
extern char *COMMAND[1025];
extern stringView COMMAND_ARR_BUFFER[1025];
extern stringViews COMMAND_ARR;

typedef struct {
    bool hadError, panicMode;
    int offset;
    Lexer lexer;
    Token prv, cur;
} Parser;

bool parse(Parser *p, const stringView src);

#endif // INCLUDE_SRC_PARSER_H_
