/* State shared by the mock platform layer (mayhem/harnesses/mock/) and the client harness. */
#ifndef FUZZ_BROKER_H
#define FUZZ_BROKER_H
#include <stddef.h>
#include <stdint.h>

/* The broker's byte stream for the current input. */
extern const uint8_t *fuzz_broker_data;
extern size_t fuzz_broker_size;
extern size_t fuzz_broker_pos;
/* Set once the stream is exhausted: the broker has closed the connection. */
extern int fuzz_broker_eof;
/* The client under test (for the end-of-stream disconnect, see platform_net_socket.c). */
extern void *fuzz_broker_client;
/* Bytes the client wrote to the "socket" (counted, not checked). */
extern size_t fuzz_broker_written;
/* The yield-thread entry the client registered, run synchronously by the harness. */
extern void (*fuzz_thread_entry)(void *);
extern void *fuzz_thread_param;

void fuzz_broker_reset(const uint8_t *data, size_t size, void *client);
#endif
