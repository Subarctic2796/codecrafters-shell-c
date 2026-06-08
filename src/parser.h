#ifndef INCLUDE_SRC_PARSER_H_
#define INCLUDE_SRC_PARSER_H_

#include "common.h"
#include "lexer.h"

#define PARSER_SIZE_BYTES 72

typedef struct Parser Parser;

bool parse(Parser *p, const stringView src);
Lexer *getLexer(Parser *p);

#endif // INCLUDE_SRC_PARSER_H_
