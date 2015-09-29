#include "trxd.h"

static int exitHandler(EXIT_HANDLE_RESRC *ehResrc)
{
    /* check if library was initialized */
    if (*ehResrc->libStatPtr == PTK716X_STATUS_OK)
    {
        /* close any open devices */
        PTKHLL_DeviceClose (ehResrc->modResrcBase);
        
        /* library was initialized, uninit now */
        PTK716X_LibUninit();
        
        /* Release all OS-dependent resources */
        PTKIFC_UnInit((ehResrc->ifcArgs));
    }
    
    return ((ehResrc->exitCode));
}

/**************************************************************************/

static int PTKHLL_DeviceInit (MODULE_RESRC *moduleResrc)
{
    DWORD count;
    
    
    /* get actual module ID */
    moduleResrc->moduleId = P716xGetFPGACodeTypeFPGAModuleId((volatile unsigned int *)(moduleResrc->BAR0Base + P716x_FPGA_CODE_TYPE));
    
    /* set BAR4 to NULL, for 78110 or Onyx modules */
    if ((moduleResrc->moduleId == P78110_MODULE_ID) || ((moduleResrc->moduleId & 0x000FFF00) == 0x71700))
    {
        moduleResrc->BAR4Base = (BAR_ADDR) NULL;
    }
    
    /* initialize register address and board resource tables */
    P716xInitRegAddr(moduleResrc->BAR0Base,
                     &moduleResrc->p716xRegs,
                     &moduleResrc->p716xBrdResrc,
                     (unsigned int)moduleResrc->moduleId);
    
    /* as this is a DAC example program, verify this module has at least
     * one DAC; if not, don't allow it in the list
     */
    if (moduleResrc->p716xBrdResrc.numDAC == 0)
    {
        return 1;
    }
    
    /* reset all registers to default values */
    P716xResetRegs (&moduleResrc->p716xRegs);
    
    /* load golobal parameter table with default values */
    P716xSetGlobalDefaults(&moduleResrc->p716xBrdResrc,
                           &moduleResrc->p716xGlobalParams);
    
    /* load DAC parameter tables with default values */
    for (count = 0; count < P716x_MAX_DAC_CHANS; count++)
        P716xSetDacDefaults(&moduleResrc->p716xBrdResrc,
                            &moduleResrc->p716xDacParams[count]);
    
    /* load DAC5688 or DAC5681 parameter tables with default values;
     * the 71630/71631 uses the DAC5681.  All others use the DAC5688.
     */
    if ((moduleResrc->moduleId & 0x000FFFF0) == P71630_MODULE_ID)
        DAC5681SetParamsDefaults(&moduleResrc->dac5681Params);
    else
        DAC5688SetParamsDefaults(&moduleResrc->dac5688Params);
    
    return 0;
}

int loadWaveform(void)
{
    // Allocate DMA
    
    // Convert samples to the required format
    
    // Initiate DMA transfer
    
    // Setup DAC parameters
    
    // Setup DAC5688 chip parameters
    
    // Setup more registers for other parameters: PLL, interpolation, etc.
    
    // Retrieve DAC CLK
    
    
    
    return 0;
}

/**************************************************************************/

int main(int argc, char **argv)
{
    IFC_ARGS             ifcCurrent;
    MODULE_RESRC        *moduleResrc   = NULL;
    int                 *IDTable       = (int *)&P716xValidIdTable;
    DWORD                numDevices;

    PTK716X_DMA_HANDLE  *dmaHandle     = NULL;
    PTK716X_DMA_BUFFER   dmaBuf;

    DWORD                libStat       = PTK716X_STATUS_UNDEFINED;
    DWORD                intrStat      = PTK716X_STATUS_OK;
    DWORD                bufStat       = PTK716X_STATUS_OK;


    // To be customized ...
    EXIT_HANDLE_RESRC    exitHdlResrc  =
    {
        TRXD_EXIT_CODE_NO_ERROR,
        NULL,                      // &hDev
        NULL,                      // &moduleResrc
        &libStat,
        &intrStat,
        &bufStat,
        &dmaHandle,
        &dmaBuf,
        NULL,                      // &p716xRegs
        &ifcCurrent
    };

    // Initialize OS-dependent Resources
    PTKIFC_Init(&ifcCurrent);
    
    // initialize the PTK716X library
    libStat = PTK716X_LibInit();
    if (libStat != PTK716X_STATUS_OK)
    {
        exitHdlResrc.exitCode = TRXD_EXIT_CODE_LIBRARY_ERROR;
        return (exitHandler (&exitHdlResrc));
    }
    
    // find and open Pentek devices
    printf ("            Scanning for modules\n");
    moduleResrc = PTKHLL_DeviceFindAndOpen(IDTable, &numDevices);
    if (numDevices == 0)
    {
        // no module found
        exitHdlResrc.exitCode = TRXD_EXIT_CODE_NO_MODULE_FOUND;
        return (exitHandler(&exitHdlResrc));
        
    }
    
    // save module resource base address to exit handler
    exitHdlResrc.modResrcBase = moduleResrc;

    // report BAR addresses
    PTKHLL_DisplayBarAddresses (PROGRAM_ID, moduleResrc);

    // display PCIe information
    displayPcieLinkStatus (moduleResrc);
    
    // display board information
    displayBoardInfo (moduleResrc);
    
    // check for available channels
    //displayChannels (moduleResrc);

    // display EEPROM values
    //displayEEPromValues (moduleResrc);

    // reset all registers to default values
    P716xResetRegs (&moduleResrc->p716xRegs);

    // set the board to be master
    
    // done
    return (exitHandler(&(exitHdlResrc)));
    
}
