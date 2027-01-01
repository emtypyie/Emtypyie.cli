#include "fetch.h"
#include "theme.h"
#include "util.h"
#include "version.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#else
#include <curl/curl.h>
#endif

/* Receives the body of a 200 response in chunks. Return false to abort. */
typedef bool (*BodySink)(const void *data, size_t len, void *user);

/* Returns the HTTP status, or 0 when the transfer failed. */
#ifdef _WIN32
static int http_get(const char *url, int timeout_sec, BodySink sink, void *user) {
    wchar_t wurl[2048], host[256], path[2048];
    if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048)) return 0;

    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;  uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) return 0;

    int status = 0;
    HINTERNET conn = NULL, req = NULL;
    HINTERNET session = WinHttpOpen(L"" EMTY_AGENT, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!session) return 0;
    int ms = timeout_sec * 1000;
    WinHttpSetTimeouts(session, ms, ms, ms, ms);

    DWORD code = 0, size = sizeof(code);
    if ((conn = WinHttpConnect(session, host, uc.nPort, 0)) &&
        (req = WinHttpOpenRequest(conn, L"GET", path, NULL, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)) &&
        WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(req, NULL) &&
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX)) {
        status = (int)code;
        static const DWORD CHUNK = 64 * 1024;
        char *chunk = status == 200 ? malloc(CHUNK) : NULL;
        while (chunk) {
            DWORD n = 0;
            if (!WinHttpReadData(req, chunk, CHUNK, &n)) { status = 0; break; }
            if (n == 0) break;
            if (!sink(chunk, n, user)) { status = 0; break; }
        }
        free(chunk);
    }

    if (req) WinHttpCloseHandle(req);
    if (conn) WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return status;
}
#else
typedef struct { CURL *curl; BodySink sink; void *user; } CurlBody;

static size_t curl_body(char *data, size_t size, size_t count, void *user) {
    CurlBody *b = user;
    long status = 0;
    curl_easy_getinfo(b->curl, CURLINFO_RESPONSE_CODE, &status);
    return status != 200 || b->sink(data, size * count, b->user) ? size * count : 0;
}

static int http_get(const char *url, int timeout_sec, BodySink sink, void *user) {
    CURL *curl = curl_easy_init();
    if (!curl) return 0;
    CurlBody body = { curl, sink, user };
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, EMTY_AGENT);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, (long)timeout_sec);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, (long)timeout_sec);

    long status = 0;
    if (curl_easy_perform(curl) == CURLE_OK)
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(curl);
    return (int)status;
}
#endif

typedef struct { char *data; size_t len, cap; } Buffer;

static bool buffer_append(const void *data, size_t len, void *user) {
    Buffer *b = user;
    if (b->len + len + 1 > b->cap) {
        size_t cap = (b->len + len + 1) * 2;
        char *grown = realloc(b->data, cap);
        if (!grown) return false;
        b->data = grown;
        b->cap = cap;
    }
    memcpy(b->data + b->len, data, len);
    b->len += len;
    b->data[b->len] = '\0';
    return true;
}

char *fetch_text(const char *url, int timeout_sec, int attempts) {
    for (int i = 0; i < attempts; i++) {
        if (i > 0) sleep_ms(1000);
        Buffer buf = { 0 };
        int status = http_get(url, timeout_sec, buffer_append, &buf);
        if (status == 200) return buf.data;
        free(buf.data);
        if (status >= 400 && status < 500) break; /* retrying will not help */
    }
    return NULL;
}

typedef struct { FILE *file; long long bytes, shown; } Download;

static bool download_write(const void *data, size_t len, void *user) {
    Download *d = user;
    if (fwrite(data, 1, len, d->file) != len) return false;
    d->bytes += (long long)len;
    if (d->bytes - d->shown >= 1024 * 1024) {
        d->shown = d->bytes;
        printf("\r  %.1f MB", d->bytes / 1048576.0);
        fflush(stdout);
    }
    return true;
}

bool download_file(const char *url, const char *dest_path) {
    const char *name = strrchr(url, '/');
    printf("  %s %s\n", retro("Downloading"), retro_dim(name ? name + 1 : url));
    fflush(stdout);

    Download d = { fopen(dest_path, "wb"), 0, 0 };
    if (!d.file) {
        printf("  %s %s\n", retro_err("Cannot write"), retro_dim(dest_path));
        return false;
    }
    int status = http_get(url, 30, download_write, &d);
    bool ok = fclose(d.file) == 0 && status == 200;
    if (d.shown) printf("\r");
    if (ok) {
        printf("  %s (%lld bytes)\n", retro_dim("Saved"), d.bytes);
    } else {
        remove(dest_path);
        if (status) printf("  %s (HTTP %d)\n", retro_err("Download failed"), status);
        else        printf("  %s\n", retro_err("Download failed"));
    }
    return ok;
}
