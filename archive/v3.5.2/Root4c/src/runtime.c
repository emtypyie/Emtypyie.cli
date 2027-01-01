#include "runtime.h"
#include "fetch.h"
#include "theme.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W64DEVKIT_URL "https://github.com/skeeto/w64devkit/releases/download/v2.8.0/w64devkit-x64-2.8.0.7z.exe"
#define SEVENZ_URL "https://www.7-zip.org/a/7zr.exe"

#define PYTHON_VERSION "3.12.8"
#define PYTHON_EMBED_URL "https://www.python.org/ftp/python/" PYTHON_VERSION "/python-" PYTHON_VERSION "-embed-amd64.zip"
#define GET_PIP_URL "https://bootstrap.pypa.io/get-pip.py"

#ifdef _WIN32
void runtime_install_compiler(const char *name) {
    printf("\n");
    char found[512], cmd[3200];
    snprintf(cmd, sizeof(cmd), "where %s", name);
    if (exec_cmd(cmd, found, sizeof(found)) == 0) {
        found[strcspn(found, "\r\n")] = '\0';
        printf("  %s %s %s\n\n", retro_accent(name), retro_dim("already installed at"), retro_dim(found));
        return;
    }

    char sevenz[1024], archive[1024], bin[1024];
    snprintf(sevenz, sizeof(sevenz), "%s\\7zr.exe", get_temp_dir());
    snprintf(archive, sizeof(archive), "%s\\w64devkit.7z.exe", get_temp_dir());
    snprintf(bin, sizeof(bin), "%s\\w64devkit\\bin", get_runtimes_dir());

    if (download_file(SEVENZ_URL, sevenz) && download_file(W64DEVKIT_URL, archive)) {
        printf("  %s\n", retro("Extracting w64devkit..."));
        snprintf(cmd, sizeof(cmd), "\"\"%s\" x \"%s\" -o\"%s\" -y\"", sevenz, archive, get_runtimes_dir());
        exec_cmd_silent(cmd);
        if (dir_exists(bin)) {
            add_to_user_path(bin);
            prepend_path(bin);
            printf("\n  %s %s\n", retro_accent(name), retro_dim("installed successfully!"));
            printf("  %s\n", retro_dim("Other open terminals need a restart to see it."));
        } else {
            printf("  %s\n", retro_err("Extraction failed."));
        }
    }
    remove(sevenz);
    remove(archive);
    printf("\n");
}
#else
void runtime_install_compiler(const char *name) {
    (void)name;
    printf("\n  %s\n", retro_err("Runtime installer is Windows-only."));
    printf("  %s\n\n", retro_dim("Use your system package manager (apt, pacman, brew, etc.)"));
}
#endif

/* ─── Local Python runtime ───
 * Isolated under ~/.emtypyie/runtimes/python: no installer, no registry, and
 * no PATH changes outside this process. */

static const char *python_dir(void) {
    static char dir[700];
    snprintf(dir, sizeof(dir), "%s%cpython", get_runtimes_dir(), PATH_SEP);
    return dir;
}

const char *runtime_python_exe(void) {
    static char exe[800];
#ifdef _WIN32
    snprintf(exe, sizeof(exe), "%s\\python.exe", python_dir());
#else
    snprintf(exe, sizeof(exe), "%s/bin/python3", python_dir());
#endif
    return exe;
}

#ifdef _WIN32
static void bootstrap_pip(void) {
    char script[1024], cmd[2400];
    snprintf(script, sizeof(script), "%s\\get-pip.py", get_temp_dir());
    if (!download_file(GET_PIP_URL, script)) return;
    snprintf(cmd, sizeof(cmd), "\"\"%s\" \"%s\" --no-warn-script-location --disable-pip-version-check\"",
             runtime_python_exe(), script);
    exec_cmd_silent(cmd);
    remove(script);
}

/* The embeddable build disables site-packages by default. */
static void enable_site_packages(void) {
    char pth[1024];
    snprintf(pth, sizeof(pth), "%s\\python312._pth", python_dir());
    char *text = read_file(pth);
    if (!text) return;
    char *disabled = strstr(text, "#import site");
    if (disabled) {
        *disabled = ' ';
        write_file(pth, text);
    }
    free(text);
}

static bool install_python(void) {
    char zip[1024];
    snprintf(zip, sizeof(zip), "%s\\python-embed.zip", get_temp_dir());
    if (!download_file(PYTHON_EMBED_URL, zip)) return false;
    if (dir_exists(python_dir())) dir_remove_recursive(python_dir());
    bool ok = extract_zip(zip, python_dir());
    remove(zip);
    if (!ok) return false;
    enable_site_packages();
    bootstrap_pip();
    return true;
}
#else
static bool install_python(void) {
    char cmd[1024];
    if (dir_exists(python_dir())) dir_remove_recursive(python_dir());
    snprintf(cmd, sizeof(cmd), "python3 -m venv '%s'", python_dir());
    return system(cmd) == 0;
}
#endif

bool runtime_ensure_python(void) {
    static bool ready = false;
    if (ready) return true;

    if (!file_exists(runtime_python_exe())) {
        printf("  %s\n", retro("Setting up local Python (isolated)..."));
        if (!install_python() || !file_exists(runtime_python_exe())) {
            printf("  %s\n", retro_warn("Local Python setup failed; CLI continues without it."));
            return false;
        }
        printf("  %s %s\n", retro("Local Python ready:"), retro_dim(python_dir()));
    }

    char scripts[800];
#ifdef _WIN32
    char pip[900];
    snprintf(scripts, sizeof(scripts), "%s\\Scripts", python_dir());
    snprintf(pip, sizeof(pip), "%s\\pip.exe", scripts);
    if (!file_exists(pip)) bootstrap_pip();
    prepend_path(python_dir());
#else
    snprintf(scripts, sizeof(scripts), "%s/bin", python_dir());
#endif
    prepend_path(scripts);
    ready = true;
    return true;
}
