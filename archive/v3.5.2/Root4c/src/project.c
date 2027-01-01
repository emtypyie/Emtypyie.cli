#include "project.h"
#include "cJSON.h"
#include "fetch.h"
#include "runtime.h"
#include "sha256.h"
#include "theme.h"
#include "util.h"
#include "verify.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Project metadata comes from <CDN_BASE>/<name>/metadata.json. */

/* String member, or "" when it is absent or not a string. */
static const char *str(const cJSON *obj, const char *key) {
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItem(obj, key));
    return value ? value : "";
}

static cJSON *fetch_json(const char *path) {
    char url[512];
    snprintf(url, sizeof(url), "%s/%s", CDN_BASE, path);
    char *body = fetch_text(url, 10, 3);
    cJSON *json = body ? cJSON_Parse(body) : NULL;
    free(body);
    return json;
}

static bool check_name(const char *name) {
    if (is_safe_name(name)) return true;
    printf("  %s\n", retro_err("Invalid project name."));
    return false;
}

/* Metadata for a project, or NULL after telling the user it was not found. */
static cJSON *fetch_meta(const char *name) {
    if (!check_name(name)) return NULL;
    char path[256];
    snprintf(path, sizeof(path), "%s/metadata.json", name);
    cJSON *meta = fetch_json(path);
    if (!meta) printf("  %s %s\n", retro_err("Project not found:"), retro_dim(name));
    return meta;
}

void project_list(void) {
    printf("\n");
    cJSON *root = fetch_json("meta.json");
    if (!root) {
        printf("  %s\n\n", retro_dim("(Could not fetch project list)"));
        return;
    }
    /* Either a bare array or {"projects": [...]}; entries are names or objects. */
    const cJSON *projects = cJSON_IsArray(root) ? root : cJSON_GetObjectItem(root, "projects");
    printf("  %s\n", retro_accent("Available projects:"));
    const cJSON *entry;
    cJSON_ArrayForEach(entry, projects) {
        const char *name = cJSON_IsString(entry) ? entry->valuestring : str(entry, "name");
        char padded[64];
        snprintf(padded, sizeof(padded), "%-12s", name);
        printf("  %s  %-8s %s\n", retro_accent(padded), str(entry, "version"), retro_dim(str(entry, "description")));
    }
    cJSON_Delete(root);
    printf("\n");
}

static void print_field(const char *label, const char *value) {
    if (*value) printf("  %s %s\n", retro_accent(label), retro_dim(value));
}

void project_info(const char *name) {
    printf("\n");
    cJSON *meta = fetch_meta(name);
    if (!meta) return;
    print_field("Name:       ", str(meta, "name"));
    print_field("Version:    ", str(meta, "version"));
    print_field("Description:", str(meta, "description"));
    print_field("Repo:       ", str(meta, "repo"));
    cJSON_Delete(meta);
    printf("\n");
}

static const char *python_command(void) {
    static char cmd[1100];
    if (runtime_ensure_python()) snprintf(cmd, sizeof(cmd), "\"%s\"", runtime_python_exe());
#ifdef _WIN32
    else snprintf(cmd, sizeof(cmd), "py -3");
#else
    else snprintf(cmd, sizeof(cmd), "python3");
#endif
    return cmd;
}

/* system() for a command line that starts with a quoted path. cmd.exe strips
 * the outermost quotes, so it needs an extra pair around the whole line. */
static int run_command(const char *cmd) {
#ifdef _WIN32
    char wrapped[4096];
    snprintf(wrapped, sizeof(wrapped), "\"%s\"", cmd);
    return system(wrapped);
#else
    return system(cmd);
#endif
}

/* Install requirements.txt, once per version of that file. */
static void install_requirements(const char *dev_dir) {
    char req[1024], stamp[1024], hash[65];
    snprintf(req, sizeof(req), "%s%crequirements.txt", dev_dir, PATH_SEP);
    snprintf(stamp, sizeof(stamp), "%s%c.emtypyie-deps", dev_dir, PATH_SEP);
    if (!sha256_file(req, hash)) return;

    char *done = read_file(stamp);
    bool current = done && strcmp(done, hash) == 0;
    free(done);
    if (current) return;

    printf("  %s\n", retro_dim("Installing Python dependencies..."));
    char cmd[2400];
    snprintf(cmd, sizeof(cmd), "%s -m pip install -r \"%s\" -q", python_command(), req);
    if (run_command(cmd) == 0) {
        write_file(stamp, hash);
        printf("  %s\n", retro("Dependencies installed."));
    } else {
        printf("  %s\n", retro_warn("pip install had issues (see above)."));
    }
}

