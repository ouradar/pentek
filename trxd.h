#include <ptk_osdep.h>                 /* This should be included first */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>

#include <716x.h>                      /* 716x-family general header */

/* program defines ------------------------------------------------------ */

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
    DWORD                 moduleId;
    DWORD                 family;
    PVOID                 hDev;
    DWORD                 slot;
    BAR_ADDR              BAR0Base;
    BAR_ADDR              BAR2Base;
    BAR_ADDR              BAR4Base;
    P716x_REG_ADDR        p716xRegs;
    P716x_BOARD_RESOURCE  p716xBrdResrc;
    DWORD                 geoAddr;

    P716x_GLOBAL_PARAMS   p716xGlobalParams;
    P716x_DAC_CHAN_PARAMS p716xDacParams[P716x_MAX_DAC_CHANS];
    DAC5688_PARAMS        dac5688Params;

    void                 *nextDev;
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
    PVOID                *hDevPtr;
    MODULE_RESRC         *modResrcBase;
    DWORD                *libStatPtr;
    DWORD                *intrStatPtr;
    DWORD                *bufStatPtr;
    PTK716X_DMA_HANDLE  **dmaHandlePtr;
    PTK716X_DMA_BUFFER   *dmaDataBuf;
    P716x_REG_ADDR       *p716xRegs;
    DWORD                *channelPtr;
    IFC_ARGS             *ifcArgs;
} EXIT_HANDLE_RESRC;

enum {
    TRXD_EXIT_CODE_NO_ERROR,
    TRXD_EXIT_CODE_LIBRARY_ERROR,
    TRXD_EXIT_CODE_NO_MODULE_FOUND,
    TRXD_EXIT_CODE_DMA_DATA_ALLOCATION_FAILED,
    TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL,
    TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC,
    TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT,
    TRXD_EXIT_CODE_ERROR_CREATING_SEMAPHORE,
    TRXD_EXIT_CODE_UNKNOWN
};

/* function declarations */
static int  PTKHLL_DeviceInit (MODULE_RESRC *moduleResrc);
static int  exitHandler (EXIT_HANDLE_RESRC *ehResrc);

/* include Pentek High-Level Library routines */
#include "ptkhll.c"

/* include the functions copied from the example code show_info.c */
#include "devinfo.h"
