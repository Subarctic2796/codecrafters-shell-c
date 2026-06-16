#include <linux/limits.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common.h"
#include "pipelines.h"
#include "shellbuiltins.h"

typedef struct {
    pid_t *items;
    size_t cnt, cap;
} Pids;

static Pids PIDS = {0};

void tearDownPipeLine(PipeLine *pipeLine) {
    resetPipeLine(pipeLine);
    PIDS.cnt = 0;
}

void freePipeLine(PipeLine *pipeLine) {
    tearDownPipeLine(pipeLine);
    da_free(*pipeLine);
    da_free(PIDS);
}

extern stringViews COMMAND_ARR;
extern char *COMMAND[1025];
extern char FPATH_BUF[PATH_MAX];

void execPipeLine(const PipeLine pipeLine) {
    stringView fpath = svLit(FPATH_BUF, 0);
    int pfds[2] = {-1, -1};
    int prvFd = -1;

    for (size_t i = 0; i < pipeLine.cnt; i++) {
        bool isLast = i < pipeLine.cnt - 1;
        PipeInfo info = pipeLine.items[i];
        stringView prog = COMMAND_ARR.items[info.offset];
        int type = typeXBuiltin(prog, &fpath);

        if (isLast) pipe(pfds);

        pid_t pid = fork();
        da_append(&PIDS, pid);
        if (pid < 0) {
            perror("fork");
            return;
        }

        if (pid == 0) {
            if (prvFd != -1) dup2(prvFd, STDIN_FILENO);
            if (isLast) dup2(pfds[PIPE_WRITE], STDOUT_FILENO);

            if (pfds[PIPE_READ]) close(pfds[PIPE_READ]);
            if (pfds[PIPE_WRITE]) close(pfds[PIPE_WRITE]);
            if (prvFd != -1) close(prvFd);

            if (type >= 0) {
                BuiltinFn fn = BUILTINS[type].fn;
                stringViews cmd = {COMMAND_ARR.items + info.offset + 1,
                                   info.cnt - 1, COMMAND_ARR.cap};
                fn(cmd);
                _exit(0);
            }

            execvp(fpath.items, COMMAND + info.offset);
            perror("execvp");
            _exit(1);
        }

        if (prvFd != -1) close(prvFd);
        if (isLast) {
            close(pfds[PIPE_WRITE]);
            prvFd = pfds[PIPE_READ];
        }
    }

    for (size_t i = 0; i < PIDS.cnt; i++) {
        waitpid(PIDS.items[i], NULL, 0);
    }
}
