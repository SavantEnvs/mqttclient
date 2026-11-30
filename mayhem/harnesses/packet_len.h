/*
 * Precondition shared by fuzz_deserialize and fuzz_format, from the MQTTPacket API's own contract:
 * every MQTTDeserialize_* takes "buf the raw buffer data, of the correct length determined by the
 * remaining length field" (mqtt/MQTTDeserializePublish.c etc.) — the fixed header is decoded without
 * a bound and the packet is then trusted. The client honours this (mqtt_read_packet reads exactly
 * the remaining length into its buffer before deserializing), so the harnesses only pass buffers
 * that hold a complete fixed header and at least the whole packet it announces.
 * Returns the packet length announced by the header, or -1 if the buffer does not hold it.
 */
#ifndef PACKET_LEN_H
#define PACKET_LEN_H
#include <stddef.h>
#include <stdint.h>

static long whole_packet_len(const uint8_t *buf, size_t size)
{
    long rem = 0, mult = 1;
    size_t i = 1;
    if (size < 2)
        return -1;
    for (;;) {
        if (i >= size || i > 4)
            return -1;
        rem += (long)(buf[i] & 127) * mult;
        mult *= 128;
        if ((buf[i++] & 128) == 0)
            break;
    }
    if ((size_t)(i + rem) > size)
        return -1;
    return (long)i + rem;
}
#endif
