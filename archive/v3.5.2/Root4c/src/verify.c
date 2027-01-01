#include "verify.h"
#include "sha256.h"
#include "theme.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

static const char *project_path(const char *project, const char *file) {
    static char path[2048];
    snprintf(path, sizeof(path), "%s%c%s", get_dev_dir(project), PATH_SEP, file);
    return path;
}

#define MANIFEST ".emtypyie-manifest.json"

void verify_write_manifest(const char *project, const cJSON *meta) {
    const cJSON *tracked = cJSON_GetObjectItem(cJSON_GetObjectItem(meta, "integrity"), "files");
    if (!cJSON_IsArray(tracked)) return;

    char installed_at[32];
    time_t now = time(NULL);
    strftime(installed_at, sizeof(installed_at), "%Y-%m-%dT%H:%M:%SZ", gmtime(&now));

    cJSON *manifest = cJSON_CreateObject();
    cJSON_AddStringToObject(manifest, "project", project);
    const char *version = cJSON_GetStringValue(cJSON_GetObjectItem(meta, "version"));
    cJSON_AddStringToObject(manifest, "version", version ? version : "");
    cJSON_AddStringToObject(manifest, "installedAt", installed_at);
    cJSON *files = cJSON_AddArrayToObject(manifest, "files");

    const cJSON *entry;
    cJSON_ArrayForEach(entry, tracked) {
        const char *name = cJSON_GetStringValue(cJSON_GetObjectItem(entry, "path"));
        char hash[65];
        struct stat st;
        if (!name) continue;
        const char *path = project_path(project, name);
        if (stat(path, &st) != 0 || !sha256_file(path, hash)) continue;
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "path", name);
        cJSON_AddStringToObject(item, "sha256", hash);
        cJSON_AddNumberToObject(item, "size", (double)st.st_size);
        cJSON_AddItemToArray(files, item);
    }

    char *text = cJSON_Print(manifest);
    if (text) write_file(project_path(project, MANIFEST), text);
    free(text);
    cJSON_Delete(manifest);
}

cJSON *verify_load_manifest(const char *project) {
    char *text = read_file(project_path(project, MANIFEST));
    cJSON *manifest = text ? cJSON_Parse(text) : NULL;
    free(text);
    return manifest;
}

/* What is wrong with a tracked file, or NULL when it is fine. */
static const char *file_problem(const char *path, const cJSON *entry, bool quick) {
    struct stat st;
    if (stat(path, &st) != 0) return "missing";
    if ((double)st.st_size != cJSON_GetNumberValue(cJSON_GetObjectItem(entry, "size"))) return "size mismatch";
    const char *expected = cJSON_GetStringValue(cJSON_GetObjectItem(entry, "sha256"));
    char hash[65];
    if (!quick && expected && (!sha256_file(path, hash) || strcmp(hash, expected) != 0)) return "hash mismatch";
    return NULL;
}

void verify_project(const char *project, bool quick) {
    cJSON *manifest = verify_load_manifest(project);
    if (!manifest) {
        if (!quick) printf("  %s %s: No manifest found. Run /get %s first.\n", retro_warn("⚠"), project, project);
        return;
    }

    int checked = 0, bad = 0;
    const cJSON *entry;
    cJSON_ArrayForEach(entry, cJSON_GetObjectItem(manifest, "files")) {
        const char *name = cJSON_GetStringValue(cJSON_GetObjectItem(entry, "path"));
        if (!name) continue;
        checked++;
        const char *problem = file_problem(project_path(project, name), entry, quick);
        if (!problem) continue;
        if (bad++ == 0) printf("  %s %s: Integrity check FAILED\n", retro_err("✗"), project);
        printf("    %s %s (%s)\n", retro_warn("-"), name, problem);
    }
    cJSON_Delete(manifest);

    if (bad) {
        printf("\n  %s %s has been tampered. Please run /%s rebuild for smooth experience\n",
               retro_warn("⚠"), project, project);
    } else if (!quick) {
        printf("  %s %s: All %d files verified OK\n", retro("✓"), project, checked);
    }
}
