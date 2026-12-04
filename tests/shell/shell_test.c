#include "kernel/tests.h"
#include "cmd/shell.h"
#include "console/console.h"
#include "kernel/log.h"
#include "lib/string.h"

bool test_shell_console(void) {
    /* Initialize console & shell in headless/test mode */
    console_init();
    shell_init();

    /* Test 1: Default directory */
    if (strcmp(shell_get_cwd(), "/user/home/Desktop") != 0) {
        klog_error("test", "Shell Test 1 failed: cwd='%s'", shell_get_cwd());
        return false;
    }

    /* Test 2: ls */
    if (!shell_execute_line("ls")) {
        klog_error("test", "Shell Test 2 failed: ls");
        return false;
    }

    /* Test 3: cd .. */
    if (!shell_execute_line("cd ..") ||
        strcmp(shell_get_cwd(), "/user/home") != 0) {
        klog_error("test", "Shell Test 3 failed: cd .. -> '%s'",
                   shell_get_cwd());
        return false;
    }

    /* Test 4: cd /system/config */
    if (!shell_execute_line("cd /system/config") ||
        strcmp(shell_get_cwd(), "/system/config") != 0) {
        klog_error("test", "Shell Test 4 failed: cd /system/config -> '%s'",
                   shell_get_cwd());
        return false;
    }

    /* Test 5: cd /nonexistent (must fail and preserve cwd) */
    if (shell_execute_line("cd /nonexistent") ||
        strcmp(shell_get_cwd(), "/system/config") != 0) {
        klog_error("test", "Shell Test 5 failed: invalid cd changed cwd");
        return false;
    }

    /* Test 6: print */
    if (!shell_execute_line("print \"CachyOS is running\"")) {
        klog_error("test", "Shell Test 6 failed: print");
        return false;
    }

    /* Test 7: tree /user/home */
    if (!shell_execute_line("tree /user/home")) {
        klog_error("test", "Shell Test 7 failed: tree /user/home");
        return false;
    }

    /* Reset cwd back to default */
    (void)shell_execute_line("cd /user/home/Desktop");
    console_render_all();

    klog_ok("test", "Shell console (ls, cd, print, tree, /user alias) passed");
    return true;
}
