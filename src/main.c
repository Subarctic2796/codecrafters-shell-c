#include <stdio.h>

#include <fcntl.h>
#include <linux/limits.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common.h"
#include "completion.h"
#include "maps.h"
#include "parser.h"
#include "pipelines.h"
#include "redirects.h"
#include "shellbuiltins.h"

#ifdef DEBUG
#include "lexer.h"
#endif /* ifdef DEBUG */

// THE EVERYTHING GLOBALS
// env vars
stringView HOME = {0};
stringView PATH = {0};
stringViews PATH_ARR = {0};
stringView HISTFILE = {0};
StrStrMap ENV = {0};

// THE COMMAND GLOBALS
// the cmd string
char COMMAND_BUFFER[COMMAND_BUFFER_MAX] = {0};
stringView COMMAND_BUFFER_SV = {COMMAND_BUFFER, 0};
// the cmd
char *COMMAND[1025] = {0};
stringView COMMAND_ARR_BUFFER[1025] = {0};
stringViews COMMAND_ARR = {COMMAND_ARR_BUFFER, 0, 1025};

PipeLine PIPE_LINE = {0};

// redirects
Redirects REDIRECTS = {false, false, -1, -1, {0}, {0}};

// jobs
bool COMMAND_IN_BKG = false;

// stop
bool STOP = false;

// fpath
char FPATH_BUF[PATH_MAX] = {0};

#ifdef DEBUG
static inline void debugTokens(Parser *p, const stringView s, bool show) {
    if (!show) return;
    Lexer *lex = getLexer(p);
    initLexer(lex, s);
    for (Token t = scanToken(lex); t.type != TOKEN_EOF; t = scanToken(lex)) {
        printToken(t);
        putchar('\n');
    }
}

static inline void printCOMMAND(bool show) {
    if (!show) return;
    for (size_t i = 0; i < COMMAND_BUFFER_SV.cnt; i++) {
        char ci = COMMAND_BUFFER_SV.items[i];
        char c = ci;
        switch (ci) {
        case '\0': c = '#'; break;
        case '\1': c = '|'; break;
        }
        putchar(c);
    }
    putchar('\n');
}

static inline void printCmdArr(const stringViews cmdArr, bool show) {
    if (!show) return;
    for (size_t i = 0; i < cmdArr.cnt - 1 && i < 1025; i++) {
        stringView s = cmdArr.items[i];
        printf("%04zu [%03zu %s]\n", i, s.cnt, s.items);
    }
}

static inline void printPipeLine(bool show) {
    if (!show) return;
    for (size_t i = 0; i < PIPE_LINE.cnt; i++) {
        printf("==== pl: %04zu ====\n", i);
        PipeInfo info = PIPE_LINE.items[i];
        printf("offset: %zu  len: %zu\n", info.offset, info.cnt);
        for (size_t j = info.offset; j < info.offset + info.cnt && i < 1025;
             j++) {
            stringView s = COMMAND_ARR.items[j];
            printf("%04zu [%03zu %s]\n", j, s.cnt, s.items);
        }
    }
}
#endif /* ifdef DEBUG */

static inline void reapJobs() {
    for (size_t i = 0; i < JOBS.cnt; i++) {
        Job *job = &JOBS.items[i];

        // check if done
        int status;
        pid_t result = waitpid(job->pid, &status, WNOHANG);
        switch (result) {
        case -1: break;
        case 0:  break;
        default: {
            if (WIFEXITED(status) || WIFSIGNALED(status)) job->status = JS_DONE;
        } break;
        }

        if (job->status != JS_DONE) continue;

        // display
        char kind = ' ';
        if (i == JOBS.cnt - 2) {
            kind = '-';
        } else if (i == JOBS.cnt - 1) {
            kind = '+';
        }
        const char *amp = job->status == JS_RUNNING ? " &" : "";
        printf("[%d]%c  %-24s%s%s\n", job->number, kind,
               JobStatusString(job->status), job->name.items, amp);
    }

    // update jobs arr
    size_t cnt = JOBS.cnt;
    for (size_t i = 0; i < cnt; i++) {
        if (JOBS.items[i].status == JS_DONE) {
            free_string(JOBS.items[i].name);
            da_remove_unordered(&JOBS, i);
        }
    }
}

static inline void createJob(const pid_t pid) {
    stringBuilder sb = {0};
    for (size_t i = 0; i < COMMAND_ARR.cnt - 1; i++) {
        stringView part = COMMAND_ARR.items[i];
        sbAppendf(&sb, "%.*s", (int)part.cnt, part.items);
        if (i != COMMAND_ARR.cnt - 1) da_append(&sb, ' ');
    }
    stringView tmp = svTrim(svLit(sb.items, sb.cnt));
    sb.cnt = tmp.cnt;
    da_append(&sb, '\0');

    Job job = {JS_RUNNING, JOBS.cnt + 1, pid, svLit(sb.items, sb.cnt - 1)};
    da_append(&JOBS, job);
}

