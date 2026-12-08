#!/bin/sh
# Builds wifitest for the Miyoo (32-bit ARM Linux, no libraries needed on the device).
cd "$(dirname "$0")" && mkdir -p build &&
docker run --rm --platform linux/arm/v7 -v "$PWD":/w -w /w alpine:3.20 sh -c '
  apk add -q gcc musl-dev && gcc -O2 -Wall -Wextra -static -o build/wifitest wifitest.c && strip build/wifitest &&
  (build/wifitest 7001 127.0.0.1 7002 3 1 /tmp/a.log & build/wifitest 7002 - 7001 3 1 /tmp/b.log; wait)'
