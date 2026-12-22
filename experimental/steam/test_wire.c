// Fixed vectors for the exact muOS revision selected in upstream.commit.
// These test the byte representation, independently of the host's endianness.
#include "pb.h"
#include "util.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t bytes[10] = {0};
    const uint8_t le[] = {0, 0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0};
    put_le64(bytes + 1, UINT64_C(0x0102030405060708));
    assert(memcmp(bytes, le, sizeof(le)) == 0);
    assert(get_le16(bytes + 1) == 0x0708);
    assert(get_le32(bytes + 1) == 0x05060708);
    put_le16(bytes + 1, 0x0102);
    assert(bytes[1] == 2 && bytes[2] == 1);

    // Numeric fields in send_set_config's client preferences.
    const uint8_t want[] = {
        0x10,0xd6,0x06, 0x18,0xe0,0x03, 0x20,0x3c, 0x28,0x01, 0x30,0xac,0x1b
    };
    const int settings[] = {854,480,60,1,3500};
    pbw w;
    pbw_init(&w);
    for (int i = 0; i < 5; i++) pb_uint(&w, 2 + i, settings[i]);
    assert(w.len == sizeof(want) && !memcmp(w.buf, want, w.len));
    pbr reader = pbr_make(w.buf, w.len);
    pbf field;
    for (int i = 0; i < 5; i++) {
        assert(pbr_next(&reader, &field) == 1);
        assert(field.wire == 0 && field.field == 2 + i && field.v == (uint64_t)settings[i]);
    }
    assert(pbr_next(&reader, &field) == 0);
    pbw_free(&w);

    const uint8_t fixed[] = {9,8,7,6,5,4,3,2,1};
    pbw_init(&w);
    pb_fixed64(&w, 1, UINT64_C(0x0102030405060708));
    assert(w.len == sizeof(fixed) && !memcmp(w.buf, fixed, w.len));
    reader = pbr_make(fixed, sizeof(fixed));
    assert(pbr_next(&reader,&field) == 1 && field.v == UINT64_C(0x0102030405060708));
    pbw_free(&w);
    puts("muOS byte order and GamePad preference vectors passed");
    return 0;
}
