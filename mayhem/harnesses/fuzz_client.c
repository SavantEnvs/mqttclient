/*
 * fuzz_client — the mqttclient client fed a hostile broker.
 *
 * Input: byte 0 selects what the application does after connecting (see below); the rest is the
 * byte stream the broker sends: it must start with a CONNACK for mqtt_connect() to succeed, then
 * SUBACK/UNSUBACK/PUBLISH/PUBACK/PUBREC/PUBREL/PUBCOMP/PINGRESP packets that the client's yield
 * loop reads and dispatches (mqtt_read_packet -> mqtt_packet_handle -> the per-type handlers,
 * MQTTDeserialize_*, the ack list, and for PUBLISH mqtt_get_msg_handler -> mqtt_topic_is_matched
 * -> the message handler). The client subscribes with '+' and '#' wildcard filters so a PUBLISH
 * reaches the topic matcher once the broker acknowledges the subscription (the client's packet ids start at 2:
 * mqtt_get_next_packet_id() increments before returning).
 *
 * The platform porting layer (sockets, thread, sleep) is mocked in mayhem/harnesses/mock/ so the
 * whole exchange runs on this thread, deterministically, ending when the stream is exhausted. No
 * state survives an input: the client is leased and released per input, and the mock is reset.
 */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "mqttclient.h"
#include "fuzz_broker.h"

static volatile size_t delivered;

static void on_message(void *client, message_data_t *msg)
{
    size_t n = strlen(msg->topic_name);
    (void)client;
    if (msg->message->payload != NULL && msg->message->payloadlen > 0)
        n += ((const unsigned char *)msg->message->payload)[0];
    delivered += n;
}

static const char *const filters[] = { "a/+/c", "foo/#", "+", "#", "sensor/temp", "+/+/#" };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    mqtt_client_t *c;
    uint8_t ops;
    size_t i;

    if (size < 1)
        return 0;
    ops = data[0];

    c = mqtt_lease();
    if (c == NULL)
        return 0;
    fuzz_thread_entry = NULL;
    fuzz_thread_param = NULL;
    fuzz_broker_reset(data + 1, size - 1, c);

    mqtt_set_host(c, "broker.invalid");
    mqtt_set_port(c, "1883");
    mqtt_set_client_id(c, "fuzz-client");
    mqtt_set_user_name(c, "user");
    mqtt_set_password(c, "pass");
    mqtt_set_clean_session(c, 1);
    mqtt_set_cmd_timeout(c, MQTT_MIN_CMD_TIMEOUT);
    if (ops & 0x80)
        mqtt_set_interceptor_handler(c, (interceptor_handler_t)on_message);

    if (mqtt_connect(c) == MQTT_SUCCESS_ERROR) {
        /* packet ids 2..7 */
        for (i = 0; i < sizeof(filters) / sizeof(filters[0]); i++)
            mqtt_subscribe(c, filters[i], (mqtt_qos_t)((ops >> i) & 1 ? QOS1 : QOS0), on_message);
        if (ops & 0x40)
            mqtt_unsubscribe(c, "sensor/temp");             /* id 8 */
        if (ops & 0x20) {
            mqtt_message_t msg;
            memset(&msg, 0, sizeof(msg));
            msg.payload = (void *)"hello";
            msg.qos = (ops & 0x10) ? QOS2 : QOS1;            /* id 8 or 9: expects PUBACK / PUBREC */
            mqtt_publish(c, "a/b/c", &msg);
        }
        /* the client's yield thread: process the broker stream until it ends */
        if (fuzz_thread_entry != NULL)
            fuzz_thread_entry(fuzz_thread_param);
    }

    mqtt_release(c);
    fuzz_broker_reset(NULL, 0, NULL);
    return 0;
}
