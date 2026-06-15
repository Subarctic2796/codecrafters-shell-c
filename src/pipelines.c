#include <linux/limits.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common.h"
#include "pipelines.h"
#include "shellbuiltins.h"

void setupPipeLine(const PipeLine pipeLine, Pipes *pipes) {
    // UNUSED(pipeLine);
    // UNUSED(pipes);
    // TODO("todo");

    for (size_t i = 0; i < pipeLine.cnt - 1; i++) {
        // get os to setup pipes
        int fd[2] = {-1, -1};
        pipe(fd);

        // add to pipes
        pair pair = {fd[PIPE_READ], fd[PIPE_WRITE]};
        da_append(pipes, pair);
    }
}

void tearDownPipeLine(PipeLine *pipeLine, Pipes *pipes) {
    resetPipeLine(pipeLine);
    resetPipes(pipes);
}

void freePipeLine(PipeLine *pipeLine, Pipes *pipes) {
    tearDownPipeLine(pipeLine, pipes);
    da_free(*pipeLine);
    da_free(*pipes);
}

extern stringViews COMMAND_ARR;
extern char *COMMAND[1025];

void execPipeLine(const PipeLine pipeLine, Pipes *pipes) {
    setupPipeLine(pipeLine, pipes);

    PipeInfo arr1 = pipeLine.items[0];
    PipeInfo arr2 = pipeLine.items[1];
    stringView prog1 = COMMAND_ARR.items[arr1.offset];
    stringView prog2 = COMMAND_ARR.items[arr2.offset];

    static char FPATH_BUF1[PATH_MAX] = {0};
    static char FPATH_BUF2[PATH_MAX] = {0};
    stringView fpath1 = {FPATH_BUF1, 0};
    stringView fpath2 = {FPATH_BUF2, 0};

    typeXBuiltin(prog1, &fpath1);
    typeXBuiltin(prog2, &fpath2);

    pair pair = pipes->items[0];

    pid_t pid1 = fork();
    if (pid1 == 0) {
        // char *cmd = (char *)prog1.items;

        dup2(pair.pipeWrite, STDOUT_FILENO);
        close(pair.pipeRead);
        close(pair.pipeWrite);
        // execvp(fpath1.items, &cmd);
        execvp(fpath1.items, COMMAND + arr1.offset);
    }

    pid_t pid2 = fork();
    if (pid2 == 0) {
        // char *cmd = (char *)prog2.items;

        dup2(pair.pipeRead, STDIN_FILENO);
        close(pair.pipeRead);
        close(pair.pipeWrite);
        // execvp(fpath2.items, &cmd);
        execvp(fpath2.items, COMMAND + arr2.offset);
    }

    close(pair.pipeRead);
    close(pair.pipeWrite);
    waitpid(pid1, NULL, 0);
    waitpid(pid2, NULL, 0);

    // TODO("todo");
}
