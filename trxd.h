#ifndef trxd_h
#define trxd_h

#include <ptk_osdep.h>                             // OS depedency. This should be included first

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

#include <716x.h>                                  // 716x-family general header
#include <716xddc.h>                               // DDC header file

#include "trxd_fn.h"

// PROGRAM_ID - this character string is used for output file names and output messages.
const char PROGRAM_ID[] = "TRXD";


// function declarations to override any previous declarations
//static int PTKHLL_DeviceInit( MODULE_RESRC *moduleResrc );

#endif
