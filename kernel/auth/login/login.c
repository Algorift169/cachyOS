#include "kernel/auth/login.h"
#include "arch/x86/io.h"
#include "console/console.h"
#include "drivers/keyboard.h"
#include "drivers/timer.h"
#include "drivers/vga.h"
#include "kernel/auth.h"
#include "kernel/cudo_auth.h"
#include "kernel/session.h"
#include "lib/string.h"

static void draw_logo(void)
{
    vga_clear();
    vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    vga_set_cursor(2, 32);
    vga_write("     /\\_/\\");
    vga_set_cursor(3, 32);
    vga_write("    ( o.o )");
    vga_set_cursor(4, 32);
    vga_write("     > ^ <");
    vga_set_cursor(5, 32);
    vga_write("  .----------.");
    vga_set_cursor(6, 32);
    vga_write("  | C A C H Y|");
    vga_set_cursor(7, 32);
    vga_write("  '----------'");
    vga_set_color(VGA_COLOR_LIGHT_MAGENTA, VGA_COLOR_BLACK);
    vga_set_cursor(8, 34);
    vga_write("The control is yours!");
}
static bool read_line(uint8_t row, uint8_t col, bool mask, char *out, size_t cap)
{
    size_t len = 0;
    memset(out, 0, cap);
    vga_set_cursor(row, col);
    for (;;)
    {
        keyboard_event_t e;
        if (!keyboard_get_event(&e))
        {
            cpu_hlt();
            continue;
        }
        if (!e.pressed)
            continue;
        if (e.key == KEY_CHAR)
        {
            char c = e.character;
            if (c == '\n' || c == '\r')
            {
                return true;
            }
            if (c == '\b')
            {
                if (len > 0)
                {
                    len--;
                    out[len] = '\0';
                    vga_set_cursor(row, col + (uint8_t)len);
                    vga_write(" ");
                    vga_set_cursor(row, col + (uint8_t)len);
                }
                continue;
            }
            if (c >= ' ' && c <= '~' && len + 1 < cap)
            {
                out[len++] = c;
                vga_putchar(mask ? '*' : c);
            }
        }
    }
}

bool login_first_boot_setup(void)
{
    draw_logo();
    vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    vga_set_cursor(10, 24);
    vga_write("INITIAL SYSTEM SETUP");
    vga_set_color(VGA_COLOR_YELLOW, VGA_COLOR_BLACK);
    vga_set_cursor(11, 18);
    vga_write("WARNING: Empty password is allowed for root.");
    char username[32], password[129], confirm[129];
    for (;;)
    {
        vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
        vga_set_cursor(13, 18);
        vga_write("Username: ");
        vga_set_cursor(13, 28);
        if (!read_line(13, 28, false, username, sizeof(username)))
        {
            continue;
        }
        vga_set_cursor(14, 18);
        vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
        vga_write("Password: ");
        if (!read_line(14, 28, true, password, sizeof(password)))
        {
            continue;
        }
        vga_set_cursor(15, 18);
        vga_write("Confirm : ");
        if (!read_line(15, 28, true, confirm, sizeof(confirm)))
        {
            continue;
        }
        if (password[0] != '\0' && strcmp(password, confirm) != 0)
        {
            vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
            vga_set_cursor(17, 18);
            vga_write("Passwords do not match.");
            memset(password, 0, sizeof(password));
            memset(confirm, 0, sizeof(confirm));
            timer_sleep_ms(1200);
            continue;
        }
        if (auth_create_root(username, password))
        {
            memset(password, 0, sizeof(password));
            memset(confirm, 0, sizeof(confirm));
            auth_account_t account;
            if (auth_get_account(1, &account) && session_create(&account))
            {
                draw_logo();
                vga_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
                vga_set_cursor(10, 24);
                vga_write("ROOT ACCOUNT CREATED");
                vga_set_cursor(12, 24);
                vga_printf("Username: %s", account.username);
                vga_set_cursor(13, 24);
                vga_write("UID: 001");
                vga_set_cursor(14, 24);
                vga_write(account.passwordless ? "Password: PASSWORDLESS" : "Password: protected");
                timer_sleep_ms(1800);
                keyboard_drain();
                return true;
            }
        }
        vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
        vga_set_cursor(17, 18);
        vga_write("Could not create root account.");
        vga_set_cursor(18, 18);
        vga_write("Use an empty password, or enable RDRAND for hashed password storage.");
        memset(password, 0, sizeof(password));
        memset(confirm, 0, sizeof(confirm));
        timer_sleep_ms(1800);
    }
}

bool login_screen(void)
{
    char username[32], password[129];
    uint32_t attempts = 0;
    for (;;)
    {
        draw_logo();
        vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
        vga_set_cursor(10, 28);
        vga_write("USER LOGIN");
        vga_set_cursor(12, 20);
        vga_write("USERNAME :");
        vga_set_cursor(13, 20);
        vga_write("PASSWORD :");
        vga_set_cursor(12, 32);
        if (!read_line(12, 32, false, username, sizeof(username)))
            continue;
        vga_set_cursor(13, 32);
        if (!read_line(13, 32, true, password, sizeof(password)))
            continue;
        auth_account_t account;
        if (auth_authenticate_username(username, password, &account))
        {
            memset(password, 0, sizeof(password));
            keyboard_drain();
            session_create(&account);
            draw_logo();
            vga_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
            vga_set_cursor(10, 24);
            vga_printf("Welcome %s", account.username);
            vga_set_cursor(12, 24);
            vga_printf("UID  : %03u", account.uid);
            vga_set_cursor(13, 24);
            vga_write(account.type == AUTH_TYPE_ROOT ? "TYPE : ROOT" : "TYPE : GUEST");
            timer_sleep_ms(1200);
            keyboard_drain();
            return true;
        }
        attempts++;
        memset(password, 0, sizeof(password));
        vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
        vga_set_cursor(15, 20);
        vga_write("[ERROR] Invalid username or password.");
        if (attempts >= 5)
        {
            vga_set_cursor(16, 20);
            vga_write("Too many attempts. Waiting...");
            timer_sleep_ms(5000);
            attempts = 0;
        }
        else
            timer_sleep_ms(1200);
    }
}

void login_welcome(void) {}
