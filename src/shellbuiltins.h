#ifndef INCLUDE_SRC_BUILTINS_H_
#define INCLUDE_SRC_BUILTINS_H_

#include <unistd.h>

#include "common.h"

typedef enum {
    JS_NONE,
    JS_RUNNING,
    JS_DONE,
} JobStatus;

static inline const char *JobStatusString(const JobStatus js) {
    static const char *strings[] = {
        [JS_NONE] = "NONE",
        [JS_RUNNING] = "Running",
        [JS_DONE] = "Done",
    };
    return strings[js];
}

typedef struct {
    JobStatus status;
    int number;
    pid_t pid;
    string name;
} Job;

typedef struct {
    Job *items;
    size_t cnt, cap;
} Jobs;

typedef int (*BuiltinFn)(const stringViews cmd);

typedef struct {
    stringView name;
    BuiltinFn fn;
} Builtin;

typedef struct {
    string path; // path to the completion
    string name; // name of the command
} UserCompletion;

typedef struct {
    UserCompletion *items;
    size_t cnt, cap;
} UserCompletions;

int typeXBuiltin(const stringView arg, stringView *fpath);

extern const Builtin BUILTINS[];
extern const size_t BUILTINS_CNT;
extern UserCompletions USER_COMPLETIONS;
extern Jobs JOBS;

#endif // INCLUDE_SRC_BUILTINS_H_
