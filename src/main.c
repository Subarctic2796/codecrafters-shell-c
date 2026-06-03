#include <stdio.h>
#include <string.h>

#include "common.h"

static const string BUILTINS[] = {
    strConst("echo"),
    strConst("exit"),
    strConst("type"),
};

static inline bool isBuiltin(stringView arg) {
    for (size_t i = 0; i < ARRAY_LEN(BUILTINS); i++) {
        if (stringsEqual(arg, BUILTINS[i])) return true;
    }
    return false;
}

int main(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);
    // Flush after every printf
    setbuf(stdout, NULL);

    char input[1024] = {0};
    for (;;) {
        printf("$ ");
        if (!fgets(input, sizeof(input), stdin)) break;

        int len = strnlen(input, 1024) - 1;
        input[len] = '\0';

        if (strncmp(input, "exit", 4) == 0) {
            break;
        } else if (strncmp(input, "echo ", 5) == 0) {
            printf("%s\n", input + 5);
        } else if (strncmp(input, "type ", 5) == 0) {
            stringView arg = svLit(input + 5, strnlen(input + 5, 1019));
            if (isBuiltin(arg)) {
                printf("%s is a shell builtin\n", arg.items);
            } else {
                printf("%s: not found\n", arg.items);
            }
        } else {
            printf("%s: command not found\n", input);
        }
    }

    return 0;
}
