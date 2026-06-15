#ifndef INCLUDE_SRC_COMPLETION_H_
#define INCLUDE_SRC_COMPLETION_H_

#include "common.h"

typedef struct {
    string *items;
    size_t cnt, cap;
} UserCompList;

extern UserCompList USER_COMP_LIST;

void setupCompletions(const size_t builtinsLen);
void tearDownCompletions();

#endif // INCLUDE_SRC_COMPLETION_H_
