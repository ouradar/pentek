UNAME := $(shell uname)

CFLAGS = -std=gnu99 -Wall -Wno-unknown-pragmas -g -I /usr/local/include
LDFLAGS = -L /usr/local/lib -lm -lpthread -lrt -lRadarKit

ifdef READYFLOW_71620_LINUX
	numeral := $(shell echo $(WD_BASEDIR) | awk -F'/' '{print $$NF}' |  sed -r 's/.+([0-9]{4}).+/\1/')
	TRXD_CFLAGS = -std=gnu99 -O0 -g -w -DLINUX -DP71620 -DP716x_LNX64_LE -fPIC -DRW_MULTI_THREAD -DREG_WIDTH_64BIT -D_REENTRANT -I $(READYFLOW_71620_LINUX)/x86_64/include -I $(READYFLOW_71620_LINUX)/include -I /usr/local/include
	TRXD_LDFLAGS = $(READYFLOW_71620_LINUX)/x86_64/lib/716xrf.lib -L $(READYFLOW_71620_LINUX)/x86_64/lib -L $(WD_BASEDIR)/lib -L $(WD_BASEDIR)/kplugin -L /usr/local/lib -lptk716x -lwdapi$(numeral) -lRadarKit -lrt -lm -lpthread
endif

OBJS =

PROGS = trxd

ifeq ($(UNAME), Darwin)
	CC = clang
	CFLAGS += -D_DARWIN_C_SOURCE
else
	CC = gcc
endif

trxd: trxd.c trxd.h trxd_fn.h trxd_fn.c trxd_trig.h trxd_trig.c
ifdef READYFLOW_71620_LINUX
	$(CC) $(TRXD_CFLAGS) -o $@ $< $(TRXD_LDFLAGS)
else
	@echo Not a Transceiver ... skipping trxd
endif


all: $(PROGS)

$(OBJS): %.o: %.c %.h
	$(CC) $(CFLAGS) -c $< -o $@

.c: $(MYLIBS)
	$(CC) $(CFLAGS) -o $@ $@.c $(LDFLAGS)

clean:
	rm -f *.o *.a
	rm -f $(MYLIB) $(PROGS)
	rm -rf *.dSYM

