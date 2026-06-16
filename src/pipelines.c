#include <linux/limits.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common.h"
#include "pipelines.h"
#include "shellbuiltins.h"

void tearDownPipeLine(PipeLine *pipeLine) { resetPipeLine(pipeLine); }

void freePipeLine(PipeLine *pipeLine) {
    tearDownPipeLine(pipeLine);
    da_free(*pipeLine);
}

extern stringViews COMMAND_ARR;
extern char *COMMAND[1025];

void execPipeLine(const PipeLine pipeLine) {
    static char FPATH_BUF[PATH_MAX] = {0};
    stringView fpath = {FPATH_BUF, 0};
    int pfds[2] = {-1, -1};
    int prvFd = -1;

    for (size_t i = 0; i < pipeLine.cnt; i++) {
        if (i < pipeLine.cnt - 1) pipe(pfds);

        PipeInfo info = pipeLine.items[i];
        stringView prog = COMMAND_ARR.items[info.offset];
        int type = typeXBuiltin(prog, &fpath);

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return;
        }

        if (pid == 0) {
            if (prvFd != -1) dup2(prvFd, STDIN_FILENO);
            if (i < pipeLine.cnt - 1) dup2(pfds[PIPE_WRITE], STDOUT_FILENO);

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
            // execvp(fpath.items, COMMAND + info.offset);
            // perror("execvp");
            // _exit(1);
        }

        if (prvFd != -1) close(prvFd);
        if (i < pipeLine.cnt - 1) {
            close(pfds[PIPE_WRITE]);
            prvFd = pfds[PIPE_READ];
        }
    }

    for (size_t i = 0; i < pipeLine.cnt; i++) {
        wait(NULL);
    }
}
