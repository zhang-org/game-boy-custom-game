#!/usr/bin/env bash
# Builds the GBA game (gba/christmas_park.gba). Mac/Linux version of build.ps1 - keep them doing the same thing.
#   ./build.sh                    build
#   ./build.sh -r                 build, then open the ROM in mGBA
#   ./build.sh dev                build the dev ROM (gba/christmas_park_dev.gba, in build_dev/, with -DSB_DEV)
#   ./build.sh dev -s <scenario>  dev ROM that boots straight into a scenario (e.g. intro, handover0, tour, or a game: sled)
#   ./build.sh dev -s <scenario> -p <name>   ... played as that character (default Billy; adam/charly ignore it)
#   ./build.sh dev -r             build the dev ROM, then open it in mGBA (-s, -p and -r can be combined)
#   ./build.sh -u "<flags>"       extra compiler flags, for this build only (also --userflags; with dev too):
#                                 ./build.sh dev -u "-DSBT_MAP_PRESENTS=3"   (every switch: include/sb_test_flags.h)
#   ./build.sh all                build both ROMs from the same code: the gift ROM, then the dev ROM (what CI runs;
#                                 takes no other options, and refuses USERFLAGS so the gift ROM is the real one)
#   ./build.sh clean              delete build output (normal and dev)
# The USERFLAGS environment variable still works (-u wins). A normal build with extra flags prints a warning:
# that ROM is a test build, not the gift.
set -e
cd "$(dirname "$0")"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITPRO/tools/bin:$PATH"
[ -x "$DEVKITARM/bin/arm-none-eabi-gcc" ] || { echo "devkitARM not found at $DEVKITARM (see README: GBA game setup)"; exit 1; }
# LIBBUTANOABS can point at another Butano checkout (handy for extra git worktrees).
if [ -z "${LIBBUTANOABS:-}" ]; then [ -f butano/butano/butano.mak ] || git submodule update --init; fi
if [ "${1:-}" = "clean" ]; then make clean; make clean DEV=1; exit 0; fi
# Each build only remakes its own ROM, so building one leaves the other on older code. "all" builds both, so they
# always match and a change that breaks only one build is caught.
if [ "${1:-}" = "all" ]; then
  [ $# -eq 1 ] || { echo "all takes no other options (it builds the gift ROM and the default dev ROM)"; exit 1; }
  [ -z "${USERFLAGS:-}" ] || { echo "all builds the gift ROM, so USERFLAGS must be empty: unset USERFLAGS"; exit 1; }
  bash ./build.sh
  bash ./build.sh dev
  echo "Built both ROMs from commit $(git rev-parse --short HEAD 2>/dev/null || echo unknown)"
  exit 0
fi

DEV=0; RUN=0; SCENARIO=""; PLAYER=""; FLAGS="${USERFLAGS:-}"; FLAGS_FROM="the USERFLAGS environment variable"
while [ $# -gt 0 ]; do
  case "$1" in
    dev) DEV=1 ;;
    -r) RUN=1 ;;
    -s) [ -n "${2:-}" ] || { echo "-s needs a scenario name"; exit 1; }; SCENARIO="$2"; shift ;;
    -p) [ -n "${2:-}" ] || { echo "-p needs a character name"; exit 1; }; PLAYER="$2"; shift ;;
    -u|--userflags) [ $# -ge 2 ] || { echo "$1 needs the flags in quotes"; exit 1; }; FLAGS="$2"; FLAGS_FROM="$1"; shift ;;
    *) echo "Unknown option: $1 (see the top of build.sh)"; exit 1 ;;
  esac
  shift
done
[ -z "$SCENARIO" ] || [ "$DEV" = 1 ] || { echo "-s only works with dev: ./build.sh dev -s $SCENARIO"; exit 1; }
[ -z "$PLAYER" ] || [ "$DEV" = 1 ] || { echo "-p only works with dev: ./build.sh dev -s <scenario> -p $PLAYER"; exit 1; }
if [ "$DEV" = 0 ] && [ -n "$FLAGS" ]; then
  echo "WARNING: normal build with extra flags from $FLAGS_FROM: $FLAGS"
  echo "WARNING: this christmas_park.gba is a test build, not the gift ROM (unset USERFLAGS for the gift)."
fi

JOBS=$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
ARGS=()
[ -z "$FLAGS" ] || ARGS+=("USERFLAGS=$FLAGS")
if [ "$DEV" = 1 ]; then
  ROM=christmas_park_dev.gba
  # Build stamp shown by the dev ROM: short commit (+ if there are uncommitted changes) and the date.
  # The Makefile works these out itself when they're not set; build.ps1 sets them the same way.
  SB_STAMP_COMMIT="$(git rev-parse --short HEAD 2>/dev/null || echo unknown)"
  [ -z "$(git status --porcelain 2>/dev/null)" ] || SB_STAMP_COMMIT="$SB_STAMP_COMMIT+"
  export SB_STAMP_COMMIT
  SB_STAMP_DATE="$(date '+%Y-%m-%d %H:%M')"
  export SB_STAMP_DATE
  ARGS+=(DEV=1)
  [ -z "$SCENARIO" ] || ARGS+=("SCENARIO=$SCENARIO")
  [ -z "$PLAYER" ] || ARGS+=("PLAYER=$PLAYER")
else
  ROM=christmas_park.gba
fi
make -j"$JOBS" ${ARGS[@]+"${ARGS[@]}"}
echo "Built $(pwd)/$ROM${SCENARIO:+ (boots into scenario: $SCENARIO)}"
if [ "$RUN" = 1 ]; then
  if [ "$(uname)" = "Darwin" ]; then open -a mGBA "$ROM"; else (mgba-qt "$ROM" >/dev/null 2>&1 &); fi
fi
