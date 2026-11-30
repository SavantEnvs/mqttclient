/*
 * Harness-local mqtt_config.h (picked up via -I before upstream's config/, the way upstream's
 * examples supply their own config). Same values as config/mqtt_config.h except:
 *  - no salof async logger (it starts a log thread) and logging compiled out (MQTT_LOG_BASE_LEVEL);
 *  - TLS compiled out (MQTT_NETWORK_TYPE_NO_TLS): the TLS channel is vendored mbedtls, not this project.
 */
#ifndef _MQTT_CONFIG_H_
#define _MQTT_CONFIG_H_

#define     MQTT_LOG_LEVEL                      MQTT_LOG_BASE_LEVEL

#define     MQTT_MAX_PACKET_ID                  (0xFFFF - 1)
#define     MQTT_TOPIC_LEN_MAX                  64
#define     MQTT_ACK_HANDLER_NUM_MAX            64
#define     MQTT_DEFAULT_BUF_SIZE               1024
#define     MQTT_DEFAULT_CMD_TIMEOUT            5000
#define     MQTT_MAX_CMD_TIMEOUT                20000
#define     MQTT_MIN_CMD_TIMEOUT                1000
#define     MQTT_KEEP_ALIVE_INTERVAL            50
#define     MQTT_VERSION                        4
#define     MQTT_RECONNECT_DEFAULT_DURATION     1000
#define     MQTT_THREAD_STACK_SIZE              2048
#define     MQTT_THREAD_PRIO                    5
#define     MQTT_THREAD_TICK                    50

#define     MQTT_NETWORK_TYPE_NO_TLS

#endif /* _MQTT_CONFIG_H_ */
