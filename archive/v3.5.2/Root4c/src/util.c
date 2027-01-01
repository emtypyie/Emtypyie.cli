#include "util.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <shellapi.h>
#include <shlobj.h>
#else
#include <unistd.h>
#endif

bool file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && !(st.st_mode & S_IFDIR);
}

bool dir_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && (st.st_mode & S_IFDIR);
}

static bool make_dir(const char *path) {
#ifdef _WIN32
    return _mkdir(path) == 0 || errno == EEXIST;
#else
    return mkdir(path, 0755) == 0 || errno == EEXIST;
#endif
}

bool dir_create(const char *path) {
    if (dir_exists(path)) return true;
    char buf[1024];
    snprintf(buf, sizeof(buf), "%s", path);
    for (char *p = buf + 1; *p; p++) {
        if (*p != '/' && *p != PATH_SEP) continue;
        char sep = *p;
        *p = '\0';
        if (p[-1] != ':') make_dir(buf);
        *p = sep;
    }
    return make_dir(buf);
}

#ifdef _WIN32
bool dir_remove_recursive(const char *path) {
    char full[MAX_PATH];
    snprintf(full, sizeof(full), "%s\\*", path);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(full, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        snprintf(full, sizeof(full), "%s\\%s", path, fd.cFileName);
        bool is_dir  = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        bool is_link = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
        if (is_dir && is_link) RemoveDirectoryA(full); /* drop the link, keep its target */
        else if (is_dir)       dir_remove_recursive(full);
        else                   DeleteFileA(full);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return RemoveDirectoryA(path) != 0;
}
#else
bool dir_remove_recursive(const char *path) {
    char cmd[2048];
    snprintf(cmd, sizeof(cmd), "rm -rf -- '%s'", path);
    return system(cmd) == 0;
}
#endif

char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    rewind(f);
    char *buf = len < 0 ? NULL : malloc((size_t)len + 1);
    if (buf) buf[fread(buf, 1, (size_t)len, f)] = '\0';
    fclose(f);
    return buf;
}

bool write_file(const char *path, const char *content) {
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    size_t len = strlen(content);
    bool ok = fwrite(content, 1, len, f) == len;
    return fclose(f) == 0 && ok;
}

const char *get_emty_dir(void) {
    static char buf[512];
    if (buf[0]) return buf;
#ifdef _WIN32
    char home[MAX_PATH] = ".";
    SHGetFolderPathA(NULL, CSIDL_PROFILE, NULL, 0, home);
#else
    const char *home = getenv("HOME");
    if (!home) home = "/tmp";
#endif
    snprintf(buf, sizeof(buf), "%s%c.emtypyie", home, PATH_SEP);
    dir_create(buf);
    return buf;
}

const char *get_runtimes_dir(void) {
    static char buf[600];
    if (buf[0]) return buf;
    snprintf(buf, sizeof(buf), "%s%cruntimes", get_emty_dir(), PATH_SEP);
    dir_create(buf);
    return buf;
}

const char *get_dev_dir(const char *name) {
    static char buf[900];
    snprintf(buf, sizeof(buf), "%s%cdev%c%s", get_emty_dir(), PATH_SEP, PATH_SEP, name);
    return buf;
}

const char *get_temp_dir(void) {
    const char *tmp = getenv("TEMP");
    if (!tmp) tmp = getenv("TMP");
    return tmp ? tmp : "/tmp";
}

bool is_safe_name(const char *name) {
    if (!*name || *name == '.' || *name == '-' || strlen(name) > 128) return false;
    for (const char *p = name; *p; p++)
        if (!isalnum((unsigned char)*p) && !strchr("-_.", *p)) return false;
    return true;
}

