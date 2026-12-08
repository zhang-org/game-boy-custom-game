#---------------------------------------------------------------------------------------------------------------------
# Christmas Park: the family Christmas GBA game. Built with Butano (butano/ is a git submodule).
# Use ./build.sh (Mac/Linux) or .\build.ps1 (Windows) instead of calling make directly.
#---------------------------------------------------------------------------------------------------------------------
TARGET      	:=  christmas_park
BUILD       	:=  build
LIBBUTANO   	:=  butano/butano
PYTHON      	?=  python3
SOURCES     	:=  src src/games
INCLUDES    	:=  include
DATA        	:=
GRAPHICS    	:=  graphics/ui graphics/characters graphics/crowd graphics/world graphics/flappy graphics/pingpong \
                    graphics/sled graphics/climb graphics/fishing graphics/horse graphics/snowball \
                    graphics/ski
AUDIO       	:=  audio
AUDIOBACKEND	:=  maxmod
AUDIOTOOL		:=
DMGAUDIO    	:=
DMGAUDIOBACKEND	:=  default
ROMTITLE    	:=  XMAS PARK
# Change ROMCODE's two digits with every release (v0.8: ZS08, v0.9: ZS09): mGBA then refuses a save state of
# the version before instead of hanging on it (decision 0113). It has nothing to do with the .sav file.
ROMCODE     	:=  ZS08
USERFLAGS   	:=
USERCXXFLAGS	:=
USERASFLAGS 	:=
USERLDFLAGS 	:=
USERLIBDIRS 	:=
USERLIBS    	:=
DEFAULTLIBS 	:=
STACKTRACE		:=
USERBUILD   	:=
EXTTOOL     	:=

#---------------------------------------------------------------------------------------------------------------------
# Dev ROM: `make DEV=1 [SCENARIO=<name>] [PLAYER=<name>]` builds christmas_park_dev.gba in build_dev/ with -DSB_DEV, a
# build stamp (SB_BUILD_COMMIT, SB_BUILD_DATE) and, with SCENARIO, -DSB_DEV_SCENARIO="<name>" (boot straight into
# it). PLAYER (-DSB_DEV_PLAYER) picks a boot scenario's player (default Billy; sb_dev.cpp boot_player()).
# USERFLAGS given on the command line are still added. Without DEV=1 nothing here applies.
#---------------------------------------------------------------------------------------------------------------------
ifdef DEV
TARGET      	:=  christmas_park_dev
BUILD       	:=  build_dev

# Worked out once in the top-level make and exported, so the sub-make in build_dev/ uses the same values.
ifndef SB_STAMP_COMMIT
export SB_STAMP_COMMIT	:=	$(shell git rev-parse --short HEAD 2>/dev/null || echo unknown)$(shell git status --porcelain 2>/dev/null | grep -q . && echo +)
endif
ifndef SB_STAMP_DATE
export SB_STAMP_DATE	:=	$(shell date "+%Y-%m-%d %H:%M")
endif

ifneq ($(SCENARIO),$(shell printf '%s' '$(SCENARIO)' | tr -cd 'A-Za-z0-9_-'))
$(error SCENARIO may only use letters, digits, _ and -)
endif
ifneq ($(PLAYER),$(shell printf '%s' '$(PLAYER)' | tr -cd 'A-Za-z'))
$(error PLAYER may only use letters (a character's first name, e.g. PLAYER=ella))
endif

# Flags that decide what every object is compiled with (not the stamp, which changes every build).
SB_DEV_FLAGS	:=	-DSB_DEV $(if $(SCENARIO),-DSB_DEV_SCENARIO=\"$(SCENARIO)\") $(if $(PLAYER),-DSB_DEV_PLAYER=\"$(PLAYER)\")
SB_DEV_FLAGS_ID	:=	$(strip $(SB_DEV_FLAGS) $(USERFLAGS))
override USERFLAGS	+=	$(SB_DEV_FLAGS) -DSB_BUILD_COMMIT=\"$(SB_STAMP_COMMIT)\" '-DSB_BUILD_DATE="$(SB_STAMP_DATE)"'

# Stale objects: make only rebuilds when a source changes, not when the flags do. So, in the top-level make
# (not the sub-make that runs inside build_dev/, and not for `clean`), before each dev build:
# - always delete the dev ROM/elf and the objects that read the stamp or SCENARIO (SB_DEV_STAMPED);
# - if SB_DEV_FLAGS_ID differs from the last dev build (another SCENARIO or USERFLAGS), delete every object.
SB_DEV_STAMPED	:=	sb_dev scenes
ifneq ($(BUILD),$(notdir $(CURDIR)))
ifeq ($(filter clean,$(MAKECMDGOALS)),)
SB_DEV_FLAGS_FILE	:=	$(BUILD)/sb_dev_flags.txt
ifneq ($(SB_DEV_FLAGS_ID),$(strip $(shell cat $(SB_DEV_FLAGS_FILE) 2>/dev/null)))
$(shell rm -f $(BUILD)/*.o $(BUILD)/*.d)
endif
$(shell mkdir -p $(BUILD) && printf '%s\n' '$(SB_DEV_FLAGS_ID)' > $(SB_DEV_FLAGS_FILE))
$(shell rm -f $(TARGET).gba $(TARGET).elf $(foreach f,$(SB_DEV_STAMPED),$(BUILD)/$(f).o $(BUILD)/$(f).d))
endif
endif
endif

ifndef LIBBUTANOABS
	export LIBBUTANOABS	:=	$(realpath $(LIBBUTANO))
endif

include $(LIBBUTANOABS)/butano.mak
