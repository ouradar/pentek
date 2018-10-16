KERNEL := $(shell uname)
MACHINE := $(shell uname -m)
KERNEL_VER := $(shell uname -v)
GIT_BRANCH := $(shell git rev-parse --abbrev-ref HEAD)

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
	ifeq ($(GIT_BRANCH), beta)
		TRXD_CFLAGS += -DBETA_BRANCH
	endif
	TRXD_CFLAGS += -I $(READYFLOW_71620_LINUX)/x86_64/include -I $(READYFLOW_71620_LINUX)/include -I /usr/include -I /usr/local/include
	TRXD_LDFLAGS = $(READYFLOW_71620_LINUX)/x86_64/lib/716xrf.lib -L $(READYFLOW_71620_LINUX)/x86_64/lib -L $(WD_BASEDIR)/lib -L $(WD_BASEDIR)/kplugin -lptk716x -lwdapi$(numeral) $(LDFLAGS)
endif

PROGS = trxd

# The command echo from macOS and Ubuntu needs no -e
ECHO_FLAG = -e
ifneq (, $(findstring Darwin, $(KERNEL_VER)))
	ECHO_FLAG =
endif
ifneq (, $(findstring Ubuntu, $(KERNEL_VER)))
	ECHO_FLAG =
endif

ifeq ($(KERNEL), Darwin)
	# Mac OS X
	CC = clang
	CFLAGS += -D_DARWIN_C_SOURCE -Wno-deprecated-declarations
else
	# Old Debian
	ifeq ($(MACHINE), i686)
		CFLAGS += -D_GNU_SOURCE -D_EXPLICIT_INTRINSIC -msse -msse2 -msse3 -msse4 -msse4.1
		LDFLAGS += -L /usr/lib64
	else
		CFLAGS += -D_GNU_SOURCE
		LDFLAGS += -L /usr/lib64
	endif
endif

showinfo:
	@echo $(ECHO_FLAG) "KERNEL_VER = \033[38;5;15m$(KERNEL_VER)\033[0m"
	@echo $(ECHO_FLAG) "KERNEL = \033[38;5;15m$(KERNEL)\033[0m"
	@echo $(ECHO_FLAG) "MACHINE = \033[38;5;220m$(MACHINE)\033[0m"
	@echo $(ECHO_FLAG) "GIT_BRANCH = \033[38;5;46m$(GIT_BRANCH)\033[0m"

trxd: main.c trxd.c trxd.h trxd_fn.h trxd_fn.c trxd_trig.h trxd_trig.c trxd_pref.h trxd_pref.c
ifdef READYFLOW_71620_LINUX
	@echo $(ECHO_FLAG) "\033[38;5;203m$@\033[0m"
	$(CC) $(TRXD_CFLAGS) -o $@ $< $(TRXD_LDFLAGS)
else
	@echo Not a Transceiver ... skipping trxd
endif

all: showinfo $(PROGS)

clean:
	rm -f *.o *.a
	rm -f $(PROGS)
	rm -rf *.dSYM

install:
	sh scripts/install.sh
