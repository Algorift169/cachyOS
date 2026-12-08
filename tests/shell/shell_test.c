#include "cmd/shell.h"
#include "cmd/timeout.h"
#include "console/console.h"
#include "kernel/auth.h"
#include "kernel/log.h"
#include "kernel/session.h"
#include "kernel/tests.h"
#include "kernel/user.h"
#include "lib/string.h"

bool test_shell_console(void)
{
    /* Initialize console & shell in headless/test mode */
    console_init();
    shell_init();

    /* Test 1: Default directory */
    if (strcmp(shell_get_cwd(), "/users/home/Desktop") != 0)
    {
        klog_error("test", "Shell Test 1 failed: cwd='%s'", shell_get_cwd());
        return false;
    }

    /* Test 2: ls current directory */
    if (!shell_execute_line("ls") || !shell_execute_line("ls .") || !shell_execute_line("tree ."))
    {
        klog_error("test", "Shell Test 2 failed: ls/ tree current directory");
        return false;
    }

    /* Test 3: cd . and cd .. */
    if (!shell_execute_line("cd .") || strcmp(shell_get_cwd(), "/users/home/Desktop") != 0 ||
        !shell_execute_line("cd ..") || strcmp(shell_get_cwd(), "/users/home") != 0)
    {
        klog_error("test", "Shell Test 3 failed: cd .. -> '%s'", shell_get_cwd());
        return false;
    }

    /* Test 4: cd /system/config */
    if (!shell_execute_line("cd /system/config") || strcmp(shell_get_cwd(), "/system/config") != 0)
    {
        klog_error("test", "Shell Test 4 failed: cd /system/config -> '%s'", shell_get_cwd());
        return false;
    }

    /* Test 5: cd /nonexistent (must fail and preserve cwd) */
    if (shell_execute_line("cd /nonexistent") || strcmp(shell_get_cwd(), "/system/config") != 0)
    {
        klog_error("test", "Shell Test 5 failed: invalid cd changed cwd");
        return false;
    }

    /* Test 6: print */
    if (!shell_execute_line("print \"CachyOS is running\""))
    {
        klog_error("test", "Shell Test 6 failed: print");
        return false;
    }

    /* Test 7: tree /user/home */
    if (!shell_execute_line("tree /user/home"))
    {
        klog_error("test", "Shell Test 7 failed: tree /user/home");
        return false;
    }

    /* Test 8: Option syntax normalization (--opt1<val 1> -opt2<val2> -opt3<>) */
    char raw_buf[SHELL_MAX_INPUT];
    char *raw_argv[SHELL_MAX_ARGS];
    int raw_argc = shell_parse_line("cmd --opt1<value for opt 1> -opt2<val2> -opt3<>", raw_buf,
                                    sizeof(raw_buf), raw_argv, SHELL_MAX_ARGS);
    char norm_buf[SHELL_MAX_INPUT * 2U];
    char *norm_argv[SHELL_MAX_ARGS];
    int norm_argc = shell_normalize_options(raw_argc, raw_argv, norm_buf, sizeof(norm_buf),
                                            norm_argv, SHELL_MAX_ARGS);
    if (norm_argc != 6 || strcmp(norm_argv[0], "cmd") != 0 || strcmp(norm_argv[1], "--opt1") != 0 ||
        strcmp(norm_argv[2], "value for opt 1") != 0 || strcmp(norm_argv[3], "--opt2") != 0 ||
        strcmp(norm_argv[4], "val2") != 0 || strcmp(norm_argv[5], "--opt3") != 0)
    {
        klog_error("test", "Shell Test 8 failed: option normalization");
        return false;
    }

    char timeout_buf[SHELL_MAX_INPUT];
    char *timeout_raw[SHELL_MAX_ARGS];
    int timeout_raw_argc = shell_parse_line("top --timeout<5>", timeout_buf, sizeof(timeout_buf),
                                            timeout_raw, SHELL_MAX_ARGS);
    char timeout_norm[SHELL_MAX_INPUT * 2U];
    char *timeout_argv[SHELL_MAX_ARGS];
    int timeout_argc = shell_normalize_options(timeout_raw_argc, timeout_raw, timeout_norm,
                                               sizeof(timeout_norm), timeout_argv, SHELL_MAX_ARGS);
    uint32_t timeout_seconds = 0U;
    if (!shell_timeout_extract(&timeout_argc, timeout_argv, &timeout_seconds) ||
        timeout_seconds != 5U || timeout_argc != 1U || strcmp(timeout_argv[0], "top") != 0)
    {
        klog_error("test", "Shell timeout <seconds> extraction failed");
        return false;
    }

    if (!shell_execute_line("pg map --limit<2>-verbose<>") &&
        !shell_execute_line("pg map --limit<2>"))
    {
        klog_error("test", "Shell Test 9 failed: pg map --limit<2>");
        return false;
    }

    /* Test 6 compatibility: cd v.. goes to the parent directory. */
    if (!shell_execute_line("cd /users/home/Desktop") || !shell_execute_line("cd v..") ||
        strcmp(shell_get_cwd(), "/users/home") != 0)
    {
        klog_error("test", "Shell Test compatibility failed: cd v..");
        return false;
    }

#ifdef CACHYOS_TEST_MODE
    auth_account_t root;
    if (!auth_root_exists() || !auth_get_account(1U, &root) || root.type != AUTH_TYPE_ROOT ||
        root.uid != 1U)
    {
        klog_error("test", "Authentication root persistence test failed");
        return false;
    }

    auth_account_t verified_root;
    if (!auth_authenticate_uid(1U, "", &verified_root) && !root.passwordless)
    {
        klog_error("test", "Root credential verification test failed");
        return false;
    }

    auth_account_t guest;
    if (!auth_create_guest("test_guest", "testpass", &guest) || guest.uid < 100U ||
        guest.uid > 199U)
    {
        klog_error("test", "Guest UID allocation test failed");
        return false;
    }
    auth_account_t authenticated_guest;
    if (!auth_authenticate_uid(guest.uid, "testpass", &authenticated_guest) ||
        authenticated_guest.uid != guest.uid)
    {
        klog_error("test", "Guest credential verification test failed");
        return false;
    }

    auth_account_t wrong_guest;
    if (auth_authenticate_uid(guest.uid, "wrongpass", &wrong_guest))
    {
        klog_error("test", "Wrong guest password was accepted");
        return false;
    }

    if (!auth_remove_guest(guest.uid))
    {
        klog_error("test", "Guest removal test failed");
        return false;
    }
#endif

    /* Reset cwd back to default */
    (void)shell_execute_line("cd /users/home/Desktop");
    console_render_all();

    klog_ok("test", "Shell console (ls, cd, print, tree, /user alias) passed");
    return true;
}
