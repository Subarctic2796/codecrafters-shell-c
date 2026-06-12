#include <stdio.h>

#include <fcntl.h>
#include <linux/limits.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common.h"
#include "completion.h"
#include "parser.h"
#include "redirects.h"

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

#ifdef DEBUG
#include "lexer.h"
#endif /* ifdef DEBUG */

// THE EVERYTHING GLOBALS
stringView HOME = {0};
stringView PATH = {0};
stringViews PATH_ARR = {0};
stringView HISTFILE = {0};

// THE COMMAND GLOBALS
// the cmd string
char COMMAND_BUFFER[COMMAND_BUFFER_MAX] = {0};
stringView COMMAND_BUFFER_SV = {COMMAND_BUFFER, 0};
// the cmd
char *COMMAND[1025] = {0};
stringView COMMAND_ARR_BUFFER[1025] = {0};
stringViews COMMAND_ARR = {COMMAND_ARR_BUFFER, 0, 1025};

// redirects
Redirects REDIRECTS = {false, false, -1, -1, {0}, {0}};

// jobs
bool COMMAND_IN_BKG = false;
Jobs JOBS = {0};

// THE LOCAL GLOBALS
static char FPATH_BUF[PATH_MAX] = {0};
bool STOP = false;

#ifdef DEBUG
static inline void printCOMMAND() {
    for (size_t i = 0; i < COMMAND_BUFFER_SV.cnt; i++) {
        char c = COMMAND_BUFFER_SV.items[i];
        putchar(c == '\0' ? '#' : c);
    }
    putchar('\n');
}

static inline void printCOMMAND_ARR() {
    for (size_t i = 0; i < COMMAND_ARR.cnt - 1 && i < 1025; i++) {
        stringView s = COMMAND_ARR.items[i];
        printf("%04zu [%03zu %s]\n", i, s.cnt, s.items);
    }
}
#endif /* ifdef DEBUG */

typedef int (*BuiltinFn)(const stringViews cmd);

typedef struct {
    stringView name;
    BuiltinFn fn;
} Builtin;

#define BUILTIN(name, fn) {svConst(name), fn}

static int typeBuiltin(const stringViews cmd);

static int echoBuiltin(const stringViews cmd) {
    for (size_t i = 0; i < cmd.cnt - 1; i++) {
        stringView s = cmd.items[i];
        printf("%.*s", (int)s.cnt, s.items);
        if (i != cmd.cnt - 1) putchar(' ');
    }
    puts("");
    return 0;
}

static int exitBuiltin(const stringViews cmd) {
    UNUSED(cmd);
    STOP = true;
    return 0;
}

static int pwdBuiltin(const stringViews cmd) {
    UNUSED(cmd);
    puts(getcwd(NULL, 0));
    return 0;
}

static int cdBuiltin(const stringViews cmd) {
    const char *path = cmd.items[0].items;
    if (chdir(path) != 0) {
        printf("cd: %s: No such file or directory\n", path);
    }
    return 0;
}

typedef struct {
    string path; // path to the completion
    string name; // name of the command
} UserCompletion;

typedef struct {
    UserCompletion *items;
    size_t cnt, cap;
} UserCompletions;

static UserCompletions USER_COMPLETIONS = {0};

static int completeBuiltin(const stringViews cmd) {
    stringView flag = cmd.items[0];
    if (stringsEqual(flag, svConst("-p"))) {
        stringView name = cmd.items[1];
        for (size_t i = 0; i < USER_COMPLETIONS.cnt; i++) {
            UserCompletion uc = USER_COMPLETIONS.items[i];
            if (stringsEqual(name, uc.name)) {
                printf("complete -C '%.*s' %.*s\n", (int)uc.path.cnt,
                       uc.path.items, (int)name.cnt, name.items);
                return 0;
            }
        }

        printf("complete: %.*s: no completion specification\n", (int)name.cnt,
               name.items);
        return 0;
    } else if (stringsEqual(flag, svConst("-C"))) {
        UserCompletion uc = {stringCopy(cmd.items[1]),
                             stringCopy(cmd.items[2])};
        da_append(&USER_COMPLETIONS, uc);
        return 0;
    }
    return 0;
}

static int jobsBuiltin(const stringViews cmd) {
    UNUSED(cmd);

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
    return 0;
}

static int historyBuiltin(const stringViews cmd) {
    HISTORY_STATE *state = history_get_history_state();

    stringView arg = cmd.items[0];
    if (stringsEqual(arg, svConst("-r"))) {
        read_history(cmd.items[1].items);
        return 0;
    } else if (stringsEqual(arg, svConst("-w"))) {
        write_history(cmd.items[1].items);
        return 0;
    } else if (stringsEqual(arg, svConst("-a"))) {
        append_history(history_length - history_lines_written_to_file,
                       cmd.items[1].items);
        return 0;
    }

    int start = 0;
    if (cmd.cnt - 1 != 0) {
        int tmp = atoi(cmd.items[0].items);
        start = state->length - tmp;
    }

    for (int i = start; i < state->length; i++) {
        HIST_ENTRY *entry = state->entries[i];
        printf("    %d %s\n", i + 1, entry->line);
    }

    return 0;
}

