#include "commands.h"
#include "bakafetch.h"
#include "fetch.h"
#include "larpino.h"
#include "project.h"
#include "runtime.h"
#include "template.h"
#include "theme.h"
#include "update.h"
#include "util.h"
#include "version.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char BANNER[] =
"___________        __                         .__                  .__  .__\n"
"\\_   _____/ ______/  |_ ___.__. ______ ___.__.|__| ____       ____ |  | |__|\n"
" |    __)_ /     \\   __<   |  | \\____ <   |  ||  |/ __ \\    _/ ___\\|  | |  |\n"
" |        \\  Y Y  \\  |  \\___  | |  |_> >___  ||  \\  ___/    \\  \\___|  |_|  |\n"
"/_______  /__|_|  /__|  / ____| |   __// ____||__|\\___  > /\\ \\___  >____/__|\n"
"        \\/      \\/      \\/      |__|   \\/             \\/  \\/     \\/ \n";

static const char BREAD_ART[] =
"⠀⢀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠉⠛⠛⠛⠶⠶⠦⠤⢤⣄⣀⣀⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⣠⣤⣤⣤⣄⣀⣀⣀⣀⡀⠀⠈⠉⠉⠙⠛⠛⠶⠶⠶⣤⡄⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠀⠉⠉⠉⠉⠙⠛⠛⠛⠛⠳⠶⠶⠶⠶⣤⣤⡄⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣰⡟⢀⣴⠂⣠⠆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢰⡟⢀⡾⠃⣴⠏⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⣄⠘⣧⡀⢿⡄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠙⣦⠈⢷⡄⠹⡆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠟⠀⠼⠃⠰⠇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠀⢰⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⡆⠀⠀\n"
"⠀⠀⠀⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠀⠀⠀\n"
"⠀⠀⠀⠈⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠁⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠙⠻⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠟⠋⠀⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⢉⣉⣉⣉⣉⣉⣉⡉⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n"
"⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⠉⠉⠉⠉⠉⠉⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀\n";

void print_banner(void) {
    printf("%s", retro(BANNER));
    printf("  %s\n", retro_accent(EMTY_TITLE));
    printf("  %s\n\n", retro_dim("\"" EMTY_RELEASE "\""));
}

/* ─── larpino (local LLM chat) ─── */

static larpino_model *g_larpino = NULL;
static bool g_larpino_chat = false;

bool larpino_chat_active(void) { return g_larpino_chat; }

static void larpino_print_token(const char *token, void *user) {
    (void)user;
    fputs(token, stdout);
    fflush(stdout);
}

void larpino_send(const char *prompt) {
    larpino_chat(g_larpino, prompt, larpino_print_token, NULL);
    printf("\n");
}

static void larpino_get(const char *variant) {
    if (!is_safe_name(variant)) {
        printf("  %s\n", retro_err("Invalid model name."));
        return;
    }
    char url[512], dest[1200];
    snprintf(url, sizeof(url), "%s/larpino/%s/model.q4_0.gguf", CDN_BASE, variant);
    snprintf(dest, sizeof(dest), "%s%c%s", get_dev_dir("larpino"), PATH_SEP, variant);
    dir_create(dest);
    strcat(dest, PATH_SEP_STR "model.q4_0.gguf");
    if (!download_file(url, dest)) return;

    printf("  %s\n", retro("Loading model..."));
    larpino_free(g_larpino);
    g_larpino = larpino_load(dest);
    if (larpino_is_loaded(g_larpino)) printf("  %s\n", retro("larpino ready. Use /larpino enable to chat."));
    else printf("  %s\n", retro_err("Failed to load model."));
}

