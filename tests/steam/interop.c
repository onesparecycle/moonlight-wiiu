// MIT. Verify the two library adapters exchange normal synthetic messages.
#include "slcrypto.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
size_t desktop_symmetric_encrypt(const uint8_t *,size_t,const uint8_t *,size_t,uint8_t *);
int desktop_symmetric_decrypt(const uint8_t *,size_t,const uint8_t *,size_t,uint8_t *);
size_t desktop_encrypt_control(const uint8_t *,size_t,uint64_t,const uint8_t *,size_t,uint8_t *);
int desktop_decrypt_control(const uint8_t *,size_t,const uint8_t *,size_t,uint64_t *,uint8_t *);
bool desktop_auth_token(const uint8_t *,size_t,uint8_t *);

int main(void) {
    uint8_t key[32], body[256], wire[320], decoded[320];
    memset(key, 0x5a, sizeof key);
    for (unsigned i=0; i<sizeof body; i++) body[i] = (uint8_t)i;
    const uint64_t id = 0x12345678abcdeULL;
    for (size_t n=16; n<=32; n*=2) {
        assert(desktop_auth_token(key,n,wire) && sl_auth_token(key,n,decoded));
        assert(!memcmp(wire,decoded,32));
        for (int len=1; len<=256; len+=5) {
            uint64_t seq = 0;
            size_t bytes = desktop_symmetric_encrypt(key,n,body,len,wire);
            assert(bytes && sl_symmetric_decrypt(key,n,wire,bytes,decoded)==len);
            assert(!memcmp(body,decoded,len));
            bytes = sl_symmetric_encrypt(key,n,body,len,wire);
            assert(bytes && desktop_symmetric_decrypt(key,n,wire,bytes,decoded)==len);
            assert(!memcmp(body,decoded,len));
            bytes = desktop_encrypt_control(key,n,id,body,len,wire);
            assert(bytes && sl_decrypt_control(key,n,wire,bytes,&seq,decoded)==len);
            assert(seq==id && !memcmp(body,decoded,len));
            seq=0;
            bytes = sl_encrypt_control(key,n,id,body,len,wire);
            assert(bytes && desktop_decrypt_control(key,n,wire,bytes,&seq,decoded)==len);
            assert(seq==id && !memcmp(body,decoded,len));
        }
    }
    puts("PASS OpenSSL and mbedTLS exchange LAN and control messages both ways");
}
