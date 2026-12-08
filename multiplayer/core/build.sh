#!/bin/sh
# Builds the Two Dots core for the original Miyoo Mini Plus (32-bit ARM, glibc 2.28 or older symbols only).
cd "$(dirname "$0")" && mkdir -p build &&
docker run --rm --platform linux/arm/v7 -v "$PWD":/w -w /w gcc:10-bullseye sh -c '
  gcc -O2 -Wall -Wextra -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -shared -fPIC -s -o build/twodots_libretro.so twodots.c &&
  readelf -V build/twodots_libretro.so | grep -o "GLIBC_[0-9.]*" | sort -u; readelf -d build/twodots_libretro.so | grep NEEDED'
