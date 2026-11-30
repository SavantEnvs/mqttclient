/*
 * Mock of the platform porting layer's socket API (upstream: platform/linux/platform_net_socket.c).
 * Instead of a TCP connection to a broker, the client reads the fuzz input as the broker's byte
 * stream and its writes are discarded. Only the environment is mocked; the client, network and
 * MQTT packet code run unmodified.
 *
 * End of stream = the broker closed the connection. The real client never notices a closed socket
 * by itself (recv returning 0 is just "nothing to read"), so an application calls mqtt_disconnect();
 * we do the same state change mqtt_disconnect() makes (CLIENT_STATE_CLEAN_SESSION) so the yield
 * loop tears the session down and returns. We set the field directly rather than calling
 * mqtt_disconnect() because recv can run inside mqtt_connect() with the client's write lock held.
 */
#include <string.h>
#include "platform_net_socket.h"
#include "mqtt_error.h"
#include "mqttclient.h"
#include "fuzz_broker.h"

const uint8_t *fuzz_broker_data;
size_t fuzz_broker_size;
size_t fuzz_broker_pos;
int fuzz_broker_eof;
void *fuzz_broker_client;
size_t fuzz_broker_written;

#define FUZZ_FD 3

void fuzz_broker_reset(const uint8_t *data, size_t size, void *client)
{
    fuzz_broker_data = data;
    fuzz_broker_size = size;
    fuzz_broker_pos = 0;
    fuzz_broker_eof = 0;
    fuzz_broker_client = client;
    fuzz_broker_written = 0;
}

static void fuzz_broker_closed(void)
{
    mqtt_client_t *c = (mqtt_client_t *)fuzz_broker_client;
    fuzz_broker_eof = 1;
    if (c != NULL && c->mqtt_thread != NULL)    /* session established: the app disconnects */
        c->mqtt_client_state = CLIENT_STATE_CLEAN_SESSION;
}

int platform_net_socket_connect(const char *host, const char *port, int proto)
{
    (void)host; (void)port; (void)proto;
    if (fuzz_broker_eof) {
        fuzz_broker_closed();
        return MQTT_CONNECT_FAILED_ERROR;
    }
    return FUZZ_FD;
}

int platform_net_socket_recv(int fd, void *buf, size_t len, int flags)
{
    size_t left = fuzz_broker_size - fuzz_broker_pos;
    (void)fd; (void)flags;
    if (left == 0) {
        fuzz_broker_closed();
        return 0;
    }
    if (len > left)
        len = left;
    memcpy(buf, fuzz_broker_data + fuzz_broker_pos, len);
    fuzz_broker_pos += len;
    return (int)len;
}

int platform_net_socket_recv_timeout(int fd, unsigned char *buf, int len, int timeout)
{
    (void)timeout;
    if (len <= 0)
        return 0;
    return platform_net_socket_recv(fd, buf, (size_t)len, 0);
}

int platform_net_socket_write(int fd, void *buf, size_t len)
{
    (void)fd; (void)buf;
    fuzz_broker_written += len;
    return (int)len;
}

int platform_net_socket_write_timeout(int fd, unsigned char *buf, int len, int timeout)
{
    (void)timeout;
    return platform_net_socket_write(fd, buf, (size_t)len);
}

int platform_net_socket_close(int fd) { (void)fd; return 0; }
int platform_net_socket_set_block(int fd) { (void)fd; return 0; }
int platform_net_socket_set_nonblock(int fd) { (void)fd; return 0; }
int platform_net_socket_setsockopt(int fd, int level, int optname, const void *optval, socklen_t optlen)
{
    (void)fd; (void)level; (void)optname; (void)optval; (void)optlen;
    return 0;
}