const Builtin BUILTINS[] = {
    BUILTIN("echo", echoBuiltin), BUILTIN("exit", exitBuiltin),
    BUILTIN("type", typeBuiltin), BUILTIN("pwd", pwdBuiltin),
    BUILTIN("cd", cdBuiltin),     BUILTIN("complete", completeBuiltin),
    BUILTIN("jobs", jobsBuiltin), BUILTIN("history", historyBuiltin),
};

// if arg is a builtin return the index
// if arg is in the PATH return -1, and sets fpath to the path
// if arg is not found return -2
static int typeXBuiltin(const stringView arg, stringView *fpath) {
    for (size_t i = 0; i < ARRAY_LEN(BUILTINS); i++) {
        if (stringsEqual(arg, BUILTINS[i].name)) return i;
    }
    for (size_t i = 0; i < PATH_ARR.cnt; i++) {
        stringView dir = PATH_ARR.items[i];
        int len = snprintf((char *)fpath->items, PATH_MAX, "%.*s/%.*s",
                           (int)dir.cnt, dir.items, (int)arg.cnt, arg.items);
        if (access(fpath->items, X_OK) == 0) {
            fpath->cnt = len;
            return -1;
        }
    }
    return -2;
}

static int typeBuiltin(const stringViews cmd) {
    stringView fpath = svLit(FPATH_BUF, 0);
    const stringView arg = cmd.items[0];
    int type = typeXBuiltin(arg, &fpath);
    switch (type) {
    case -2: printf("%.*s: not found\n", (int)arg.cnt, arg.items); break;
    case -1:
        printf("%.*s is %s\n", (int)arg.cnt, arg.items, fpath.items);
        break;
    default:
        printf("%.*s is a shell builtin\n", (int)arg.cnt, arg.items);
        break;
    }
    return 0;
}

static void reapJobs() {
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

static void execCmd() {
    stringViews cmd = COMMAND_ARR;
    stringView fpath = svLit(FPATH_BUF, 0);
    int type = typeXBuiltin(cmd.items[0], &fpath);

    switch (type) {
    case -2:
        printf("%.*s: command not found\n", (int)cmd.items[0].cnt,
               cmd.items[0].items);
        break;
    case -1: {
        setupRedirects(&REDIRECTS);
        pid_t pid = fork();
        if (COMMAND_IN_BKG) {
            stringBuilder sb = {0};
            for (size_t i = 0; i < COMMAND_ARR.cnt - 1; i++) {
                stringView part = COMMAND_ARR.items[i];
                sbAppendf(&sb, "%.*s", (int)part.cnt, part.items);
                if (i != COMMAND_ARR.cnt - 1) da_append(&sb, ' ');
            }
            stringView tmp = svTrim(svLit(sb.items, sb.cnt));
            sb.cnt = tmp.cnt;
            da_append(&sb, '\0');

            Job job = {JS_RUNNING, JOBS.cnt + 1, pid,
                       svLit(sb.items, sb.cnt - 1)};
            da_append(&JOBS, job);
        }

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
        const stringViews cmd_ = {cmd.items + 1, cmd.cnt - 1, cmd.cap};
        BuiltinFn fn = BUILTINS[type].fn;
        fn(cmd_);
    } break;
    }
    tearDownRedirects(&REDIRECTS);
}

static inline bool expandCmd(Parser *p, const stringView s) {
#ifdef DEBUG
    Lexer *lex = getLexer(p);
    initLexer(lex, s);
    for (Token t = scanToken(lex); t.type != TOKEN_EOF; t = scanToken(lex)) {
        printToken(t);
        putchar('\n');
    }
#endif // DEBUG

    // parse command line
    bool result = parse(p, s);

#ifdef DEBUG
    printCOMMAND();
    printCOMMAND_ARR();
    printRedirects(REDIRECTS);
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

static inline void setupShell(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);

    // Flush after every printf
    setbuf(stdout, NULL);

    // get env vars
    HOME = svFromCstrN(getenv("HOME"), PATH_MAX);
    PATH = svFromCstrN(getenv("PATH"), PATH_MAX);
    PATH_ARR = svSplitChar(PATH, ':');
    const char *histfile = getenv("HISTFILE");
    if (histfile != NULL) {
        HISTFILE = svFromCstrN(histfile, PATH_MAX);
    }

    // reset redirects
    resetRedirects(&REDIRECTS);

    // setup completions
    setupCompletions(ARRAY_LEN(BUILTINS));

    // setup history
    read_history(HISTFILE.items);
}

static inline void tearDownShell(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);

    da_free(PATH_ARR);
    freeRedirects(&REDIRECTS);

    for (size_t i = 0; i < USER_COMPLETIONS.cnt; i++) {
        UserCompletion uc = USER_COMPLETIONS.items[i];
        free_string(uc.name);
        free_string(uc.path);
    }
    da_free(USER_COMPLETIONS);
    tearDownCompletions();

    for (size_t i = 0; i < JOBS.cnt; i++) {
        free_string(JOBS.items[i].name);
    }
    da_free(JOBS);

    write_history(HISTFILE.items);
}

int main(int argc, char *argv[]) {
    setupShell(argc, argv);

    uint8_t PARSER_BUF[PARSER_SIZE_BYTES] = {0};
    Parser *PARSER = (Parser *)PARSER_BUF;
    char *input = NULL;
    for (;;) {
        if (input != NULL) {
            free(input);
            input = NULL;
        }

        reapJobs();
        input = readline("$ ");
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
