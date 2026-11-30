/*
 * mqtt_selftest — known-answer tests for the MQTT codec (mqtt/) and the client (mqttclient/),
 * the latter over the same mock platform layer the fuzz harness uses (a scripted broker stream).
 * Prints one "PASS <name>" / "FAIL <name>" line per test; mayhem/test.sh checks the list.
 * Upstream ships no test suite; this is the functional oracle for the PATCH tier.
 */
#include <stdio.h>
#include <string.h>
#include "mqttclient.h"
#include "MQTTPacket.h"
#include "fuzz_broker.h"

static int failures;
#define CHECK(name, cond) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) failures++; } while (0)

static unsigned char buf[1024];

static void test_codec(void)
{
    int len;
    {
        MQTTPacket_connectData cd = MQTTPacket_connectData_initializer, out = MQTTPacket_connectData_initializer;
        cd.clientID.cstring = "client-42";
        cd.username.cstring = "alice";
        cd.keepAliveInterval = 30;
        len = MQTTSerialize_connect(buf, sizeof(buf), &cd);
        CHECK("connect_len", len == 30);
        CHECK("connect_roundtrip", MQTTDeserialize_connect(&out, buf, len) == 1 &&
              MQTTPacket_equals(&out.clientID, "client-42") && MQTTPacket_equals(&out.username, "alice") &&
              out.keepAliveInterval == 30 && out.MQTTVersion == 4);
    }
    {
        MQTTString t = MQTTString_initializer, got = MQTTString_initializer;
        unsigned char dup, ret, *pl; int qos, pll; unsigned short id;
        t.cstring = "a/b/c";
        len = MQTTSerialize_publish(buf, sizeof(buf), 0, 1, 1, 7, t, (unsigned char *)"hi!", 3);
        CHECK("publish_bytes", len == 14 && buf[0] == 0x33 && buf[1] == 12 && buf[3] == 5 && buf[9] == 0 && buf[10] == 7);
        CHECK("publish_roundtrip", MQTTDeserialize_publish(&dup, &qos, &ret, &id, &got, &pl, &pll, buf, len) == 1 &&
              qos == 1 && ret == 1 && id == 7 && MQTTPacket_equals(&got, "a/b/c") && pll == 3 && memcmp(pl, "hi!", 3) == 0);
    }
    {
        unsigned short id; int count = 0, q[4], gq[2] = {1, 0x80};
        len = MQTTSerialize_suback(buf, sizeof(buf), 513, 2, gq);
        CHECK("suback_roundtrip", MQTTDeserialize_suback(&id, 4, &count, q, buf, len) == 1 &&
              id == 513 && count == 2 && q[0] == 1 && (q[1] & 0xff) == 0x80);
    }
    {
        char s[128];
        len = MQTTSerialize_connack(buf, sizeof(buf), 5, 1);
        MQTTFormat_toClientString(s, sizeof(s) - 1, buf, len);   /* writes s[strbuflen] */
        CHECK("format_connack", strcmp(s, "CONNACK session present 1, rc 5") == 0);
    }
}

static char last_topic[64];
static char last_payload[32];
static int deliveries;

static void on_message(void *client, message_data_t *msg)
{
    (void)client;
    snprintf(last_topic, sizeof(last_topic), "%s", msg->topic_name);
    snprintf(last_payload, sizeof(last_payload), "%.*s", (int)msg->message->payloadlen, (char *)msg->message->payload);
    deliveries++;
}

static int put_publish(unsigned char *p, const char *topic, const char *payload)
{
    MQTTString t = MQTTString_initializer;
    t.cstring = (char *)topic;
    return MQTTSerialize_publish(p, 256, 0, 0, 0, 0, t, (unsigned char *)payload, (int)strlen(payload));
}

/* Broker sends: CONNACK, SUBACK(2), SUBACK(3) (the client's first packet id is 2), then PUBLISH on topic, then closes. */
static int run_client(const char *topic, const char *payload)
{
    static unsigned char stream[1024];
    int n = 0, q = 0;
    mqtt_client_t *c = mqtt_lease();
    n += MQTTSerialize_connack(stream + n, 64, 0, 0);
    n += MQTTSerialize_suback(stream + n, 64, 2, 1, &q);
    n += MQTTSerialize_suback(stream + n, 64, 3, 1, &q);
    n += put_publish(stream + n, topic, payload);

    deliveries = 0;
    last_topic[0] = last_payload[0] = '\0';
    fuzz_thread_entry = NULL;
    fuzz_broker_reset(stream, (size_t)n, c);
    mqtt_set_host(c, "broker.invalid");
    mqtt_set_port(c, "1883");
    mqtt_set_client_id(c, "selftest");
    mqtt_set_cmd_timeout(c, 1000);
    if (mqtt_connect(c) != MQTT_SUCCESS_ERROR) {
        mqtt_release(c);
        return -1;
    }
    mqtt_subscribe(c, "a/+/c", QOS0, on_message);
    mqtt_subscribe(c, "foo/#", QOS0, on_message);
    if (fuzz_thread_entry)
        fuzz_thread_entry(fuzz_thread_param);
    mqtt_release(c);
    return deliveries;
}

static void test_client(void)
{
    CHECK("client_plus_match", run_client("a/xyz/c", "temp=21") == 1 &&
          strcmp(last_topic, "a/xyz/c") == 0 && strcmp(last_payload, "temp=21") == 0);
    CHECK("client_hash_match", run_client("foo/bar/baz", "p") == 1 && strcmp(last_topic, "foo/bar/baz") == 0);
    CHECK("client_no_match", run_client("a/xyz/d", "nope") == 0);
    CHECK("client_plus_one_level", run_client("a/x/y/c", "nope") == 0);
}

int main(void)
{
    test_codec();
    test_client();
    printf("selftest done: %d failure(s)\n", failures);
    return failures != 0;
}
