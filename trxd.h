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

/* program defines ------------------------------------------------------ */

#define TRXD_REF_CLK_FREQ           10.0e6         // This can only be 10.0 MHz or 5.0 MHz for 7x621
//#define TRXD_ADC_CLK_FREQ          200.0e6
//#define TRXD_DAC_CLK_FREQ          800.0e6
#define TRXD_BRD_CLK_FREQ          200.0e6         // Clock for the FPGA
//#define TRXD_IF_FREQ                50.0e6
#define TRXD_IF_FREQ                 4.0e6

/* PROGRAM_ID - this character string is used for output file names and
 * output messages.
 */
char *PROGRAM_ID = "TRXD";

/* MODULE_RESOURCES - structure type defination; contains module ID, BAR
 * addresses, etc., as follows:
 *     moduleId      - actual module ID
 *     family        - either PTK_MOD_TYPE_COBALT or PTK_MOD_TYPE_ONYX
 *     hDev          - device handle
 *     BAR0Base      - BAR 0 base address
 *     BAR2Base      - BAR 2 base address
 *     BAR4Base      - BAR 4 base address
 *     p716xRegs     - pointer to the module address table
 *     p716xBrdResrc - pointer to the board resource table
 */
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
    
//    P716x_CDC_PARAMS       p716xCdcParams;
    
    P716x_DAC_CHAN_PARAMS  p716xDacParams;
    DAC5688_PARAMS         dac5688Params;
    PTK716X_DMA_HANDLE    *txDmaHandle;
    PTK716X_DMA_BUFFER     txDmaBuf;
    DWORD                  txBufSize;

    P716x_ADC_CHAN_PARAMS  p716xAdcParams[ 3 ];
    P716x_DDC_CHAN_PARAMS  p716xDdcParams[ 3 ];
    PTK716X_DMA_HANDLE    *rxDmaHandle[ 3 ];
    PTK716X_DMA_BUFFER     rxDmaBuf[ 3 ][ 2 ];
    PTK716X_DMA_BUFFER     mdDmaBuf[ 3 ];
    DWORD                  rxBufSize;
    unsigned int           ddcDecimation;

    void                  *nextDev;
    
    int                    active;
    int                    exitCode;
} MODULE_RESRC;

/* EXIT_HANDLE_RESRC - exit handler resource table, contains information
 * needed by the exit handler to clean up before exit.
 *     exitCode     - exit code
 *     hDevPtr      - device handle pointer
 *     modResrcBase - base address of the module resource tables
 *     libStatPtr   - library status pointer
 *     intrStatPtr  - interrupt status pointer
 *     bufStatPtr
 *     dmaHandlePtr - DMA handle pointer
 *     dmaDataBuf   - DMA buffer pointer
 *     p716xRegs    - register address table pointer
 *     channelPtr   - channel number pointer
 *     ifcArgs      - OS-dependent resource structure pointer
 */
typedef struct EXIT_HANDLE_RESRC
{
    int                   exitCode;
    MODULE_RESRC         *modResrc;
    DWORD                *libStatPtr;
    DWORD                *intrStatPtr;
    DWORD                *bufStatPtr;
    DWORD                *channelPtr;
    IFC_ARGS             *ifcArgs;
} EXIT_HANDLE_RESRC;

enum {
    TRXD_EXIT_CODE_NO_ERROR,
    TRXD_EXIT_CODE_DMA_DATA_ALLOCATION,
    TRXD_EXIT_CODE_CDC_CALC,
    TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL,
    TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC,
    TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT,
    TRXD_EXIT_CODE_SEMAPHORE_ALLOCATION,
    TRXD_EXIT_CODE_SEMAPHORE_TIMEOUT,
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

// function declarations
static int  PTKHLL_DeviceInit (MODULE_RESRC *moduleResrc);
static int  exitHandler (EXIT_HANDLE_RESRC *ehResrc);

// include Pentek High-Level Library routines
#include "ptkhll.c"

// include the functions copied from the example code show_info.c
#include "devinfo.h"

// include some outside functions
#include "trxd_fn.h"

#endif
