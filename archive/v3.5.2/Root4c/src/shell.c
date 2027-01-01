#include "shell.h"
#include "commands.h"
#include "runtime.h"
#include "theme.h"
#include "update.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#define MAX_LINE 4096
#define MAX_HISTORY 100

/* ─── Terminal input ─── */

enum { KEY_NONE, KEY_EOF = 256, KEY_ENTER, KEY_BACKSPACE, KEY_TAB, KEY_UP, KEY_DOWN };

#ifdef _WIN32
static HANDLE g_input;
static DWORD g_cooked_mode;

static bool input_is_terminal(void) {
    g_input = GetStdHandle(STD_INPUT_HANDLE);
    return GetConsoleMode(g_input, &g_cooked_mode) != 0;
}

/* Raw mode is only for line editing: commands run with the normal console mode. */
static void set_raw(bool raw) {
    SetConsoleMode(g_input, raw ? g_cooked_mode & ~(DWORD)(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT) : g_cooked_mode);
}

static int read_key(void) {
    INPUT_RECORD rec;
    DWORD n;
    if (!ReadConsoleInputA(g_input, &rec, 1, &n)) return KEY_EOF;
    if (rec.EventType != KEY_EVENT || !rec.Event.KeyEvent.bKeyDown) return KEY_NONE;
    switch (rec.Event.KeyEvent.wVirtualKeyCode) {
        case VK_RETURN: return KEY_ENTER;
        case VK_BACK:   return KEY_BACKSPACE;
        case VK_TAB:    return KEY_TAB;
        case VK_UP:     return KEY_UP;
        case VK_DOWN:   return KEY_DOWN;
    }
    return (unsigned char)rec.Event.KeyEvent.uChar.AsciiChar;
}
#else
static struct termios g_cooked_mode;

static bool input_is_terminal(void) {
    return isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &g_cooked_mode) == 0;
}

static void set_raw(bool raw) {
    struct termios mode = g_cooked_mode;
    if (raw) mode.c_lflag &= ~(tcflag_t)(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSADRAIN, &mode);
}

static int read_key(void) {
    int c = getchar();
    switch (c) {
        case EOF: case 4:     return KEY_EOF; /* Ctrl+D */
        case '\n': case '\r': return KEY_ENTER;
        case 127: case '\b':  return KEY_BACKSPACE;
        case '\t':            return KEY_TAB;
        case 27:
            if (getchar() != '[') return KEY_NONE;
            c = getchar();
            return c == 'A' ? KEY_UP : c == 'B' ? KEY_DOWN : KEY_NONE;
    }
    return c;
}
#endif

/* ─── Line editor ─── */

static char g_history[MAX_HISTORY][MAX_LINE];
static int g_history_count = 0;

static void add_history(const char *line) {
    if (g_history_count == MAX_HISTORY) {
        memmove(g_history, g_history + 1, sizeof(g_history) - sizeof(g_history[0]));
        g_history_count--;
    }
    snprintf(g_history[g_history_count++], MAX_LINE, "%s", line);
}

/* Swap what is on the input line for `text`. */
static void replace_line(char *line, const char *text) {
    for (size_t n = strlen(line); n > 0; n--) fputs("\b \b", stdout);
    snprintf(line, MAX_LINE, "%s", text);
    fputs(line, stdout);
}

/* Complete the command being typed; pressing Tab again cycles through the matches. */
static void complete(char *line, char *prefix, int *match) {
    if (*match < 0) {
        const char *typed = line[0] == '/' ? line + 1 : line;
        if (strchr(typed, ' ')) return;
        snprintf(prefix, MAX_LINE, "%s", typed);
    }
    const char *name = command_match(prefix, ++*match);
    if (!name) name = command_match(prefix, *match = 0);
    if (!name) { *match = -1; return; }

    char text[64];
    bool only = !command_match(prefix, 1);
    snprintf(text, sizeof(text), "/%s%s", name, only ? " " : "");
    replace_line(line, text);
    if (only) *match = -1;
}

/* Returns false at end of input. */
static bool read_line(char *line) {
    static char prefix[MAX_LINE];
    int recall = g_history_count, match = -1;
    size_t len = 0;
    line[0] = '\0';

    for (;;) {
        fflush(stdout);
        int key = read_key();
        if (key == KEY_NONE) continue;
        if (key != KEY_TAB) match = -1;

        if (key == KEY_EOF || key == KEY_ENTER) {
            printf("\n");
            return key == KEY_ENTER;
        } else if (key == KEY_TAB) {
            complete(line, prefix, &match);
        } else if (key == KEY_UP) {
            if (recall > 0) replace_line(line, g_history[--recall]);
        } else if (key == KEY_DOWN) {
            if (recall < g_history_count) recall++;
            replace_line(line, recall < g_history_count ? g_history[recall] : "");
        } else if (key == KEY_BACKSPACE) {
            if (len > 0) {
                line[len - 1] = '\0';
                fputs("\b \b", stdout);
            }
        } else if (key >= ' ' && len < MAX_LINE - 1) {
            line[len] = (char)key;
            line[len + 1] = '\0';
            putchar(key);
        }
        len = strlen(line);
    }
}

/* ─── Shell ─── */

static void run_line(const char *line) {
    if (larpino_chat_active() && line[0] != '/') {
        printf("  %s ", retro("larpino :"));
        fflush(stdout);
        larpino_send(line);
    } else {
        command_run(line);
    }
}

static void run_piped(void) {
    char line[MAX_LINE];
    for (;;) {
        update_check_notice(0);
        printf("__EMT_READY__\n");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) return;
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0]) run_line(line);
    }
}

static void run_terminal(void) {
    static const char RULE[] = "---------------------------------------------";
    static char line[MAX_LINE];
    print_banner();
    printf("  %s\n", retro_dim(RULE));
    printf("  %s\n", retro("\"code. create. conquer.\""));
    printf("  %s\n\n", retro_dim(RULE));
    printf("  %s %s %s\n", retro("Type"), retro_accent("/help"), retro_dim("for available commands."));
    printf("  %s\n\n", retro_dim(RULE));

    runtime_ensure_python();
    for (;;) {
        update_check_notice(0);
        printf(" %s", larpino_chat_active() ? retro_dim("user >> ") : retro(">> "));
        set_raw(true);
        bool more = read_line(line);
        set_raw(false);
        if (!more) return;
        if (!line[strspn(line, " ")]) continue;
        add_history(line);
        run_line(line);
    }
}

void shell_run(void) {
    update_check_start();
    if (input_is_terminal()) {
        run_terminal();
    } else {
        runtime_ensure_python();
        run_piped();
    }
}