static bool install_package(const char *manager, const char *cmd) {
    printf("  %s %s: %s\n", retro_dim("Installing via"), manager, retro(cmd));
    if (strcmp(manager, "pypi") == 0) runtime_ensure_python();
    bool ok = system(cmd) == 0;
    printf("  %s %s\n", manager, ok ? retro("package installed successfully.") : retro_err("install failed."));
    return ok;
}

static bool install_download(const char *name, const cJSON *meta) {
    const char *url = str(meta, "download");
    const char *file = str(meta, "filename");
    if (!*file) {
        const char *base = strrchr(url, '/');
        file = base && base[1] ? base + 1 : "download.bin";
    }
    const char *dev_dir = get_dev_dir(name);
    char dest[2048];
    snprintf(dest, sizeof(dest), "%s%c%s", dev_dir, PATH_SEP, file);
    dir_create(dev_dir);
    if (!download_file(url, dest)) return false;

    if (strstr(url, ".zip")) {
        printf("  %s\n", retro("Extracting..."));
        bool ok = extract_zip(dest, dev_dir);
        remove(dest);
        if (!ok) {
            dir_remove_recursive(dev_dir);
            printf("  %s %s\n", retro_err("Failed to install:"), retro_dim(name));
            return false;
        }
    }
    install_requirements(dev_dir);
    return true;
}

static bool install(const char *name, const cJSON *meta) {
    print_field("Version:", str(meta, "version"));
    print_field("Repo:   ", str(meta, "repo"));

    /* A package manager this CLI can drive wins over a direct download. */
    const char *managers[] = { "npm", "pypi", "cargo" };
    const cJSON *available = cJSON_GetObjectItem(meta, "packageManagers");
    const char *manager = NULL, *cmd = "";
    for (int i = 0; i < 3 && !*cmd; i++) {
        manager = managers[i];
        cmd = str(cJSON_GetObjectItem(available, manager), "installCmd");
    }

    if (*cmd) {
        if (!install_package(manager, cmd)) return false;
    } else if (*str(meta, "download")) {
        if (!install_download(name, meta)) return false;
        printf("  %s %s %s\n", retro_accent(name), retro_dim("installed to"), retro_dim(get_dev_dir(name)));
    } else {
        printf("  %s %s\n", retro_accent(name), retro_dim("(meta only, nothing to download)"));
        return true;
    }
    dir_create(get_dev_dir(name));
    verify_write_manifest(name, meta);
    if (*str(meta, "description")) printf("\n  %s\n", retro_dim(str(meta, "description")));
    return true;
}

void project_get(const char *name) {
    printf("\n");
    cJSON *meta = fetch_meta(name);
    if (meta) install(name, meta);
    cJSON_Delete(meta);
    printf("\n");
}

/* Delete the local copy and install again. */
static bool reinstall(const char *name, const cJSON *meta) {
    if (dir_exists(get_dev_dir(name))) {
        dir_remove_recursive(get_dev_dir(name));
        printf("  %s\n", retro_dim("Removed old files."));
    }
    return install(name, meta);
}

void project_flash(const char *name) {
    cJSON *meta = fetch_meta(name);
    if (meta) reinstall(name, meta);
    cJSON_Delete(meta);
    printf("\n");
}

void project_remove(const char *name) {
    if (!check_name(name)) return;
    const char *dev_dir = get_dev_dir(name);
    if (!dir_exists(dev_dir)) {
        printf("  %s %s\n", retro_dim("No local files found for"), retro_accent(name));
    } else if (dir_remove_recursive(dev_dir)) {
        printf("  %s %s\n", retro_accent(name), retro_dim("removed."));
    } else {
        printf("  %s %s\n", retro_err("Some files could not be removed from"), retro_dim(dev_dir));
    }
}

static void open_page(const char *label, const char *base, const char *name) {
    if (!check_name(name)) return;
    char url[512];
    snprintf(url, sizeof(url), "%s/%s", base, name);
    printf("  %s %s\n", retro(label), retro_accent(name));
    open_url(url);
}

void project_docs(const char *name)  { open_page("Opening docs for", "https://wiki.emtypyie.in/docs", name); }
void project_issue(const char *name) { open_page("Opening issues for", "https://emtypyie.in/issues", name); }

