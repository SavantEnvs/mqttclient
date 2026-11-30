#!/usr/bin/env bash
#
# mayhem/build.sh — build mqttclient's fuzz harnesses and its self-test.
#
# Upstream's CMake build makes shared+static libs and the cloud-broker examples (which need TLS via
# the vendored mbedtls and a live broker); the fuzzed code is the MQTT codec (mqtt/*.c) and the
# client (mqttclient/, network/ TCP path, common/ lists). The harnesses compile those sources
# directly, with $SANITIZER_FLAGS, plus the harness platform layer (mayhem/harnesses/mock/: socket,
# thread, sleep, zeroing alloc) and a harness mqtt_config.h (no async log thread, no TLS). Everything is plain
# compiler invocations by name; outputs go to /mayhem/fuzz_* and mayhem/build/ (gitignored).
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
H=mayhem/harnesses
OUT=mayhem/build
mkdir -p "$OUT"

# network/network.c uses memset without <string.h> (with TLS on, nettype_tls.h pulls it in).
INC=(-include string.h -I"$H/config" -I"$H/mock" -Icommon -Imqtt -Inetwork -Iplatform/linux -Imqttclient)
CODEC=(mqtt/MQTTConnectClient.c mqtt/MQTTConnectServer.c mqtt/MQTTDeserializePublish.c mqtt/MQTTFormat.c
       mqtt/MQTTPacket.c mqtt/MQTTSerializePublish.c mqtt/MQTTSubscribeClient.c mqtt/MQTTSubscribeServer.c
       mqtt/MQTTUnsubscribeClient.c mqtt/MQTTUnsubscribeServer.c)
CLIENT=(network/network.c network/nettype_tcp.c common/mqtt_list.c common/random.c
        platform/linux/platform_mutex.c "$H/mock/platform_memory.c"
        "$H/mock/platform_net_socket.c" "$H/mock/platform_thread.c" "$H/mock/platform_timer.c")

FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

# mqttclient/mqttclient.c walks its lists with common/mqtt_list.h's LIST_ENTRY, whose OFFSET_OF_FIELD is
# the hand-rolled offsetof `&((type *)0)->field`. UBSan's `null` and `object-size` checks both report that
# on every list walk (the second subscribe of every input), so only those two are relaxed, on that file;
# ASan (which still catches a real NULL dereference as SEGV) and the rest of UBSan stay on and halting.
CLIENT_RELAX="-fno-sanitize=null,object-size"
$CC $FUZZ_CFLAGS $CLIENT_RELAX -fsanitize=fuzzer-no-link "${INC[@]}" -c mqttclient/mqttclient.c -o "$OUT/mqttclient.fuzz.o"
$CC $FUZZ_CFLAGS $CLIENT_RELAX "${INC[@]}" -c mqttclient/mqttclient.c -o "$OUT/mqttclient.standalone.o"

# build_target <name> <harness.c> <sources...>   (EXTRA_DEFS: per-target -D switches)
build_target() {
  local name="$1" harness="$2"; shift 2
  local FUZZ_CFLAGS="$FUZZ_CFLAGS ${EXTRA_DEFS:-}"
  local fobj=() sobj=()
  if [ "${WITH_CLIENT:-0}" = 1 ]; then fobj=("$OUT/mqttclient.fuzz.o"); sobj=("$OUT/mqttclient.standalone.o"); fi
  # shellcheck disable=SC2086
  $CC $FUZZ_CFLAGS $LIB_FUZZING_ENGINE "${INC[@]}" "$harness" "$@" "${fobj[@]}" "$OUT/lsan_off.o" -lpthread -lm -o "/mayhem/$name"
  # shellcheck disable=SC2086
  $CC $FUZZ_CFLAGS "${INC[@]}" "$harness" "$@" "${sobj[@]}" "$OUT/standalone_main.o" "$OUT/lsan_off.o" -lpthread -lm -o "/mayhem/$name-standalone"
}

WITH_CLIENT=1 build_target fuzz_client      "$H/fuzz_client.c"      "${CLIENT[@]}" "${CODEC[@]}"
build_target fuzz_deserialize "$H/fuzz_deserialize.c" "${CODEC[@]}"
# MQTTFormat_toClientString/_toServerString sit behind Paho's own MQTT_CLIENT/MQTT_SERVER switches,
# which upstream's CMake never defines; turn them on for this target (and the self-test) only.
EXTRA_DEFS="-DMQTT_CLIENT -DMQTT_SERVER" build_target fuzz_format "$H/fuzz_format.c" "${CODEC[@]}"

# Self-test (functional oracle for mayhem/test.sh), with normal flags — no sanitizers.
$CC -O1 -g $COVERAGE_FLAGS -DMQTT_CLIENT -DMQTT_SERVER "${INC[@]}" "$H/selftest.c" mqttclient/mqttclient.c "${CLIENT[@]}" "${CODEC[@]}" -lpthread -o "$OUT/mqtt_selftest"

ls -l /mayhem/fuzz_client /mayhem/fuzz_deserialize /mayhem/fuzz_format "$OUT/mqtt_selftest"
