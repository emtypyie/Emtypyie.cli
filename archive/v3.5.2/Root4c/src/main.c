#include "commands.h"
#include "shell.h"
#include "theme.h"
#include "update.h"
#include "util.h"
#include "version.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif

/* ─── JSON bridge mode (for the Electron GUI) ───
 * With --json, a command also prints one line:
 *   {"cmd":"...","ok":true|false,"msg":"..."}
 * Project commands only acknowledge the request: the GUI does the real work
 * through the piped shell. Keep this contract stable. */

static void json_emit(const char *cmd, bool ok, const char *msg) {
    printf("{\"cmd\":\"%s\",\"ok\":%s", cmd, ok ? "true" : "false");
    if (*msg) {
        printf(",\"msg\":\"");
        for (const char *p = msg; *p; p++) {
            if (*p == '"' || *p == '\\') putchar('\\');
            putchar(*p);
        }
        putchar('"');
    }
    printf("}\n");
}

static int run_json(const char *name, const char *arg) {
    /* msg NULL: the command takes a project and answers with its name. */
    static const struct { const char *name; bool run, ok; const char *msg; } REPLIES[] = {
        {"help",      true,  true,  "Usage printed."},
        {"version",   false, true,  EMTY_TITLE " \"" EMTY_RELEASE "\""},
        {"about",     false, true,  EMTY_TITLE " \"" EMTY_RELEASE "\""},
        {"list",      false, true,  "Listed."},
        {"bf",        false, true,  "System info printed."},
        {"bakafetch", false, true,  "System info printed."},
        {"larpino",   false, false, "Use /larpino from the interactive shell."},
        {"get",       false, true,  NULL},
        {"info",      false, true,  NULL},
        {"flash",     false, true,  NULL},
        {"rm",        false, true,  NULL},
        {"docs",      false, true,  NULL},
        {"issue",     false, true,  NULL},
    };
    char cmd[256], line[2048];
    snprintf(cmd, sizeof(cmd), "/%s", name);
    snprintf(line, sizeof(line), "%s %s", name, arg);

    for (size_t i = 0; i < sizeof(REPLIES) / sizeof(REPLIES[0]); i++) {
        if (strcmp(REPLIES[i].name, name) != 0) continue;
        if (!REPLIES[i].msg && !*arg) {
            json_emit(cmd, false, "Specify a project.");
            return 1;
        }
        bool toolchain = strcmp(name, "get") == 0 &&
            (!strcmp(arg, "gcc") || !strcmp(arg, "g++") || !strcmp(arg, "python") || !strcmp(arg, "py"));
        if (REPLIES[i].run || toolchain) command_run(line);
        json_emit(cmd, REPLIES[i].ok, REPLIES[i].msg ? REPLIES[i].msg : arg);
        return 0;
    }
    if (strcmp(name, "theme") == 0) {
        bool ok = !*arg || theme_save(arg);
        json_emit(cmd, ok, theme_current());
    } else if (strcmp(name, "update") == 0) {
        json_emit(cmd, self_update(), "Update failed or not needed.");
    } else {
        command_run(line);
        if (strcmp(name, "new") == 0 || strcmp(name, "init") == 0) json_emit(cmd, true, arg);
    }
    return 0;
}

/* ─── Startup animation ───
 * Skip it with --no-animation or EMTYPYIE_NO_ANIM. */

static int terminal_width(void) {
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info))
        return info.srWindow.Right - info.srWindow.Left + 1;
#else
    struct winsize size;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col > 0) return size.ws_col;
#endif
    return 80;
}

static void play_startup_animation(void) {
    static const char *LINES[] = {
        "[  OK  ] Booting emtypyie-core v" EMTY_VERSION " (" EMTY_RELEASE ")...",
        "[  OK  ] Platform: x86_64-windows-nt detected",
        "[  OK  ] Memory: 2.1 GiB arena allocated / 16 GiB available",
        "[  OK  ] CPU: AVX2, FMA, SSE4.2, POPCNT, BMI1/2 online",
        "[  OK  ] Storage: NTFS 3.1 mounted on C:\\ (1.8 TB free)",
        "[  OK  ] Console: VT100 sequences enabled",
        "[  OK  ] Modules: shell, fetch, runtime loaded",
        "[  OK  ] Commands: 18 built-in commands registered",
        "[  OK  ] Emtypyie CLI v" EMTY_VERSION " ready -- type /help",
        "[  OK  ] Welcome back. The witches are wandering."
    };
    const int count = sizeof(LINES) / sizeof(LINES[0]);
    int width = terminal_width(), target = (int)(width * 0.65);
    if (target < 40) target = 40;
    if (target > width) target = width;

    for (int i = 0; i < count; i++) {
        printf("%-*.*s\n", target, target, LINES[i]);
        fflush(stdout);
        sleep_ms(i == count / 2 ? 440 : 110);
    }
}

int main(int argc, char *argv[]) {
    bool animate = !getenv("EMTYPYIE_NO_ANIM"), json = false;
    const char *command = NULL, *first_arg = "";
    char line[4096] = "";

    for (int i = 1; i < argc; i++) {
        const char *word = argv[i];
        if (strcmp(word, "--no-animation") == 0) { animate = false; continue; }
        if (strcmp(word, "--json") == 0)         { json = true; continue; }
        if (!command) {
            /* Flags are only global in first place: "/qrkraft -v" is about the project. */
            if (strcmp(word, "-v") == 0 || strcmp(word, "--version") == 0) word = "version";
            else if (strcmp(word, "-h") == 0 || strcmp(word, "--help") == 0) word = "help";
            else if (strcmp(word, "--upgrade") == 0) word = "upgrade";
            command = word[0] == '/' ? word + 1 : word;
        } else if (!*first_arg) {
            first_arg = word;
        }
        size_t len = strlen(line);
        snprintf(line + len, sizeof(line) - len, "%s%s", len ? " " : "", word);
    }

    theme_enable_console();
    theme_load();
    update_cleanup();

    if (json && command) return run_json(command, first_arg);

    if (!command || strcmp(command, "shell") == 0) {
        if (!command && animate) play_startup_animation();
        shell_run();
        return 0;
    }

    update_check_start();
    command_run(line);
    fflush(stdout);
    update_check_notice(3000);
    return 0;
}
