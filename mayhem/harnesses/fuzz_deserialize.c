/*
 * fuzz_deserialize — the exported Paho MQTTPacket deserializers (mqtt/), as the client calls them
 * on its read buffer: every MQTTDeserialize_* on the same packet bytes. The input is copied to an
 * exact-size heap buffer so ASan sees any read past the packet.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "MQTTPacket.h"
#include "packet_len.h"

static volatile int sink;

static void touch(MQTTString *s)
{
    if (s->lenstring.data != NULL && s->lenstring.len > 0)
        sink += (unsigned char)s->lenstring.data[0] + (unsigned char)s->lenstring.data[s->lenstring.len - 1];
    sink += MQTTPacket_equals(s, "a/b");
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    unsigned char *buf;
    int len, i;

    if (size > 1 << 20 || whole_packet_len(data, size) < 0)
        return -1;   /* see packet_len.h */
    len = (int)size;
    buf = malloc(size ? size : 1);
    if (buf == NULL)
        return 0;
    memcpy(buf, data, size);

    {   /* PUBLISH */
        unsigned char dup, retained; int qos; unsigned short id; MQTTString topic = MQTTString_initializer;
        unsigned char *payload; int payloadlen;
        if (MQTTDeserialize_publish(&dup, &qos, &retained, &id, &topic, &payload, &payloadlen, buf, len) == 1) {
            touch(&topic);
            if (payloadlen > 0)
                sink += payload[0] + payload[payloadlen - 1];
        }
    }
    {   /* CONNACK */
        unsigned char sp, rc;
        if (MQTTDeserialize_connack(&sp, &rc, buf, len) == 1)
            sink += sp + rc;
    }
    {   /* PUBACK/PUBREC/PUBREL/PUBCOMP */
        unsigned char type, dup; unsigned short id;
        if (MQTTDeserialize_ack(&type, &dup, &id, buf, len) == 1)
            sink += type + dup + id;
    }
    {   /* SUBACK */
        unsigned short id; int count = 0; int qoss[8];
        if (MQTTDeserialize_suback(&id, 8, &count, qoss, buf, len) == 1)
            for (i = 0; i < count; i++)
                sink += qoss[i];
    }
    {   /* UNSUBACK */
        unsigned short id;
        if (MQTTDeserialize_unsuback(&id, buf, len) == 1)
            sink += id;
    }
    {   /* CONNECT (server side) */
        MQTTPacket_connectData cd = MQTTPacket_connectData_initializer;
        if (MQTTDeserialize_connect(&cd, buf, len) == 1) {
            touch(&cd.clientID);
            touch(&cd.username);
            touch(&cd.password);
            if (cd.willFlag) {
                touch(&cd.will.topicName);
                touch(&cd.will.message);
            }
        }
    }
    {   /* SUBSCRIBE (server side) */
        unsigned char dup; unsigned short id; int count = 0; MQTTString filters[8]; int qoss[8];
        if (MQTTDeserialize_subscribe(&dup, &id, 8, &count, filters, qoss, buf, len) == 1)
            for (i = 0; i < count; i++)
                touch(&filters[i]);
    }
    {   /* UNSUBSCRIBE (server side) */
        unsigned char dup; unsigned short id; int count = 0; MQTTString filters[8];
        if (MQTTDeserialize_unsubscribe(&dup, &id, 8, &count, filters, buf, len) == 1)
            for (i = 0; i < count; i++)
                touch(&filters[i]);
    }

    free(buf);
    return 0;
}