static void cmd_larpino(const char *arg) {
    if (strcmp(arg, "enable") == 0) {
        if (!larpino_is_loaded(g_larpino)) {
            printf("  %s\n", retro_err("No model loaded. Use /get larpino@1b first."));
            return;
        }
        g_larpino_chat = true;
        printf("  %s\n", retro("larpino chat mode enabled. Type anything to chat."));
        printf("  %s\n", retro_dim("Type /larpino disable to exit chat mode."));
    } else if (strcmp(arg, "disable") == 0) {
        g_larpino_chat = false;
        larpino_free(g_larpino);
        g_larpino = NULL;
        printf("  %s\n", retro("larpino disabled."));
    } else if (strcmp(arg, "status") == 0) {
        char buf[256];
        printf("  %s  %s\n", retro("larpino:"), retro_dim(larpino_status(g_larpino, buf, sizeof(buf))));
    } else {
        printf("  %s\n", retro_dim("Usage: /larpino enable | disable | status"));
    }
}

/* ─── Commands ─── */

static void cmd_help(const char *arg);

static void cmd_version(const char *arg) { (void)arg; print_banner(); }

static void cmd_about(const char *arg) {
    (void)arg;
    printf("  %s\n\n%s\n", EMTY_TITLE, BREAD_ART);
    printf("Release: %s\n", EMTY_RELEASE);
    printf("Engineered And Designed by EMTYPYIE\n");
    printf("copyright EMTYPYIE, All Rights Reserved\n\n");
}

static void cmd_get(const char *arg) {
    if (strcmp(arg, "gcc") == 0 || strcmp(arg, "g++") == 0) {
        runtime_install_compiler(arg);
    } else if (strcmp(arg, "python") == 0 || strcmp(arg, "py") == 0) {
        if (runtime_ensure_python())
            printf("  %s %s\n", retro("Local Python ready:"), retro_dim(runtime_python_exe()));
    } else if (strncmp(arg, "larpino@", 8) == 0) {
        larpino_get(arg + 8);
    } else {
        project_get(arg);
    }
}

static void cmd_run(const char *arg) {
    if (!project_run(arg)) printf("  %s %s\n", retro_err("Project not found:"), retro_dim(arg));
}

static void cmd_theme(const char *arg) {
    if (!*arg) {
        printf("  %s %s\n", retro_dim("Current theme:"), retro(theme_current()));
        printf("  %s %s\n", retro_dim("Available:"), retro(theme_list()));
    } else if (theme_save(arg)) {
        printf("  %s %s\n", retro("Theme set to"), retro_accent(arg));
    } else {
        printf("  %s %s\n", retro_err("Invalid theme. Use:"), retro(theme_list()));
    }
}

static void cmd_list(const char *arg)      { (void)arg; project_list(); }
static void cmd_bakafetch(const char *arg) { (void)arg; bakafetch_show(); }
static void cmd_update(const char *arg)    { (void)arg; self_update(); }
static void cmd_clear(const char *arg)     { (void)arg; printf("\033[2J\033[3J\033[H"); }

static void cmd_wiki(const char *arg) {
    (void)arg;
    printf("  %s\n", retro("Opening wiki.emtypyie.in..."));
    open_url("https://wiki.emtypyie.in");
}

static void cmd_changelog(const char *arg) {
    (void)arg;
    printf("  %s\n", retro("Opening changelog..."));
    open_url("https://github.com/emtypyie/Emtypyie.cli/releases");
}

static void cmd_exit(const char *arg) {
    (void)arg;
    printf("  %s\n", retro_dim("System halted."));
    exit(0);
}

/* To add a command, add a row: help and tab completion follow.
 * `params` starting with '<project>' makes the argument mandatory. */
