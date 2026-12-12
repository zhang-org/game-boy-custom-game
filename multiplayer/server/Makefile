# The Park server (decision 0147). `make` builds build/park-server for this computer (a Mac or Linux), for local tests.
# The real server is built by the Dockerfile (Linux, x86-64) on Fly.io. Needs ../park/assets/assets.c (python3 ../park/make_assets.py).
PARK = ../park
CC ?= cc
# -funsigned-char: char is unsigned on the Miyoo (ARM), so the games do the same here. -ffp-contract=off: no surprise rounding differences
CFLAGS = -std=gnu11 -O2 -g -funsigned-char -ffp-contract=off -Wall -Wextra -Wno-missing-field-initializers -I$(PARK) -I.
GAME_SRC = $(PARK)/net.c $(PARK)/room.c $(PARK)/gfx.c $(wildcard $(PARK)/games/*.c)

all: build/park-server build/ticket-check build/park-e2e

build/assets.o: $(PARK)/assets/assets.c
	@mkdir -p build
	$(CC) -O1 -c $< -o $@

build/park-server: server.c ticket.c ticket.h build/assets.o $(GAME_SRC) $(wildcard $(PARK)/*.h)
	$(CC) $(CFLAGS) -o $@ server.c ticket.c $(GAME_SRC) build/assets.o -lm

# a whole Miyoo without a screen (the real core.c, link.c, net.c, room.c), for test.sh's end-to-end test
build/park-e2e: e2e.c build/assets.o $(GAME_SRC) $(PARK)/core.c $(PARK)/link.c $(wildcard $(PARK)/*.h)
	$(CC) $(CFLAGS) -I../core -o $@ e2e.c $(PARK)/link.c $(GAME_SRC) build/assets.o $(PARK)/assets/sounds.c $(PARK)/assets/sounds.S -lm

build/ticket-check: ticket_tool.c ticket.c ticket.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ ticket_tool.c ticket.c

clean:
	rm -rf build
.PHONY: all clean
