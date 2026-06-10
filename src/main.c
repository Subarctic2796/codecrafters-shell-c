#include <stdio.h>

#include <fcntl.h>
#include <linux/limits.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common.h"
#include "parser.h"
#include "redirects.h"

#ifdef DEBUG
#include "lexer.h"
#endif /* ifdef DEBUG */

stringView HOME = {0};
stringView PATH = {0};
stringViews PATH_ARR = {0};

// the cmd string
char COMMAND_BUFFER[COMMAND_BUFFER_MAX] = {0};
stringView COMMAND_BUFFER_SV = {COMMAND_BUFFER, 0};
// the cmd
char *COMMAND[1025] = {0};
stringView COMMAND_ARR_BUFFER[1025] = {0};
stringViews COMMAND_ARR = {COMMAND_ARR_BUFFER, 0, 1025};

// redirects
Redirects REDIRECTS = {false, false, -1, -1, {0}, {0}};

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
    exit(0);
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

static const Builtin BUILTINS[] = {
    BUILTIN("echo", echoBuiltin), BUILTIN("exit", exitBuiltin),
    BUILTIN("type", typeBuiltin), BUILTIN("pwd", pwdBuiltin),
    BUILTIN("cd", cdBuiltin),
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
    static char FPATH_BUF[PATH_MAX] = {0};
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

static void execCmd() {
    stringViews cmd = COMMAND_ARR;
    char FPATH_BUF[PATH_MAX] = {0};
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
        switch (pid) {
        case -1: perror("fork"); exit(EXIT_FAILURE);
        case 0:  { // child
            execvp(fpath.items, COMMAND);
        } break;
        default: { // parent
            waitpid(pid, NULL, 0);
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

static inline void expandCmd(Parser *p, const stringView s) {
#ifdef DEBUG
    Lexer *lex = getLexer(p);
    initLexer(lex, s);
    for (Token t = scanToken(lex); t.type != TOKEN_EOF; t = scanToken(lex)) {
        printToken(t);
        putchar('\n');
    }
#endif // DEBUG

    // parse command line
    parse(p, s);

#ifdef DEBUG
    printCOMMAND();
    printCOMMAND_ARR();
    printRedirects(REDIRECTS);
#endif // DEBUG
}

static inline stringView makeCmdSv(char *input) {
    int len = strnlen(input, 1024);
    if (len == 0) return (stringView){0};
    stringView ret = svTrim(svLit(input, len));
    ((char *)ret.items + ret.cnt)[0] = '\0';
    return ret;
}

char *builtinGenerator(const char *input, int state) {
    static size_t i, len;
    if (state == 0) {
        i = 0;
        len = strnlen(input, 1024);
    }

    while (i < ARRAY_LEN(BUILTINS)) {
        stringView name = BUILTINS[i++].name;
        if (strncmp(name.items, input, len) == 0) {
            return strndup(name.items, name.cnt);
        }
    }
    return NULL;
}

char **builtinCompletion(const char *input, int start, int end) {
    UNUSED(start);
    UNUSED(end);
    rl_attempted_completion_over = 1;
    return rl_completion_matches(input, builtinGenerator);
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

    // reset redirects
    resetRedirects(&REDIRECTS);
}

static inline void tearDownShell(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);

    da_free(PATH_ARR);
    freeRedirects(&REDIRECTS);
}

int main(int argc, char *argv[]) {
    setupShell(argc, argv);

    uint8_t PARSER_BUF[PARSER_SIZE_BYTES] = {0};
    Parser *PARSER = (Parser *)PARSER_BUF;
    char *input = NULL;

    // setup completion
    rl_attempted_completion_function = builtinCompletion;
    for (;;) {
        if (input != NULL) {
            free(input);
            input = NULL;
        }

        input = readline("$ ");
        if (input == NULL) break;

        stringView CMD_SV = makeCmdSv(input);
        if (CMD_SV.cnt == 0) continue;
        expandCmd(PARSER, CMD_SV);

        execCmd();
    }

    tearDownShell(argc, argv);

    return EXIT_SUCCESS;
}
