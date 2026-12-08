#!/bin/sh
# run.sh SCENARIO METHOD, for example: run.sh hiccups ra0
cd "$(dirname "$0")/.." && docker run --rm --privileged -v "$PWD":/w:ro miyoo-netplay-test python3 /w/netplay-test/compare.py "$1" "$2"
