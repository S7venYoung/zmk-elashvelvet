#!/bin/sh
# Native protocol tests. Only the transport header ABI comes from ZMK.
set -eu
app=$1
radio=$2
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
mkdir -p "$d/zephyr/sys" "$d/zmk/split"
cp -R "$app/include/zmk/split/transport" "$d/zmk/split/"
cp "$radio/src/split/esb/app_esb.h" "$d/"
touch "$d/zephyr/kernel.h" "$d/zephyr/init.h" "$d/zephyr/types.h" "$d/zephyr/sys/util.h" \
    "$d/zephyr/sys/atomic.h" "$d/zmk/sensors.h" "$d/zmk/hid_indicators_types.h" "$d/esb.h"
for i in 0 1 2 3; do
    cc -std=gnu11 -Wall -Werror -Wno-unused-function -Wno-unused-variable -I"$d" -Iesb \
        -DCONFIG_ZMK_SPLIT_ESB_PERIPHERAL_ID=$((i%3)) -DCONFIG_VELVET_DUAL_LEFT=$((i==0)) \
        -DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=$((i==3)) esb/tests/test.c -o "$d/test"
    "$d/test"
    echo "ESB transport mock $i passed"
done
