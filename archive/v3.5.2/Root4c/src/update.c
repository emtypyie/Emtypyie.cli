#include "update.h"
#include "cJSON.h"
#include "fetch.h"
#include "runtime.h"
#include "theme.h"
#include "util.h"
#include "version.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

#ifndef RELEASE_URL
#define RELEASE_URL "https://api.github.com/repos/emtypyie/Emtypyie.cli/releases/latest"
#endif
#define CHECK_INTERVAL_MS (24.0 * 60 * 60 * 1000)

/* True when dotted version `a` is newer than `b`: 3.10.0 > 3.5.1. */
static bool is_newer(const char *a, const char *b) {
    a += strspn(a, "vV");
    b += strspn(b, "vV");
    while (*a || *b) {
        char *end_a, *end_b;
        long na = strtol(a, &end_a, 10), nb = strtol(b, &end_b, 10);
        if (na != nb) return na > nb;
        if (*end_a != '.' && *end_b != '.') return false;
        a = *end_a == '.' ? end_a + 1 : "";
        b = *end_b == '.' ? end_b + 1 : "";
    }
    return false;
}

static cJSON *fetch_release(int timeout_sec, int attempts) {
    char *body = fetch_text(RELEASE_URL, timeout_sec, attempts);
    cJSON *release = body ? cJSON_Parse(body) : NULL;
    free(body);
    return release;
}

/* ─── Background check ─── */

static char g_latest[32];       /* written by the checker, read once it has finished */
static char g_cache_path[600];
static bool g_started, g_reported;

static void write_cache(void) {
    char json[128];
    snprintf(json, sizeof(json), "{\"checkedAt\":%.0f,\"latest\":\"%s\"}", (double)time(NULL) * 1000.0, g_latest);
    write_file(g_cache_path, json);
}

static void set_latest(const char *version) {
    /* Goes into a hand-written JSON string, so accept version characters only. */
    version += strspn(version, "vV");
    size_t len = strspn(version, "0123456789.");
    if (len < sizeof(g_latest)) snprintf(g_latest, sizeof(g_latest), "%.*s", (int)len, version);
}

static void run_check(void) {
    cJSON *release = fetch_release(3, 1);
    const char *tag = cJSON_GetStringValue(cJSON_GetObjectItem(release, "tag_name"));
    if (tag) {
        set_latest(tag);
        write_cache();
    }
    cJSON_Delete(release);
}

#ifdef _WIN32
static HANDLE g_thread;
static DWORD WINAPI check_thread(LPVOID arg) { (void)arg; run_check(); return 0; }
static void start_thread(void) { g_thread = CreateThread(NULL, 0, check_thread, NULL, 0, NULL); }
static bool thread_finished(int wait_ms) {
    return !g_thread || WaitForSingleObject(g_thread, (DWORD)wait_ms) == WAIT_OBJECT_0;
}
#else
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static bool g_running;
static void *check_thread(void *arg) {
    (void)arg;
    run_check();
    pthread_mutex_lock(&g_lock);
    g_running = false;
    pthread_mutex_unlock(&g_lock);
    return NULL;
}
static void start_thread(void) {
    pthread_t thread;
    g_running = true;
    if (pthread_create(&thread, NULL, check_thread, NULL) == 0) pthread_detach(thread);
    else g_running = false;
}
static bool thread_finished(int wait_ms) {
    for (;;) {
        pthread_mutex_lock(&g_lock);
        bool running = g_running;
        pthread_mutex_unlock(&g_lock);
        if (!running) return true;
        if (wait_ms <= 0) return false;
        sleep_ms(20);
        wait_ms -= 20;
    }
}
#endif

void update_check_start(void) {
    snprintf(g_cache_path, sizeof(g_cache_path), "%s%cupdate-check.json", get_emty_dir(), PATH_SEP);
    g_started = true;

    char *text = read_file(g_cache_path);
    cJSON *cache = text ? cJSON_Parse(text) : NULL;
    free(text);
    const char *latest = cJSON_GetStringValue(cJSON_GetObjectItem(cache, "latest"));
    if (latest) set_latest(latest);
    const cJSON *checked_at = cJSON_GetObjectItem(cache, "checkedAt");
    double age = (double)time(NULL) * 1000.0 - (cJSON_IsNumber(checked_at) ? checked_at->valuedouble : 0);
    cJSON_Delete(cache);
    /* A second of slack, because the npm CLI stores milliseconds. */
    if (age >= -1000 && age < CHECK_INTERVAL_MS) return;

    write_cache(); /* stamp it now, so working offline is not slowed down by every command */
    start_thread();
}

