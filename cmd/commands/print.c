#include "cmd/shell.h"
#include "console/console.h"

bool cmd_print(int argc, char *argv[]) {
    for (int i = 1; i < argc; i++) {
        if (i > 1) {
            console_write(" ");
        }
        console_write(argv[i]);
    }
    console_write("\n");
    return true;
}
