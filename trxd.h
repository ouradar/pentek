#ifndef trxd_h
#define trxd_h

#include <ptk_osdep.h>                 /* This should be included first */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

#include <716x.h>                      // 716x-family general header
#include <716xddc.h>                   // DDC header file

#define TRXD_REF_CLK_FREQ           10.0e6         // This can only be 10.0 MHz or 5.0 MHz for 7x621
#define TRXD_DAC_CLK_FREQ          800.0e6         // Maximum DAC5688 output 800 Msps
#define TRXD_BRD_CLK_FREQ          200.0e6         // Clock for the FPGA
#define TRXD_IF_FREQ               400.0e6

#define INTERRUPT_ENABLED            1             // Can't seem to get interrupt working across the fiber bridge
#define NUM_RX                       3
#define NUM_DMA_BUFS                 4

// PROGRAM_ID - this character string is used for output file names and output messages.
const char PROGRAM_ID[] = "TRXD";


// MODULE_RESOURCES - structure type defination; contains module ID, BAR addresses, etc., as follows:
typedef struct MODULE_RESRC
{
    DWORD                  moduleId;
    DWORD                  family;
    PVOID                  hDev;
    DWORD                  slot;
    BAR_ADDR               BAR0Base;
    BAR_ADDR               BAR2Base;
    BAR_ADDR               BAR4Base;
    P716x_REG_ADDR         p716xRegs;
    P716x_DDC_REG_ADDR     p716xDdcRegs;
    P716x_BOARD_RESOURCE   p716xBrdResrc;
    P716x_GLOBAL_PARAMS    p716xGlobalParams;
    
    P716x_DAC_CHAN_PARAMS  p716xDacParams;
    DAC5688_PARAMS         dac5688Params;
    PTK716X_DMA_HANDLE    *txDmaHandle;
    PTK716X_DMA_BUFFER     txDmaBuf;
    unsigned int           txBufSize;

    P716x_ADC_CHAN_PARAMS  p716xAdcParams[ NUM_RX ];
    P716x_DDC_CHAN_PARAMS  p716xDdcParams[ NUM_RX ];
    PTK716X_DMA_HANDLE    *rxDmaHandle[ NUM_RX ];
    PTK716X_DMA_BUFFER     rxDmaBuf[ NUM_RX ][ NUM_DMA_BUFS ];
    PTK716X_DMA_BUFFER     mdDmaBuf[ NUM_RX ];
    unsigned int           rxBufSize;
    unsigned int           ddcDecimation;

    void                  *nextDev;
    
    int                    verb;
    int                    active;
    int                    dacChan;
    int                    loopCount;

    int                    exitCode;
    
    IFC_ARGS              *ifcArgs;
} MODULE_RESRC;

enum {
    TRXD_EXIT_CODE_NO_ERROR,
    TRXD_EXIT_CODE_DMA_DATA_ALLOCATION,
    TRXD_EXIT_CODE_CDC_CALC,
    TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL,
    TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC,
    TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT,
    TRXD_EXIT_CODE_SEMAPHORE_ALLOCATION,
    TRXD_EXIT_CODE_SEMAPHORE_TIMEOUT,
    TRXD_EXIT_CODE_MUTEX_ALLOCATION,
    TRXD_EXIT_CODE_RX0_DMA_ALLOCATION,
    TRXD_EXIT_CODE_RX1_DMA_ALLOCATION,
    TRXD_EXIT_CODE_RX2_DMA_ALLOCATION,
    TRXD_EXIT_CODE_RX0_META_DATA_ALLOCATION,
    TRXD_EXIT_CODE_RX1_META_DATA_ALLOCATION,
    TRXD_EXIT_CODE_RX2_META_DATA_ALLOCATION,
    TRXD_EXIT_CODE_RX_PARAMS,
    TRXD_EXIT_CODE_DDC_FILTER_STAGE1,
    TRXD_EXIT_CODE_DDC_FILTER_STAGE2,
    TRXD_EXIT_CODE_UNKNOWN
};

// function declarations to override any previous declarations
static int  PTKHLL_DeviceInit( MODULE_RESRC *moduleResrc );

// include Pentek High-Level Library routines
#include "ptkhll.c"

// include the functions copied from the example code show_info.c
#include "devinfo.h"

// include some outside functions
#include "trxd_fn.c"

#endif