void update_check_notice(int wait_ms) {
    if (!g_started || g_reported || !thread_finished(wait_ms)) return;
    g_reported = true;
    if (!is_newer(g_latest, EMTY_VERSION)) return;
    printf("\n  %s\n", retro_warn("A new Version Of Emtypyie.cli is Available"));
    printf("  %s %s ---> %s\n", retro_dim("Current:"), retro("v" EMTY_VERSION), retro(g_latest));
    printf("  %s\n\n", retro_dim("Run emtypyie --upgrade to update and restart"));
}

/* ─── Self-update ─── */

static bool fail(const char *message) {
    printf("  %s\n", retro_err(message));
    return false;
}

#ifdef _WIN32
#include "sha256.h"

#define ASSET_PREFIX "emtypyie-cli-native-windows-x64-"

static bool ends_with(const char *s, const char *suffix) {
    size_t n = strlen(s), m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

/* Download URL of the release asset <prefix>...<suffix>, or NULL. */
static const char *find_asset(const cJSON *release, const char *prefix, const char *suffix) {
    const cJSON *asset;
    cJSON_ArrayForEach(asset, cJSON_GetObjectItem(release, "assets")) {
        const char *name = cJSON_GetStringValue(cJSON_GetObjectItem(asset, "name"));
        if (name && strncmp(name, prefix, strlen(prefix)) == 0 && ends_with(name, suffix))
            return cJSON_GetStringValue(cJSON_GetObjectItem(asset, "browser_download_url"));
    }
    return NULL;
}

/* Where the exe that an update replaced is parked until the next launch. */
static bool exe_paths(char self[MAX_PATH], char old[MAX_PATH + 8]) {
    DWORD len = GetModuleFileNameA(NULL, self, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return false;
    snprintf(old, MAX_PATH + 8, "%s.old", self);
    return true;
}

void update_cleanup(void) {
    char self[MAX_PATH], old[MAX_PATH + 8];
    if (exe_paths(self, old)) DeleteFileA(old);
}

/* Swap the running exe for the one in the release zip. */
static bool install_release(const cJSON *release, const char *dir) {
    const char *zip_url = find_asset(release, ASSET_PREFIX, ".zip");
    const char *sum_url = find_asset(release, ASSET_PREFIX, ".zip.sha256");
    if (!zip_url || !sum_url) return fail("No native asset found in latest release");

    char zip[1200], fresh[1200], self[MAX_PATH], old[MAX_PATH + 8], hash[65];
    snprintf(zip, sizeof(zip), "%s\\update.zip", dir);
    snprintf(fresh, sizeof(fresh), "%s\\emtypyie.exe", dir);
    if (!download_file(zip_url, zip)) return false;

    char *expected = fetch_text(sum_url, 15, 3);
    bool intact = expected && sha256_file(zip, hash) && _strnicmp(expected, hash, 64) == 0;
    free(expected);
    if (!intact) return fail("Update does not match its published checksum; not installing it");
    if (!extract_zip(zip, dir) || !file_exists(fresh)) return fail("Updated executable not found");

    if (!exe_paths(self, old)) return fail("Could not locate the running executable");

    /* Windows will not overwrite a running exe, but it does allow renaming it. */
    if (!MoveFileExA(self, old, MOVEFILE_REPLACE_EXISTING))
        return fail("Could not replace the executable (try running as administrator)");
    if (!CopyFileA(fresh, self, FALSE)) {
        MoveFileExA(old, self, 0);
        return fail("Could not install the new executable; kept the current one");
    }
    return spawn_detached(self) || fail("Updated. Start emtypyie again to use the new version.");
}
#else
void update_cleanup(void) {}
#endif

bool self_update(void) {
    runtime_ensure_python();
    printf("  %s\n", retro("Checking for updates..."));
    cJSON *release = fetch_release(15, 3);
    const char *tag = cJSON_GetStringValue(cJSON_GetObjectItem(release, "tag_name"));
    bool ok = false;
    if (!tag) {
        fail("Could not reach update server");
    } else if (!is_newer(tag, EMTY_VERSION)) {
        printf("  %s %s\n", retro_dim("Already up to date"), retro_dim(tag));
    } else {
        printf("  %s %s\n", retro_dim("Latest:"), retro(tag));
#ifdef _WIN32
        char dir[1024];
        snprintf(dir, sizeof(dir), "%s\\_emtypyie_update", get_temp_dir());
        dir_create(dir);
        ok = install_release(release, dir);
        dir_remove_recursive(dir);
        if (ok) printf("  %s %s\n", retro("Restarting with"), retro(tag));
#else
        printf("  %s\n", retro_dim("Self-update is Windows-only. Use: npm install -g emtypyie-cli"));
#endif
    }
    cJSON_Delete(release);
    if (ok) exit(0);
    return false;
}