bool project_run(const char *name) {
    if (!is_safe_name(name)) return false;
    char path[256];
    snprintf(path, sizeof(path), "%s/metadata.json", name);
    cJSON *meta = fetch_json(path);
    if (!meta) return false;

    const char *target = str(meta, "run");
    if (!*target) target = str(meta, "filename");
    char run_path[2048];
    snprintf(run_path, sizeof(run_path), "%s%c%s", get_dev_dir(name), PATH_SEP, target);

    if (!*target) {
        printf("  %s %s\n", retro_err("Project has no run target:"), retro_dim(name));
    } else if (!file_exists(run_path)) {
        printf("  %s %s %s\n", retro_err("Project not installed."), retro_dim("Run /get"), retro_accent(name));
    } else {
        verify_project(name, true);
        install_requirements(get_dev_dir(name));

        char cmd[3400];
        const char *ext = strrchr(target, '.');
        if (ext && strcmp(ext, ".py") == 0)
            snprintf(cmd, sizeof(cmd), "%s \"%s\"", python_command(), run_path);
        else if (ext && strcmp(ext, ".sh") == 0)
            snprintf(cmd, sizeof(cmd), "sh \"%s\"", run_path);
        else
            snprintf(cmd, sizeof(cmd), "\"%s\"", run_path);

        printf("\n");
        fflush(stdout);
        int rc = run_command(cmd);
        printf("\n");
        if (rc != 0) printf("  %s (exit code %d)\n", retro_err("Project exited with error:"), rc);
    }
    cJSON_Delete(meta);
    return true;
}

/* ─── Project subcommands ─── */

static void upgrade(const char *name, const cJSON *meta) {
    cJSON *manifest = verify_load_manifest(name);
    const char *current = manifest ? str(manifest, "version") : "unknown";
    const char *latest = str(meta, "version");

    if (strcmp(current, latest) == 0) {
        printf("  %s Already at latest version (%s)\n", retro("✓"), current);
    } else {
        printf("  %s Update available: %s ---> %s\n", retro_warn("⚠"), current, latest);
        if (reinstall(name, meta)) printf("  %s Upgraded to %s\n", retro("✓"), latest);
    }
    cJSON_Delete(manifest);
}

static void show_version(const char *name, const cJSON *meta) {
    printf("\n  %s\n", retro_accent(name));
    cJSON *manifest = verify_load_manifest(name);
    if (manifest) {
        print_field("Version:  ", str(manifest, "version"));
        print_field("Installed:", str(manifest, "installedAt"));
        cJSON_Delete(manifest);
    } else {
        printf("  %s\n", retro_dim("Not installed."));
    }
    print_field("Latest:   ", str(meta, "version"));

    const cJSON *managers = cJSON_GetObjectItem(meta, "packageManagers");
    if (managers && managers->child) printf("\n  %s\n", retro_dim("Package Managers:"));
    const cJSON *pm;
    cJSON_ArrayForEach(pm, managers)
        printf("  %s %s %s\n", retro_dim(pm->string), retro(str(pm, "installCmd")), retro_dim(str(pm, "version")));
    printf("\n");
}

void project_subcommand(const char *name, const char *sub) {
    if (!check_name(name)) return;
    if (strcmp(sub, "verify") == 0) { verify_project(name, false); return; }
    if (strcmp(sub, "info") == 0)   { project_info(name); return; }
    if (strcmp(sub, "deps") == 0 || strncmp(sub, "deps ", 5) == 0) {
        printf("  %s\n", retro_dim("deps is only available in the npm version: npm install -g emtypyie-cli"));
        return;
    }

    bool is_upgrade = strcmp(sub, "--upgrade") == 0;
    bool is_version = strcmp(sub, "-v") == 0 || strcmp(sub, "--version") == 0;
    if (!is_upgrade && !is_version && strcmp(sub, "rebuild") != 0) {
        printf("  %s %s\n", retro_err("Unknown subcommand:"), sub);
        printf("  %s\n", retro_dim("Available: --upgrade, -v, rebuild, verify, deps, info"));
        return;
    }

    cJSON *meta = fetch_meta(name);
    if (!meta) return;
    if (is_upgrade) {
        upgrade(name, meta);
    } else if (is_version) {
        show_version(name, meta);
    } else {
        printf("  %s %s...\n", retro("Rebuilding"), retro_accent(name));
        if (reinstall(name, meta)) printf("  %s Rebuild complete!\n\n", retro("✓"));
    }
    cJSON_Delete(meta);
}
