#include "shell/shell.h"
#include "io.h"

void kernel_main() {
    shell_main();

    for (;;)
        hlt();
}
