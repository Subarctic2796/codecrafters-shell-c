#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[]) {
  // Flush after every printf
  setbuf(stdout, NULL);

  char input[1024] = {0};
  for (;;) {
    printf("$ ");
    fgets(input, sizeof(input), stdin);

    input[strnlen(input, 1024) - 1] = '\0';

    if (strncmp(input, "exit", 4) == 0) {
      break;
    }
    printf("%s: command not found\n", input);
  }

  return 0;
}
