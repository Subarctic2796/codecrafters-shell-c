#ifndef INCLUDE_SRC_PIPELINES_H_
#define INCLUDE_SRC_PIPELINES_H_

#include <unistd.h>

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

typedef struct {
    int pipeRead, pipeWrite;
} pair;

typedef struct {
    pair *items;
    size_t cnt, cap;
} Pipes;

extern PipeLine PIPE_LINE;
extern Pipes PIPES;

static inline void resetPipeLine(PipeLine *pipeLine) { pipeLine->cnt = 0; }
void tearDownPipeLine(PipeLine *pipeLine);
void freePipeLine(PipeLine *pipeLine);
void execPipeLine(const PipeLine pipeLine);

#endif // INCLUDE_SRC_PIPELINES_H_
