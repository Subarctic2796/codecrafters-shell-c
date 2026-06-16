#ifndef INCLUDE_SRC_PIPELINES_H_
#define INCLUDE_SRC_PIPELINES_H_

#include "common.h"

#define PIPE_READ  0
#define PIPE_WRITE 1

typedef struct {
    size_t offset, cnt;
} PipeInfo;

typedef struct {
    PipeInfo *items;
    size_t cnt, cap;
} PipeLine;

extern PipeLine PIPE_LINE;

static inline void resetPipeLine(PipeLine *pipeLine) { pipeLine->cnt = 0; }
void tearDownPipeLine(PipeLine *pipeLine);
void freePipeLine(PipeLine *pipeLine);
void execPipeLine(const PipeLine pipeLine);

#endif // INCLUDE_SRC_PIPELINES_H_