static void execCmd() {
    stringViews cmd = COMMAND_ARR;
    stringView fpath = svLit(FPATH_BUF, 0);
    int type = typeXBuiltin(cmd.items[0], &fpath);

    switch (type) {
    case -2:
        // TODO: `$ ./script`
        // does not work as typeXBuiltin does not look for exe's in
        // the current dir so it will return -2 which is technically wrong
        printf("%.*s: command not found\n", (int)cmd.items[0].cnt,
               cmd.items[0].items);
        break;
    case -1: {
        setupRedirects(&REDIRECTS);
        if (PIPE_LINE.cnt != 0) {
            execPipeLine(PIPE_LINE);
            break;
        }

        pid_t pid = fork();
        if (COMMAND_IN_BKG) createJob(pid);

        switch (pid) {
        case -1: perror("fork"); exit(EXIT_FAILURE);
        case 0:  { // child
            execvp(fpath.items, COMMAND);
        } break;
        default: { // parent
            if (!COMMAND_IN_BKG) {
                waitpid(pid, NULL, 0);
            } else {
                printf("[%zu] %d\n", JOBS.cnt, JOBS.items[JOBS.cnt - 1].pid);
            }
        } break;
        }
    } break;
    default: {
        setupRedirects(&REDIRECTS);
        if (PIPE_LINE.cnt != 0) {
            execPipeLine(PIPE_LINE);
            break;
        }

        BuiltinFn fn = BUILTINS[type].fn;
        fn((stringViews){cmd.items + 1, cmd.cnt - 2, cmd.cap});
    } break;
    }
    tearDownRedirects(&REDIRECTS);
    tearDownPipeLine(&PIPE_LINE);
}

static inline bool expandCmd(Parser *p, const stringView s) {
#ifdef DEBUG
    debugTokens(p, s, !true);
#endif // DEBUG

    // parse command line
    bool result = parse(p, s);

#ifdef DEBUG
    printCOMMAND(true);
    printCmdArr(COMMAND_ARR, true);
    printRedirects(REDIRECTS);
    printPipeLine(true);
#endif // DEBUG

    return result;
}

static inline stringView makeCmdSv(char *input) {
    int len = strnlen(input, 1024);
    if (len == 0) return (stringView){0};
    stringView ret = svTrim(svLit(input, len));
    ((char *)ret.items + ret.cnt)[0] = '\0';
    return ret;
}

static void setupEnvVars() {
    HOME = svFromCstrN(getenv("HOME"), PATH_MAX);
    PATH = svFromCstrN(getenv("PATH"), PATH_MAX);
    PATH_ARR = svSplitChar(PATH, ':');
    const char *histfile = getenv("HISTFILE");
    if (histfile != NULL) {
        HISTFILE = svFromCstrN(histfile, PATH_MAX);
    }
}

static inline void setupShell(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);

    // Flush after every printf
    setbuf(stdout, NULL);

    // setup env vars
    setupEnvVars();

    // reset redirects
    resetRedirects(&REDIRECTS);

    // setup completions
    setupCompletions(BUILTINS_CNT);

    // setup history
    read_history(HISTFILE.items);
}

static inline void tearDownShell(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);

    da_free(PATH_ARR);
    freeRedirects(&REDIRECTS);
    freeStrStrMap(&ENV);

    tearDownCompletions();

    for (size_t i = 0; i < JOBS.cnt; i++) {
        free_string(JOBS.items[i].name);
    }
    da_free(JOBS);

    freePipeLine(&PIPE_LINE);

    write_history(HISTFILE.items);
}

static inline char *readInput(char *input) {
    // clear custom completions
    for (size_t i = 0; i < USER_COMP_LIST.cnt; i++) {
        string comp = USER_COMP_LIST.items[i];
        free_string(comp);
    }
    USER_COMP_LIST.cnt = 0;

    // read input
    if (input != NULL) {
        free(input);
        input = NULL;
    }

    reapJobs();
    input = readline("$ ");
    if (input == NULL) return NULL;
    return input;
}

int main(int argc, char *argv[]) {
    setupShell(argc, argv);

    uint8_t PARSER_BUF[PARSER_SIZE_BYTES] = {0};
    Parser *PARSER = (Parser *)PARSER_BUF;
    char *input = NULL;
    for (;;) {
        input = readInput(input);
        if (input == NULL) break;

        stringView CMD_SV = makeCmdSv(input);
        if (CMD_SV.cnt == 0) continue;
        if (!expandCmd(PARSER, CMD_SV)) continue;

        add_history(CMD_SV.items);
        execCmd();
        if (STOP) break;
    }

    tearDownShell(argc, argv);

    return EXIT_SUCCESS;
}
