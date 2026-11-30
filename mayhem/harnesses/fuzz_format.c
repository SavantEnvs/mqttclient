/*
 * fuzz_format — the MQTTPacket packet-to-string decoders (mqtt/MQTTFormat.c):
 * MQTTFormat_toClientString / MQTTFormat_toServerString dispatch on the packet type, deserialize the
 * packet and format it (including %.*s of length-prefixed strings) into a fixed buffer. The input is
 * copied to an exact-size heap buffer so ASan sees any read past the packet.
 *
 * Both functions end with `strbuf[strbuflen] = '\0'`, i.e. they write one byte past a buffer of
 * strbuflen bytes, on every call. That off-by-one is passed sizeof(out) - 1 here so it does not
 * crash every input and hide the decoders; it is reported in the integration PR instead.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "MQTTPacket.h"
#include "packet_len.h"
#include "MQTTFormat.h"

static volatile size_t sink;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    unsigned char *buf;
    char out[512];

    if (size > 1 << 20 || whole_packet_len(data, size) < 0)
        return -1;   /* see packet_len.h */
    buf = malloc(size ? size : 1);
    if (buf == NULL)
        return 0;
    memcpy(buf, data, size);

    out[0] = '\0';
    MQTTFormat_toClientString(out, sizeof(out) - 1, buf, (int)size);
    sink += strnlen(out, sizeof(out));
    out[0] = '\0';
    MQTTFormat_toServerString(out, sizeof(out) - 1, buf, (int)size);
    sink += strnlen(out, sizeof(out));

    free(buf);
    return 0;
}
