#include <ptk_osdep.h>                 /* This should be included first */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

#include <716x.h>                      // 716x-family general header
#include <716xddc.h>                   // DDC header file

/* program defines ------------------------------------------------------ */

#define TRXD_REF_CLK_FREQ          10.0e6
#define TRXD_DAC_CLK_FREQ          800.0e6
#define TRXD_DDC_CLK_FREQ          200.0e6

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
    P716x_BOARD_RESOURCE   p716xBrdResrc;
    DWORD                  geoAddr;

    P716x_GLOBAL_PARAMS    p716xGlobalParams;
    
    P716x_DAC_CHAN_PARAMS  p716xDacParams[P716x_MAX_DAC_CHANS];
    DAC5688_PARAMS         dac5688Params;

    P716x_ADC_CHAN_PARAMS  p716xAdcParams;
    P716x_DDC_CHAN_PARAMS  p716xDdcParams;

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
    PTK716X_DMA_HANDLE  **dmaTxHandlePtr;
    PTK716X_DMA_BUFFER   *dmaTxBuf;
    PTK716X_DMA_HANDLE  **dmaRxHandlePtr[3];
    PTK716X_DMA_BUFFER   *dmaRxBuf[6];
    PTK716X_DMA_BUFFER   *dmaMetaDataBuffer;
    P716x_REG_ADDR       *p716xRegs;
    DWORD                *channelPtr;
    IFC_ARGS             *ifcArgs;
} EXIT_HANDLE_RESRC;

enum {
    TRXD_EXIT_CODE_NO_ERROR,
    TRXD_EXIT_CODE_LIBRARY_ERROR,
    TRXD_EXIT_CODE_NO_MODULE_FOUND,
    TRXD_EXIT_CODE_DMA_DATA_ALLOCATION,
    TRXD_EXIT_CODE_CDC_CALC,
    TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL,
    TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC,
    TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT,
    TRXD_EXIT_CODE_ERROR_SEMAPHORE_ALLOCATION,
    TRXD_EXIT_CODE_ERROR_SEMAPHORE_TIMEOUT,
    TRXD_EXIT_CODE_RX0_DMA_ALLOCATION,
    TRXD_EXIT_CODE_RX1_DMA_ALLOCATION,
    TRXD_EXIT_CODE_RX2_DMA_ALLOCATION,
    TRXD_EXIT_CODE_META_DATA_BUFFER_ALLOCATION,
    TRXD_EXIT_CODE_UNKNOWN
};

/* function declarations */
static int  PTKHLL_DeviceInit (MODULE_RESRC *moduleResrc);
static int  exitHandler (EXIT_HANDLE_RESRC *ehResrc);

/* include Pentek High-Level Library routines */
#include "ptkhll.c"

/* include the functions copied from the example code show_info.c */
#include "devinfo.h"


#include <stdarg.h>

char *RKNow() {
    static char timestr[32];
    time_t utc;
    /* Here is a nice reference: http://www.cplusplus.com/ref/ctime/time.html */
    time(&utc);
    strftime(timestr, 32, "%Y/%m/%d %T", localtime(&utc));
    return timestr;
}

typedef struct RKGlobalParameterStruct {
    char program[64];
    char logfile[64];
    char showColor;
    FILE *stream;
} RKGlobalParamters;

RKGlobalParamters rkGlobalParameters = {{"program"}, {"messages.log"}, 0, 0};

extern RKGlobalParamters rkGlobalParameters;

int RKLog(const char *whatever, ...) {
    va_list args;
    int ret = 0;
    FILE *logFileID = NULL;
    
    if (rkGlobalParameters.logfile[0] != 0)
        logFileID = fopen(rkGlobalParameters.logfile, "a");
    if (logFileID != NULL) {
        if (whatever[0] != '.') {
            if (whatever[0] == '-' || whatever[0] == '*') {
                fprintf(logFileID, "%s\n", RKNow());
            } else {
                fprintf(logFileID, "%s : [%s] ", RKNow(), rkGlobalParameters.program);
            }
        }
        va_start(args, whatever);
        ret = vfprintf(logFileID, whatever, args);
        if (whatever[strlen(whatever) - 1] != '\n')
            fprintf(logFileID, "\n");
        fclose(logFileID);
    }
    if (rkGlobalParameters.stream != NULL) {
        va_start(args, whatever);
        char msg[2048];
        fprintf(rkGlobalParameters.stream, "%s : [%s] ", RKNow(), rkGlobalParameters.program);
        vsprintf(msg, whatever, args);
        int has_ok = (strstr(msg, " OK") != NULL);
        int has_not_ok = (strstr(msg, "ERROR") != NULL);
        int has_warning = (strstr(msg, "WARNING") != NULL);
        if (rkGlobalParameters.showColor) {
            if (has_ok) {
                fprintf(rkGlobalParameters.stream, "\x1B[1;32m");
            } else if (has_not_ok) {
                fprintf(rkGlobalParameters.stream, "\x1B[1;31m");
            } else if (has_warning) {
                fprintf(rkGlobalParameters.stream, "\x1B[1;33m");
            }
        }
        fprintf(rkGlobalParameters.stream, "%s", msg);
        if (rkGlobalParameters.showColor && (has_ok || has_not_ok || has_warning)) {
            fprintf(rkGlobalParameters.stream, "\x1B[0m");
        }
        if (whatever[strlen(whatever) - 1] != '\n') {
            fprintf(rkGlobalParameters.stream, "\n");
        }
        va_end(args);
    }
    return ret;
}


/*************************************************
 *
 *  Integer to string with 3-digit grouping
 */
char *RKIntegerToCommaStyleString(long num) {
    int idx, jdx, kdx;
    static int ibuf = 0;
    static char stringBuffer[8][32];

    sprintf(stringBuffer[ibuf], "%ld", num);
    if (num < 1000) {
        kdx = ibuf;
        ibuf = ibuf == 7 ? ibuf = 0 : ibuf + 1;
        return stringBuffer[kdx];
    } else {
        kdx = (int)(strlen(stringBuffer[ibuf]) - 1) / 3;
        idx = (int)(strlen(stringBuffer[ibuf]) + kdx);
        jdx = 1;
        stringBuffer[ibuf][idx] = '\0';
        while (idx > 0) {
            idx--;
            stringBuffer[ibuf][idx] = stringBuffer[ibuf][idx - kdx];
            if (jdx > 3) {
                jdx = 0;
                stringBuffer[ibuf][idx] = ',';
                kdx--;
            }
            jdx++;
        }
    }
    kdx = ibuf;
    ibuf = ibuf == 7 ? ibuf = 0 : ibuf + 1;
    return stringBuffer[kdx];
}
