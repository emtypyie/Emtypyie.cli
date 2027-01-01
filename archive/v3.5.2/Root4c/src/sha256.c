#include "sha256.h"
#include <stdio.h>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>

static bool hash_stream(FILE *f, unsigned char hash[32]) {
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE h = NULL;
    static unsigned char buf[64 * 1024];
    bool ok = BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0))
           && BCRYPT_SUCCESS(BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0));
    size_t n;
    while (ok && (n = fread(buf, 1, sizeof(buf), f)) > 0)
        ok = BCRYPT_SUCCESS(BCryptHashData(h, buf, (ULONG)n, 0));
    ok = ok && !ferror(f) && BCRYPT_SUCCESS(BCryptFinishHash(h, hash, 32, 0));
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}
#else
#include <openssl/evp.h>

static bool hash_stream(FILE *f, unsigned char hash[32]) {
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    static unsigned char buf[64 * 1024];
    bool ok = ctx && EVP_DigestInit_ex(ctx, EVP_sha256(), NULL);
    size_t n;
    while (ok && (n = fread(buf, 1, sizeof(buf), f)) > 0)
        ok = EVP_DigestUpdate(ctx, buf, n);
    ok = ok && !ferror(f) && EVP_DigestFinal_ex(ctx, hash, NULL);
    EVP_MD_CTX_free(ctx);
    return ok;
}
#endif

bool sha256_file(const char *path, char hex[65]) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    unsigned char hash[32];
    bool ok = hash_stream(f, hash);
    fclose(f);
    for (int i = 0; ok && i < 32; i++) snprintf(hex + i * 2, 3, "%02x", hash[i]);
    return ok;
}
