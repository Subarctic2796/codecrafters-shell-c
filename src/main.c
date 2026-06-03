#include "common.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);
    // Flush after every printf
    setbuf(stdout, NULL);

    char input[1024] = {0};
    for (;;) {
        printf("$ ");
        if (!fgets(input, sizeof(input), stdin)) break;

        input[strnlen(input, 1024) - 1] = '\0';

        if (strncmp(input, "exit", 4) == 0) {
            break;
        } else if (strncmp(input, "echo ", 5) == 0) {
            printf("%s\n", input + 5);
        } else {
            printf("%s: command not found\n", input);
        }
    }

    return 0;
}
