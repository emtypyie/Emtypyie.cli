#include "template.h"
#include "cJSON.h"
#include "fetch.h"
#include "project.h"
#include "theme.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void list_templates(void) {
    printf("\n  %s\n\n", retro_dim("─── Templates ───"));
    printf("  %s  %s\n", retro_accent("python-cli"), retro_dim("Python CLI application with Click"));
    printf("  %s    %s\n", retro_accent("node-cli"), retro_dim("Node.js CLI application with Commander"));
    printf("  %s    %s\n\n", retro_accent("rust-cli"), retro_dim("Rust CLI application with Clap"));
}

/* Replace every occurrence of `var`. Returns a malloc'd string. */
static char *replace_all(const char *text, const char *var, const char *value) {
    size_t var_len = strlen(var), value_len = strlen(value), count = 0;
    for (const char *p = text; (p = strstr(p, var)); p += var_len) count++;

    char *out = malloc(strlen(text) + count * value_len + 1);
    if (!out) return NULL;
    char *q = out;
    for (const char *hit; (hit = strstr(text, var)); text = hit + var_len) {
        memcpy(q, text, (size_t)(hit - text));
        q += hit - text;
        memcpy(q, value, value_len);
        q += value_len;
    }
    strcpy(q, text);
    return out;
}

static void create_file(const char *root, const cJSON *file, const char *name, const char *description) {
    const char *path = cJSON_GetStringValue(cJSON_GetObjectItem(file, "path"));
    const char *content = cJSON_GetStringValue(cJSON_GetObjectItem(file, "content"));
    if (!path || !content) return;

    char full[2048];
    snprintf(full, sizeof(full), "%s/%s", root, path);
    char *slash = strrchr(full, '/');
    *slash = '\0';
    dir_create(full);
    *slash = '/';

    char *named = replace_all(content, "{{name}}", name);
    char *text = named ? replace_all(named, "{{description}}", description) : NULL;
    bool ok = text && write_file(full, text);
    free(text);
    free(named);
#ifndef _WIN32
    if (ok && cJSON_IsTrue(cJSON_GetObjectItem(file, "executable"))) chmod(full, 0755);
#endif
    printf("  %s %s\n", ok ? retro_dim("Created") : retro_warn("Failed to create"), path);
}

static void create_project(const char *template_name, const char *name, const char *dir) {
    if (!is_safe_name(template_name) || !is_safe_name(name)) {
        printf("  %s\n", retro_err("Names may only contain letters, digits, '-', '_' and '.'"));
        return;
    }
    char root[1024];
    snprintf(root, sizeof(root), "%s/%s", dir ? dir : ".", name);
    if (dir_exists(root)) {
        printf("  %s %s\n", retro_err("Directory already exists:"), root);
        return;
    }

    char url[512];
    snprintf(url, sizeof(url), "%s/templates/%s/metadata.json", CDN_BASE, template_name);
    char *body = fetch_text(url, 10, 3);
    cJSON *meta = body ? cJSON_Parse(body) : NULL;
    free(body);
    if (!meta) {
        printf("  %s %s\n", retro_err("Could not fetch template:"), template_name);
        return;
    }

    printf("  %s %s from %s...\n", retro("Creating"), retro_accent(name), retro_accent(template_name));
    dir_create(root);
    const char *description = cJSON_GetStringValue(cJSON_GetObjectItem(meta, "description"));
    const cJSON *file;
    cJSON_ArrayForEach(file, cJSON_GetObjectItem(meta, "files"))
        create_file(root, file, name, description ? description : "");

    const char *post_create = cJSON_GetStringValue(cJSON_GetObjectItem(meta, "postCreate"));
    if (post_create && *post_create) {
        printf("  %s\n", retro_dim("Running post-create script..."));
        fflush(stdout);
        char cmd[3072];
        snprintf(cmd, sizeof(cmd), "cd \"%s\" && %s", root, post_create);
        if (system(cmd) == 0) printf("  %s\n", retro("Post-create completed."));
        else printf("  %s\n", retro_warn("Post-create had issues (see above)."));
    }
    printf("\n  %s Project created at %s\n\n", retro("✓"), retro_accent(root));
    cJSON_Delete(meta);
}

void template_handle_command(const char *args) {
    char copy[2048];
    snprintf(copy, sizeof(copy), "%s", args);
    char *template_name = strtok(copy, " \t");

    /* The older "/new create <template> <name>" form still works. */
    if (template_name && (strcmp(template_name, "create") == 0 || strcmp(template_name, "init") == 0))
        template_name = strtok(NULL, " \t");
    if (!template_name || strcmp(template_name, "list") == 0) {
        list_templates();
        return;
    }
    char *name = strtok(NULL, " \t");
    char *dir = strtok(NULL, " \t");
    if (name) create_project(template_name, name, dir);
    else printf("  %s /new <template> <project-name> [target-dir]\n", retro_err("Usage:"));
}
