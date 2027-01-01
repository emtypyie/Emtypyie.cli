#include "theme.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

/* Themes are 24-bit colors: main, dim, accent, warn, err. To add one, add a row. */
typedef struct {
    const char *name;
    unsigned main, dim, accent, warn, err;
} Theme;

static const Theme THEMES[] = {
    {"slate",  0xe2e8f0, 0x64748b, 0x38bdf8, 0xfbbf24, 0xf87171},
    {"green",  0x33ff33, 0x1a7a1a, 0x66ff66, 0xffaa00, 0xff3333},
    {"amber",  0xffb000, 0x805800, 0xffd700, 0xff6600, 0xff2200},
    {"violet", 0xc084fc, 0x7c3aed, 0xa78bfa, 0xfbbf24, 0xf87171},
    {"cyan",   0x22d3ee, 0x0891b2, 0x67e8f9, 0xfbbf24, 0xf87171},
};
#define THEME_COUNT (sizeof(THEMES) / sizeof(THEMES[0]))

static const Theme *current = &THEMES[3]; /* violet */

void theme_enable_console(void) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(out, &mode)) SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
}

static bool theme_set(const char *name) {
    for (size_t i = 0; i < THEME_COUNT; i++) {
        if (strcmp(THEMES[i].name, name) != 0) continue;
        current = &THEMES[i];
        return true;
    }
    return false;
}

static const char *theme_path(void) {
    static char path[600];
    snprintf(path, sizeof(path), "%s%ctheme.txt", get_emty_dir(), PATH_SEP);
    return path;
}

void theme_load(void) {
    char *name = read_file(theme_path());
    if (!name) return;
    name[strcspn(name, "\r\n")] = '\0';
    theme_set(name);
    free(name);
}

bool theme_save(const char *name) { return theme_set(name) && write_file(theme_path(), name); }

const char *theme_current(void) { return current->name; }

const char *theme_list(void) {
    static char buf[128];
    size_t len = 0;
    for (size_t i = 0; i < THEME_COUNT; i++)
        len += (size_t)snprintf(buf + len, sizeof(buf) - len, "%s%s", i ? ", " : "", THEMES[i].name);
    return buf;
}

/* Results live in a ring of buffers, so up to 12 can be used in one printf. */
static const char *ansi(unsigned rgb, const char *text) {
    static char bufs[12][4096];
    static int next = 0;
    char *buf = bufs[next];
    next = (next + 1) % 12;
    snprintf(buf, sizeof(bufs[0]), "\033[38;2;%u;%u;%um%s\033[0m",
             rgb >> 16, (rgb >> 8) & 0xff, rgb & 0xff, text);
    return buf;
}

const char *retro(const char *text)        { return ansi(current->main, text); }
const char *retro_dim(const char *text)    { return ansi(current->dim, text); }
const char *retro_accent(const char *text) { return ansi(current->accent, text); }
const char *retro_warn(const char *text)   { return ansi(current->warn, text); }
const char *retro_err(const char *text)    { return ansi(current->err, text); }
