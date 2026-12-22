// MIT. Adapted from steamlink-muos slcrypto.c. See LICENSE.
// Bind the LAN client to the existing Wii U mbedTLS port. Pairing is desktop-only.
#include "slcrypto.h"
#include "util.h"
#include <string.h>
#include <mbedtls/cipher.h>
#include <mbedtls/constant_time.h>
#include <mbedtls/entropy.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>

bool sl_random(void *out, size_t len) {
    mbedtls_entropy_context entropy;
    mbedtls_entropy_init(&entropy);
    int rc = mbedtls_entropy_func(&entropy, out, len);
    mbedtls_entropy_free(&entropy);
    return rc == 0;
}

static int aes_run(const uint8_t *key, size_t size, const uint8_t *iv, bool encrypt,
                   const uint8_t *in, size_t len, uint8_t *out) {
    if (size != 16 && size != 32) return -1;
    const mbedtls_cipher_info_t *info = mbedtls_cipher_info_from_values(
        MBEDTLS_CIPHER_ID_AES, size * 8, iv ? MBEDTLS_MODE_CBC : MBEDTLS_MODE_ECB);
    if (!info) return -1;
    size_t written = 0;
    mbedtls_cipher_context_t c;
    mbedtls_cipher_init(&c);
    int rc = mbedtls_cipher_setup(&c, info);
    if (!rc) rc = mbedtls_cipher_setkey(&c, key, size * 8, encrypt ? MBEDTLS_ENCRYPT : MBEDTLS_DECRYPT);
    if (!rc && iv) rc = mbedtls_cipher_set_padding_mode(&c, MBEDTLS_PADDING_PKCS7);
    if (!rc) rc = mbedtls_cipher_crypt(&c, iv, iv ? 16 : 0, in, len, out, &written);
    mbedtls_cipher_free(&c);
    return rc ? -1 : (int)written;
}

size_t sl_symmetric_encrypt(const uint8_t *key, size_t size, const uint8_t *p, size_t n, uint8_t *out) {
    uint8_t iv[16];
    if (!sl_random(iv, sizeof iv) || aes_run(key, size, NULL, true, iv, 16, out) != 16) return 0;
    int len = aes_run(key, size, iv, true, p, n, out + 16);
    return len < 0 ? 0 : 16 + (size_t)len;
}

int sl_symmetric_decrypt(const uint8_t *key, size_t size, const uint8_t *p, size_t n, uint8_t *out) {
    uint8_t iv[16];
    if (n < 32 || n % 16 || aes_run(key, size, NULL, false, p, 16, iv) != 16) return -1;
    return aes_run(key, size, iv, false, p + 16, n - 16, out);
}

static bool mac(mbedtls_md_type_t type, const uint8_t *key, size_t size, const uint8_t *p,
                size_t n, uint8_t *out) {
    const mbedtls_md_info_t *info = mbedtls_md_info_from_type(type);
    return info && !mbedtls_md_hmac(info, key, size, p, n, out);
}

bool sl_auth_token(const uint8_t *key, size_t size, uint8_t out[32]) {
    static const uint8_t magic[] = "Steam In-Home Streaming";
    return mac(MBEDTLS_MD_SHA256, key, size, magic, sizeof magic - 1, out);
}

size_t sl_encrypt_control(const uint8_t *key, size_t size, uint64_t seq, const uint8_t *p,
                          size_t n, uint8_t *out) {
    uint8_t plain[2048];
    if (n > sizeof plain - 8) return 0;
    put_le64(plain, seq);
    if (n) memcpy(plain + 8, p, n);
    if (!mac(MBEDTLS_MD_MD5, key, size, plain, n + 8, out)) return 0;
    int len = aes_run(key, size, out, true, plain, n + 8, out + 16);
    return len < 0 ? 0 : 16 + (size_t)len;
}

int sl_decrypt_control(const uint8_t *key, size_t size, const uint8_t *p, size_t n, uint64_t *seq,
                       uint8_t *out) {
    uint8_t tag[16];
    if (n < 32 || n > 65536 || n % 16) return -1;
    int len = aes_run(key, size, p, false, p + 16, n - 16, out);
    if (len < 8 || !mac(MBEDTLS_MD_MD5, key, size, out, len, tag) || mbedtls_ct_memcmp(tag, p, 16)) {
        mbedtls_platform_zeroize(out, n - 16);
        return -1;
    }
    *seq = (uint64_t)get_le32(out) | (uint64_t)get_le32(out + 4) << 32;
    memmove(out, out + 8, len - 8);
    return len - 8;
}

int sl_decrypt_zero_iv(const uint8_t *key, size_t size, const uint8_t *p, size_t n, uint8_t *out) {
    static const uint8_t zero[16] = {0};
    if (!n || n % 16) return -1;
    return aes_run(key, size, zero, false, p, n, out);
}
