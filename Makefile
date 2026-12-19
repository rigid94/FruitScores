# make            build/fruitscores.elf (needs FruitBasket running on the console)
# make release    build/install-fruitscores.elf, the installer
# make send PS5=<console ip>
# make test       the PC tests (no network, no console)
# make live       a PC check against the real scores server: one request per league
# make replay R=recording.jsonl [SPEED=30] TEAMS="0:24"   the app's PC build on a recorded game (tools/record.py)
# make teams      rewrite teams_gen.h (the teams the search knows)
# make ta         rewrite net/trust_anchors.h from the build image's root certificates
# make check      slug, version, icon and app.json, before a release
APP := fruitscores
NET_SRCS := net/conn.c net/http.c net/rng.c
APP_SRCS := fetch.c gz.c buzz.c $(NET_SRCS)
# two workers: a shake never waits behind a slow request
APP_CFLAGS := -Inet -Ivendor/bearssl/inc -DPHONE_JOB_WORKERS=2 -DPHONE_JOB_STACK_BYTES=524288
APP_LIBS := build/libbearssl.a -lSceNet -lSceRandom
# FruitBasket's source (its SDK builds the app): a clone next to this folder, or FRUITBASKET=/path/to/FruitBasket
FRUITBASKET ?= ../FruitBasket
ifeq ($(wildcard $(FRUITBASKET)/sdk/app.mk),)
$(error FruitBasket not found at $(FRUITBASKET): git clone --branch v0.3.4 https://github.com/hadobedo/FruitBasket next to this folder, or set FRUITBASKET=)
endif
export FRUITBASKET
# make test (the SDK's target) runs our PC tests
APP_TEST := test-pc
include $(FRUITBASKET)/sdk/app.mk

HDRS := json.h source.h teams_gen.h alerts.h follow.h pace.h when.h fetch.h buzz.h net/net.h net/trust_anchors.h
$(B)/$(APP).elf: $(B)/libbearssl.a $(HDRS)

# ---- BearSSL (vendor/bearssl, MIT): one static library for the console, one for the PC
BR_SRCS := $(wildcard vendor/bearssl/src/*.c vendor/bearssl/src/*/*.c)
BR_FLAGS := -O2 -w -Ivendor/bearssl/inc -Ivendor/bearssl/src
vpath %.c $(sort $(dir $(BR_SRCS)))
BR_OBJS := $(patsubst %.c,$(B)/br/%.o,$(notdir $(BR_SRCS)))
$(B)/br/%.o: %.c
	@mkdir -p $(B)/br
	@$(CC) -target x86_64-sie-ps5 $(BR_FLAGS) -c -o $@ $<
$(B)/libbearssl.a: $(BR_OBJS)
	@rm -f $@
	@llvm-ar rcs $@ $(BR_OBJS)

# ---- PC builds
HB := $(B)/host
HOSTCC ?= cc
SAN ?= -fsanitize=address,undefined -fno-omit-frame-pointer
HOST_CFLAGS := -std=gnu11 -O1 -g -Wall -Wno-unused-function -Wno-format-truncation -D_GNU_SOURCE -I. -Inet -Itests -Ivendor/bearssl/inc -DFB_TESTDATA='"$(CURDIR)/testdata"'
HBR_OBJS := $(patsubst %.c,$(HB)/br/%.o,$(notdir $(BR_SRCS)))
$(HB)/br/%.o: %.c
	@mkdir -p $(HB)/br
	@$(HOSTCC) $(BR_FLAGS) -c -o $@ $<
$(HB)/libbearssl.a: $(HBR_OBJS)
	@rm -f $@
	@ar rcs $@ $(HBR_OBJS)

# the parts without a phone
$(HB)/test_parts: tests/test_parts.c gz.c $(HDRS)
	@mkdir -p $(HB)
	$(HOSTCC) $(HOST_CFLAGS) $(SAN) -o $@ tests/test_parts.c gz.c -lm
# the whole app on FruitBasket's desktop phone, with a fake fetch (no network) and a fake game to shake
PHONE_SRCS := $(DESKTOP)/phone.c app.c buzz.c
PHONE_FLAGS := -DFB_TEST -I$(RT) -I$(B) -I$(DESKTOP) -DPHONE_JOB_WORKERS=2
$(HB)/test_app: tests/test_app.c tests/fake_fetch.c tests/fake_fetch.h app.c buzz.c $(HDRS) $(LAYOUT_OUTPUTS)
	@mkdir -p $(HB)/run
	$(HOSTCC) $(HOST_CFLAGS) $(SAN) $(PHONE_FLAGS) -o $@ $(PHONE_SRCS) tests/fake_fetch.c tests/test_app.c -lm -pthread
$(HB)/test_pins: tests/test_pins.c tests/fake_fetch.c tests/fake_fetch.h app.c buzz.c $(HDRS) $(LAYOUT_OUTPUTS)
	@mkdir -p $(HB)/run
	$(HOSTCC) $(HOST_CFLAGS) $(SAN) $(PHONE_FLAGS) -o $@ $(PHONE_SRCS) tests/fake_fetch.c tests/test_pins.c -lm -pthread
test-pc: $(HB)/test_parts $(HB)/test_app $(HB)/test_pins
	$(HB)/test_parts
	cd $(HB)/run && ../test_app
	cd $(HB)/run && ../test_pins
	@echo "all tests passed"

$(HB)/live: tests/live.c fetch.c gz.c $(NET_SRCS) $(HDRS) $(HB)/libbearssl.a
	$(HOSTCC) $(HOST_CFLAGS) -o $@ tests/live.c fetch.c gz.c $(NET_SRCS) $(HB)/libbearssl.a -lm
live: $(HB)/live
	$(HB)/live

$(HB)/replay: tests/replay.c app.c buzz.c fetch.c gz.c $(NET_SRCS) $(HDRS) $(HB)/libbearssl.a $(LAYOUT_OUTPUTS)
	@mkdir -p $(HB)/run
	$(HOSTCC) $(HOST_CFLAGS) $(PHONE_FLAGS) -o $@ $(PHONE_SRCS) fetch.c gz.c $(NET_SRCS) tests/replay.c $(HB)/libbearssl.a -lm -pthread
SPEED ?= 30
replay: $(HB)/replay
	python3 tools/replay.py $(R) --speed $(SPEED) --port 8099 & P=$$!; sleep 1; (cd $(HB)/run && ../replay "$(abspath $(R))" $(SPEED) "$(TEAMS)"); E=$$?; kill $$P; exit $$E

teams:
	python3 tools/make_teams.py teams_gen.h

ta:
	sh tools/mkta.sh

.PHONY: test-pc live replay teams ta
