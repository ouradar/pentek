UNAME := $(shell uname)
UNAME_M := $(shell uname -m)
GIT_BRANCH := $(shell git rev-parse --abbrev-ref HEAD)

$(info UNAME = $(shell echo -e "\033[38;5;15m")${UNAME}$(shell echo -e "\033[0m"))
$(info UNAME_M = $(shell echo -e "\033[38;5;220m")${UNAME_M}$(shell echo -e "\033[0m"))
$(info GIT_BRANCH = $(shell echo -e "\033[38;5;46m")${GIT_BRANCH}$(shell echo -e "\033[0m"))

CFLAGS = -std=gnu99 -O2
ifeq ($(GIT_BRANCH), beta)
CFLAGS += -ggdb
endif

CFLAGS += -march=native -mfpmath=sse -Wall -Wno-unknown-pragmas
CFLAGS += -I headers -I /usr/local/include -I /usr/include -fPIC

LDFLAGS = -L /usr/lib64 -L /usr/local/lib -lradarkit -lfftw3f -lnetcdf -lm -lpthread -lrt

ifdef READYFLOW_71620_LINUX
	numeral := $(shell echo ${WD_BASEDIR} | awk -F'/' '{print $$NF}' |  sed -r 's/.+([0-9]{4}).+/\1/')
	TRXD_CFLAGS = -std=gnu99 -O0 -g -w -DLINUX -DP71620 -DP716x_LNX64_LE -fPIC -DRW_MULTI_THREAD -DREG_WIDTH_64BIT -D_REENTRANT
	ifeq ($(findstring 4.3, $(READYFLOW_71620_LINUX)), 4.3)
		TRXD_CFLAGS += -DREADYFLOW_43
	endif
	ifeq ($(findstring beta, $(GIT_BRANCH)), beta)
		TRXD_CFLAGS += -DBETA_BRANCH
	endif
	TRXD_CFLAGS += -I $(READYFLOW_71620_LINUX)/x86_64/include -I $(READYFLOW_71620_LINUX)/include -I /usr/include -I /usr/local/include
	TRXD_LDFLAGS = $(READYFLOW_71620_LINUX)/x86_64/lib/716xrf.lib -L $(READYFLOW_71620_LINUX)/x86_64/lib -L $(WD_BASEDIR)/lib -L $(WD_BASEDIR)/kplugin -lptk716x -lwdapi$(numeral) $(LDFLAGS)
endif

PROGS = trxd

ifeq ($(UNAME), Darwin)
	CC = clang
	CFLAGS += -D_DARWIN_C_SOURCE
else
	CC = gcc
endif

trxd: main.c trxd.c trxd.h trxd_fn.h trxd_fn.c trxd_trig.h trxd_trig.c
ifdef READYFLOW_71620_LINUX
	@echo -e "\033[38;5;203m$@\033[0m"
	$(CC) $(TRXD_CFLAGS) -o $@ $< $(TRXD_LDFLAGS)
else
	@echo Not a Transceiver ... skipping trxd
endif

all: $(PROGS)

clean:
	rm -f *.o *.a
	rm -f $(PROGS)
	rm -rf *.dSYM

install:
	sh scripts/install.sh