static const struct {
    const char *name;
    void (*run)(const char *arg);
    const char *params;
    const char *help;
} COMMANDS[] = {
    {"help",      cmd_help,         "",          "this screen"},
    {"list",      cmd_list,         "",          "list projects"},
    {"get",       cmd_get,          "<project>", "install a project (or gcc, python, larpino@1b)"},
    {"run",       cmd_run,          "<project>", "run a project (or just /<project>)"},
    {"flash",     project_flash,    "<project>", "re-download latest version"},
    {"info",      project_info,     "<project>", "show project details"},
    {"rm",        project_remove,   "<project>", "delete project files"},
    {"docs",      project_docs,     "<project>", "open project docs"},
    {"issue",     project_issue,    "<project>", "open issue tracker (emtypyie.in/issues)"},
    {"new",       template_handle_command, "<template> <name> [dir]", "create project from template"},
    {"init",      template_handle_command, "<template> <name> [dir]", "alias for /new"},
    {"theme",     cmd_theme,        "<name>",    "change CLI color theme"},
    {"bakafetch", cmd_bakafetch,    "",          "system info with style"},
    {"bf",        cmd_bakafetch,    "",          "shortcut for /bakafetch"},
    {"larpino",   cmd_larpino,      "<cmd>",     "enable|disable|status"},
    {"update",    cmd_update,       "",          "update emtypyie"},
    {"upgrade",   cmd_update,       "",          "update emtypyie (alias)"},
    {"changelog", cmd_changelog,    "",          "what's new"},
    {"version",   cmd_version,      "",          "show version"},
    {"about",     cmd_about,        "",          "about emtypyie"},
    {"wiki",      cmd_wiki,         "",          "open wiki.emtypyie.in"},
    {"clear",     cmd_clear,        "",          "clear screen"},
    {"exit",      cmd_exit,         "",          "quit"},
    {"quit",      cmd_exit,         "",          "quit"},
};
#define COMMAND_COUNT ((int)(sizeof(COMMANDS) / sizeof(COMMANDS[0])))

static void help_line(const char *left, const char *right) {
    char padded[64];
    snprintf(padded, sizeof(padded), "%-32s", left);
    printf("  %s %s\n", retro(padded), retro_dim(right));
}

static void cmd_help(const char *arg) {
    (void)arg;
    printf("\n  %s\n\n", retro_dim("--- Commands ---"));
    for (int i = 0; i < COMMAND_COUNT; i++) {
        char left[64];
        snprintf(left, sizeof(left), "/%s %s", COMMANDS[i].name, COMMANDS[i].params);
        help_line(left, COMMANDS[i].help);
    }
    printf("\n  %s\n\n", retro_dim("--- Project Subcommands ---"));
    help_line("/<project> --upgrade", "upgrade project to latest");
    help_line("/<project> -v", "show project version");
    help_line("/<project> rebuild", "re-download and verify");
    help_line("/<project> verify", "check file integrity");
    help_line("/<project> info", "show project details");
    printf("\n");
}

const char *command_match(const char *prefix, int n) {
    for (int i = 0; i < COMMAND_COUNT; i++) {
        const char *c = COMMANDS[i].name, *p = prefix;
        while (*p && tolower((unsigned char)*p) == *c) { p++; c++; }
        if (!*p && n-- == 0) return COMMANDS[i].name;
    }
    return NULL;
}

void command_run(const char *line) {
    char buf[4096];
    while (isspace((unsigned char)*line)) line++;
    if (*line == '/') line++;
    snprintf(buf, sizeof(buf), "%s", line);
    for (size_t n = strlen(buf); n > 0 && isspace((unsigned char)buf[n - 1]); n--) buf[n - 1] = '\0';

    char *arg = buf;
    while (*arg && !isspace((unsigned char)*arg)) arg++;
    if (*arg) *arg++ = '\0';
    while (isspace((unsigned char)*arg)) arg++;

    for (int i = 0; i < COMMAND_COUNT; i++) {
        if (strcmp(COMMANDS[i].name, buf) != 0) continue;
        if (!*arg && strncmp(COMMANDS[i].params, "<project>", 9) == 0)
            printf("  %s /%s <project>\n", retro_err("Specify a project:"), buf);
        else
            COMMANDS[i].run(arg);
        return;
    }

    /* Not a command: /<project> <subcommand>, or /<project> to run it. */
    if (*arg) {
        project_subcommand(buf, arg);
    } else if (!project_run(buf)) {
        printf("  %s %s\n", retro_err("Unknown command:"), retro_dim(buf));
        printf("  %s\n", retro_dim("Type /help for available commands."));
    }
}
