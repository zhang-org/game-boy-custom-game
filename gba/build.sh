#!/usr/bin/env bash
# Builds the GBA game (gba/snowberry.gba). Mac/Linux version of build.ps1 - keep them doing the same thing.
#   ./build.sh                    build
#   ./build.sh -r                 build, then open the ROM in mGBA
#   ./build.sh dev                build the dev ROM (gba/snowberry_dev.gba, in build_dev/, with -DSB_DEV)
#   ./build.sh dev -s <scenario>  dev ROM that boots straight into a scenario (e.g. intro, handover0, tour)
#   ./build.sh dev -r             build the dev ROM, then open it in mGBA (-s and -r can be combined)
#   ./build.sh clean              delete build output (normal and dev)
# Extra compiler flags for either build: USERFLAGS="-DSB_TEST_PRESENTS=3" ./build.sh dev
set -e
cd "$(dirname "$0")"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITPRO/tools/bin:$PATH"
[ -x "$DEVKITARM/bin/arm-none-eabi-gcc" ] || { echo "devkitARM not found at $DEVKITARM (see README: GBA game setup)"; exit 1; }
# LIBBUTANOABS can point at another Butano checkout (handy for extra git worktrees).
if [ -z "${LIBBUTANOABS:-}" ]; then [ -f butano/butano/butano.mak ] || git submodule update --init; fi
if [ "${1:-}" = "clean" ]; then make clean; make clean DEV=1; exit 0; fi

DEV=0; RUN=0; SCENARIO=""
while [ $# -gt 0 ]; do
  case "$1" in
    dev) DEV=1 ;;
    -r) RUN=1 ;;
    -s) [ -n "${2:-}" ] || { echo "-s needs a scenario name"; exit 1; }; SCENARIO="$2"; shift ;;
    *) echo "Unknown option: $1 (see the top of build.sh)"; exit 1 ;;
  esac
  shift
done
[ -z "$SCENARIO" ] || [ "$DEV" = 1 ] || { echo "-s only works with dev: ./build.sh dev -s $SCENARIO"; exit 1; }

JOBS=$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
ARGS=()
[ -z "${USERFLAGS:-}" ] || ARGS+=("USERFLAGS=$USERFLAGS")
if [ "$DEV" = 1 ]; then
  ROM=snowberry_dev.gba
  # Build stamp shown by the dev ROM: short commit (+ if there are uncommitted changes) and the date.
  # The Makefile works these out itself when they're not set; build.ps1 sets them the same way.
  SB_STAMP_COMMIT="$(git rev-parse --short HEAD 2>/dev/null || echo unknown)"
  [ -z "$(git status --porcelain 2>/dev/null)" ] || SB_STAMP_COMMIT="$SB_STAMP_COMMIT+"
  export SB_STAMP_COMMIT
  SB_STAMP_DATE="$(date '+%Y-%m-%d %H:%M')"
  export SB_STAMP_DATE
  ARGS+=(DEV=1)
  [ -z "$SCENARIO" ] || ARGS+=("SCENARIO=$SCENARIO")
else
  ROM=snowberry.gba
fi
make -j"$JOBS" ${ARGS[@]+"${ARGS[@]}"}
echo "Built $(pwd)/$ROM${SCENARIO:+ (boots into scenario: $SCENARIO)}"
if [ "$RUN" = 1 ]; then
  if [ "$(uname)" = "Darwin" ]; then open -a mGBA "$ROM"; else (mgba-qt "$ROM" >/dev/null 2>&1 &); fi
fi