#ifdef _WIN32
int exec_cmd(const char *cmd, char *out, size_t out_size) {
    if (out_size) out[0] = '\0';

    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = wr;
    PROCESS_INFORMATION pi;

    char cmdline[8192];
    snprintf(cmdline, sizeof(cmdline), "cmd.exe /c %s", cmd);
    BOOL started = CreateProcessA(NULL, cmdline, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
    CloseHandle(wr);
    if (!started) { CloseHandle(rd); return -1; }

    /* Read to the end even when `out` is full, or the child blocks on a full pipe. */
    char chunk[4096];
    DWORD n;
    size_t len = 0;
    while (ReadFile(rd, chunk, sizeof(chunk), &n, NULL) && n > 0) {
        size_t room = out_size ? out_size - 1 - len : 0;
        size_t take = n < room ? n : room;
        memcpy(out + len, chunk, take);
        len += take;
    }
    if (out_size) out[len] = '\0';

    DWORD code = 1;
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(rd);
    return (int)code;
}
#else
int exec_cmd(const char *cmd, char *out, size_t out_size) {
    FILE *fp = popen(cmd, "r");
    if (!fp) return -1;
    size_t len = out_size ? fread(out, 1, out_size - 1, fp) : 0;
    if (out_size) out[len] = '\0';
    char rest[4096];
    while (fread(rest, 1, sizeof(rest), fp) > 0) {}
    return pclose(fp);
}
#endif

bool exec_cmd_silent(const char *cmd) {
    char out[1];
    return exec_cmd(cmd, out, sizeof(out)) == 0;
}

void prepend_path(const char *dir) {
    const char *current = getenv("PATH");
    size_t size = strlen(dir) + (current ? strlen(current) : 0) + 2;
    char *updated = malloc(size);
    if (!updated) return;
    if (current && !strstr(current, dir)) {
#ifdef _WIN32
        snprintf(updated, size, "%s;%s", dir, current);
        _putenv_s("PATH", updated);
#else
        snprintf(updated, size, "%s:%s", dir, current);
        setenv("PATH", updated, 1);
#endif
    }
    free(updated);
}

#ifdef _WIN32
/* Single quotes are doubled inside a PowerShell '...' string. */
static void ps_escape(const char *in, char *out, size_t out_size) {
    size_t j = 0;
    for (; *in && j + 2 < out_size; in++) {
        if (*in == '\'') out[j++] = '\'';
        out[j++] = *in;
    }
    out[j] = '\0';
}
#endif

void add_to_user_path(const char *dir) {
#ifdef _WIN32
    char esc[2048], cmd[4096];
    ps_escape(dir, esc, sizeof(esc));
    snprintf(cmd, sizeof(cmd),
        "powershell -NoProfile -Command \"[Environment]::SetEnvironmentVariable('Path', "
        "'%s;' + [Environment]::GetEnvironmentVariable('Path','User'), 'User')\"", esc);
    exec_cmd_silent(cmd);
#else
    (void)dir;
#endif
}

bool extract_zip(const char *zip_path, const char *dest_dir) {
    char cmd[6144];
    dir_create(dest_dir);
#ifdef _WIN32
    char zip[2048], dest[2048];
    ps_escape(zip_path, zip, sizeof(zip));
    ps_escape(dest_dir, dest, sizeof(dest));
    snprintf(cmd, sizeof(cmd),
        "powershell -NoProfile -Command \"$ErrorActionPreference='Stop'; $ProgressPreference='SilentlyContinue'; "
        "Expand-Archive -LiteralPath '%s' -DestinationPath '%s' -Force\"", zip, dest);
#else
    snprintf(cmd, sizeof(cmd), "unzip -qo '%s' -d '%s'", zip_path, dest_dir);
#endif
    return exec_cmd_silent(cmd);
}

void open_url(const char *url) {
#ifdef _WIN32
    ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
#else
    char cmd[1024];
#ifdef __APPLE__
    snprintf(cmd, sizeof(cmd), "open '%s'", url);
#else
    snprintf(cmd, sizeof(cmd), "xdg-open '%s' >/dev/null 2>&1", url);
#endif
    if (system(cmd) != 0) printf("  Visit: %s\n", url);
#endif
}

bool spawn_detached(const char *path) {
#ifdef _WIN32
    STARTUPINFOA si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    char cmdline[1024];
    snprintf(cmdline, sizeof(cmdline), "\"%s\"", path);
    if (!CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi))
        return false;
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return true;
#else
    (void)path;
    return false;
#endif
}

void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}
