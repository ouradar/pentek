//
//  trxd_fn.h
//
//  Created by Boon Leng Cheong on 11/4/15.
//
//

#include "trxd_fn.h"

// include the functions copied from the example code show_info.c
#include "devinfo.h"

// include Pentek High-Level Library routines
#include "ptkhll.c"

// -------------------------------------------------------------------------------------------------

void *dataCollector( void *input )
{
    int i, k;
    int status;
    
    MODULE_RESRC *MOD = ( MODULE_RESRC * )input;
    
    int value;
    sem_getvalue( &MOD->semHead, &value );
    RKLog( "Start value of MOD->semHead is %d @ %p", value, &MOD->semHead );

    // Flushes the data in FIFO buffers between PCI and RAM
    for ( i = 0; i < NUM_RX; i++ )
    {
        PTK716X_DMASyncIo( &MOD->rxDmaBuf[ i ][ 0 ] );
        PTK716X_DMASyncIo( &MOD->mdDmaBuf[ i ][ 0 ] );
        BaseboardDelayuS( 100 );
        PTK716X_DMASyncCpu( &MOD->rxDmaBuf[ i ][ 0 ] );
        PTK716X_DMASyncCpu( &MOD->mdDmaBuf[ i ][ 0 ] );
        BaseboardDelayuS( 100 );
    }

    
    if ( ( i = sem_post( &MOD->semHead ) ) )
    {
        RKLog( "ERROR. Failed in posting semHead" );
    }

    RKLog( "dataCollector() started.  rxTic = %d %d %d", MOD->rxTic[ 0 ], MOD->rxTic[ 1 ], MOD->rxTic[ 2 ] );

    int err_count = 0;
    while ( MOD->active )
    {
        #ifdef WAIT_FOR_RX_SEM
        for ( k = 0; k < NUM_RX; k++ )
        {
            status = PTKIFC_SemaphoreWait( MOD->ifcArgs, 4 + k, 0 );
            if ( status != 0 )
            {
                if ( err_count++ < 3 )
                {
                    fprintf( stderr, "Error in PTKIFC_SemaphoreWait()\n" );
                }
                else if ( err_count == 3 )
                {
                    fprintf( stderr, "Last message repeated 3 times.\n" );
                    break;
                }
            }
        }
        #endif
        status = PTKIFC_SemaphoreWait( MOD->ifcArgs, 0, 0 );
        if ( status != 0 )
        {
            if ( err_count++ < 3 )
            {
                fprintf( stderr, "Error in PTKIFC_SemaphoreWait()\n" );
            }
            else if ( err_count == 3 )
            {
                fprintf( stderr, "Last message repeated 3 times.\n" );
                break;
            }
        }
        if ( ( MOD->txTic - 1 ) % 500 == 0 )
        {
            printf( "\033[1;35m <-   dacDmaIntHandler\033[0m   %8zu   (loopCount:%d)\n", MOD->txTic, MOD->loopCount );
            printf( "\033[1;37m   -> adcDmaIntHandler\033[0m   \033[32m%8zu  \033[33m%8zu  \033[36m%8zu\033[0m\n", MOD->rxTic[ 0 ], MOD->rxTic[ 1 ]  , MOD->rxTic[ 2 ] );
            //for ( k = 0; k < NUM_RX; k++ )
            //{
            //    printf( "\033[1;3%dm   -> adcDmaIntHandler[%d]\033[0m   %zu\n", (k > 1 ? 6 : k + 2), k, MOD->rxTic[ k ] );
            //}
        }
    }

    RKLog( "dataCollector() ending ...  rxTic / rxLost = %d / %d   %d / %d   %d / %d",
          MOD->rxTic[ 0 ], MOD->rxLost[ 0 ], MOD->rxTic[ 1 ], MOD->rxLost[ 1 ], MOD->rxTic[ 2 ], MOD->rxLost[ 2 ] );

    printf( "\033[1;37m" );

    RKLog( "Writing last frame of data ..." );

    printf( "\033[0m" );

    // There is a MATLAB script vis.m in this collection. Use it to view the data in MATLAB.
    FILE *fid = fopen( "test.bin", "w" );
    int16_t np = NUM_RX_DMA_BUFS;
    fwrite(&np, sizeof(uint32_t), 1, fid);
    fwrite(&MOD->rxGateCount, sizeof(uint32_t), 1, fid);
    for ( i = 0; i < NUM_RX; i ++ )
    {
//        fwrite( MOD->rxHostBuf[ i ], sizeof(char), np * MOD->rxBufSize, fid );
        for ( k = 0; k < np; k++) {
            fwrite( &MOD->rxHostBuf[ i ][ k * MOD->rxBufSize ], sizeof(cint16_t), MOD->rxGateCount, fid );
        }
    }
    fclose(fid);
    
    // Signal the main thread
    if ( ( i = sem_post( &MOD->semHead ) ) )
    {
        RKLog( "ERROR. Failed in posting semHead" );
    }

    return (void *)NULL;
}

// -------------------------------------------------------------------------------------------------

void *boardBusMonitor( void *input )
{
    int status;
    
    MODULE_RESRC *moduleResrc = ( MODULE_RESRC * )input;
    
    while ( moduleResrc->active )
    {
        status = P716xGetClkCtrlStatCdcStatus( moduleResrc->p716xRegs.clockControlStatus, P716x_CDC_CLKB, P716x_CDC_CLK_STAT_DETECT );
        if ( status != P716x_CLK_CTRL_STAT_CDC_CLKB_DETECTED )
        {
            RKLog( "Ref clock not detected." );
        }
        
        status = P716xGetDacInterruptStatus( moduleResrc->p716xRegs.dacRegs[ 0 ].interruptStatus, P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT );
        if ( status == P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT )
        {
            RKLog( "DAC clock not detected." );
        }
        
        P716x_REG_READ( moduleResrc->p716xRegs.clockControlStatus, status );
        if ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) == 0 )
        {
            RKLog( "CDC Clock A not locked." );
        }
        if ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) == 0 )
        {
            RKLog( "CDC Clock B not locked." );
        }
        
        // Bit 7 (MSG) of the first register STATUS0 of DAC5688 is PLL_lock (pg 15 of DAC5688 manual)
	if ( moduleResrc->dac5688Params.pllEna == DAC5688_CONFIG26_PLL_ENABLE )
        {
            unsigned char pllLock = DAC5688_REG_READ( ( unsigned int * )moduleResrc->p716xRegs.dacRegs[ 0 ].serialAddr, 0 ) & 0x80;
            if ( ! pllLock )
            {
                RKLog( "PLL on DAC5688 is not locked." );
            }
        }
        
        sleep( 1 );
    }
    
    return ( void * )NULL;
}

// -------------------------------------------------------------------------------------------------

int exitHandler( MODULE_RESRC *moduleResrc )
{
    int i, k;
    DWORD status;
    
    // Abort Tx DMA
    status = PTK716X_intDisable( moduleResrc->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1, P716x_DAC_INTR_ALL );
    if ( status != PTK716X_STATUS_OK )
    {
        RKLog( "Error disabling interrupt of DAC." );
    }
    RKLog( "DAC interrupt aborted." );

    P716xDacDmaAbort( &moduleResrc->p716xRegs, P716x_DAC1 );
    
    // Free the DAC DMA buffer
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++ )
    {
        if ( moduleResrc->txDmaBuf[ k ].usrBuf != NULL )
        {
            PTK716X_DMAFreeMem( moduleResrc->txDmaHandle, &moduleResrc->txDmaBuf[ k ] );
        }
    }
    if ( moduleResrc->verb )
    {
        RKLog( "Closing DAC DMA ..." );
    }
    PTK716X_DMAClose( moduleResrc->hDev, moduleResrc->txDmaHandle );
    //PTKIFC_SemaphoreDestroy( moduleResrc->ifcArgs, 0 );

    for ( i = 0; i < NUM_RX; i++ )
    {
        // Clear Trigger
        P716xSetAdcGateTrigCtrlTriggerClearState( moduleResrc->p716xRegs.adcRegs[i].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RESET );

        P716xAdcDmaAbort( &moduleResrc->p716xRegs, P716x_ADC1 + i );

        // Abort Rx DMA
        status = PTK716X_intDisable( moduleResrc->hDev, PTK716X_PCIE_INTR_ADC_ACQ_MOD1 << i, P716x_ADC_INTR_LINK_END );
        if ( status != PTK716X_STATUS_OK )
        {
            RKLog( "Error disabling interrupt of ADC[%d].", i );
        }
        RKLog( "ADC[%d] interrupt aborted.", i );

    }
    
    BaseboardDelayuS( 100 );
    
    // Free the ADC DMA buffers
    for ( i = 0; i < NUM_RX; i++ )
    {
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            if ( moduleResrc->rxDmaBuf[ i ][ k ].usrBuf != NULL )
            {
                if ( moduleResrc->verb > 2 )
                {
                    RKLog( " - buf[%d][%d] @ %p", i, k, &moduleResrc->rxDmaBuf[ i ][ k ] );
                }
                PTK716X_DMAFreeMem( moduleResrc->rxDmaHandle[ i ], &moduleResrc->rxDmaBuf[ i ][ k ] );
            }
            if ( moduleResrc->mdDmaBuf[ i ][ k ].usrBuf != NULL ) {
                if ( moduleResrc->verb > 2 )
                {
                    RKLog( " -  md[%d][%d] @ %p", i, k, &moduleResrc->mdDmaBuf[ i ][ k ] );
                }
                PTK716X_DMAFreeMem( moduleResrc->rxDmaHandle[ i ], &moduleResrc->mdDmaBuf[ i ][ k ] );
            }
        }
        free( moduleResrc->rxHostBuf[ i ] );
        if ( moduleResrc->verb )
        {
            RKLog( "Closing ADC[%d] DMA ...", i );
        }
        PTK716X_DMAClose( moduleResrc->hDev, moduleResrc->rxDmaHandle[ i ] );
        //PTKIFC_SemaphoreDestroy( moduleResrc->ifcArgs, 4 + i );
    }

//    PTKIFC_MutexDestroy( moduleResrc->ifcArgs, 0 );

    if ( moduleResrc->verb )
    {
        RKLog( "Closing device ..." );
    }

    // Library was initialized, uninit now
    PTK716X_LibUninit();
    
    // Release all OS-dependent resources
    PTKIFC_UnInit( moduleResrc->ifcArgs );
    
    // Free all the malloc() correspondence
    free( moduleResrc->ifcArgs );
    
    // Release my creations
    sem_destroy( &moduleResrc->semHead );

    if ( moduleResrc->verb )
    {
        RKLog( "All done." );
    }

    RKLog("%p / %p\n", moduleResrc, moduleResrc->nextDev);
    // Close the devices
    PTKHLL_DeviceClose( moduleResrc );

    return TRXD_EXIT_CODE_NO_ERROR;
}

// -------------------------------------------------------------------------------------------------

//
// NOTE: This function will be called by PTKHLL_DeviceFindAndOpen()
//

int PTKHLL_DeviceInit( MODULE_RESRC *moduleResrc )
{
    int i, k;
    
    // Get actual module ID
    moduleResrc->moduleId = P716xGetFPGACodeTypeFPGAModuleId( ( volatile unsigned int * )( moduleResrc->BAR0Base + P716x_FPGA_CODE_TYPE ) );
    
    // Set BAR4 to NULL, for 78110 or Onyx modules
    if ( ( moduleResrc->moduleId == P78110_MODULE_ID ) || ( ( moduleResrc->moduleId & 0x000FFF00 ) == 0x71700 ) )
    {
        moduleResrc->BAR4Base = ( BAR_ADDR )NULL;
    }
    
    // Initialize register address and board resource tables
    P716xInitRegAddr( moduleResrc->BAR0Base, &moduleResrc->p716xRegs, &moduleResrc->p716xBrdResrc, ( unsigned int )moduleResrc->moduleId );
    
    P716xInitDdcRegAddr( moduleResrc->BAR2Base, &moduleResrc->p716xDdcRegs );

    //P716xInitBFormRegAddr( moduleResrc->BAR2Base, &moduleResrc->p716xBFormRegs );
    
    // Reset all registers to default values
    P716xResetRegs( &moduleResrc->p716xRegs );
    //DAC5688ResetDac5688Regs( moduleResrc->p716xRegs.dacRegs[ 0 ].serialAddr );
    
    // Load global parameter table with default values
    P716xSetGlobalDefaults( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xGlobalParams );
    
    // Load DAC parameter tables with default values
    P716xSetDacDefaults( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xDacParams );
    
    // Load DAC5688 parameter tables with default values;
    DAC5688SetParamsDefaults( &moduleResrc->dac5688Params );
    
    // Set all buffers to NULL
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++ )
    {
        moduleResrc->txDmaBuf[ k ].usrBuf = NULL;
    }

    // Load ADC & DDC parameter rables with default values
    for ( i = 0; i < NUM_RX; i++ )
    {
        P716xSetAdcDefaults( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xAdcParams[ i ] );
        P716xSetDdcDefaults( &moduleResrc->p716xDdcParams[ i ] );
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            moduleResrc->rxDmaBuf[ i ][ k ].usrBuf = NULL;
            moduleResrc->mdDmaBuf[ i ][ k ].usrBuf = NULL;
        }
    }
    
    BaseboardDelayuS( 500 );
    
    return 0;
}

// -------------------------------------------------------------------------------------------------

int moduleAllocVerbose( MODULE_RESRC **modRes, const int verb )
{
    int                  i, k;
    DWORD                status;
    IFC_ARGS            *ifcArgs;
    
    int                 *IDTable = ( int * )&P716xValidIdTable;
    

    char                name[64];

    sprintf(name, "%s<Transceiver>%s",
            rkGlobalParameters.showColor ? RKGetBackgroundColor() : "", rkGlobalParameters.showColor ? RKNoColor : "");

    // Initialize OS-dependent Resources: a mutex and 10 semaphores.
    // There is no need to use PTKIFC_SemaphoreCreate() anymore.
    ifcArgs = ( IFC_ARGS * )malloc( sizeof( IFC_ARGS ) );
    if (PTKIFC_Init( ifcArgs ) != 0) {
        RKLog("Error in PTKIFC_Init()\n");
    }

    RKLog( "%s ifcArg @ %p  %p\n", name, ifcArgs, ifcArgs->mutex );
    for (k = 0; k < IFC_MAX_THREAD; k++) {
        printf( "k = %d  %p\n", k, &ifcArgs->semHandle[ k ] );
    }

    
    // Initialize the PTK716X library
    status = PTK716X_LibInit();
    if ( status != PTK716X_STATUS_OK )
    {
        RKLog( "%s Error initializing the library.", name );
        return EXIT_FAILURE;
    }
    
    // Find and open a Pentek device
    if ( verb )
    {
        RKLog( "%s Scanning for modules ...", name );
    }
    MODULE_RESRC *MOD = PTKHLL_DeviceFindAndOpen( IDTable, &status );
    if ( status == 0 )
    {
        // No module found
        RKLog( "%s Error. Could not find any transceiver modules.", name );
        return EXIT_FAILURE;
    }
    else if ( status > 1 )
    {
        // More than one module found, select the very first one or modify next time.
        PTKHLL_DeviceSelect( MOD );
    }

    if ( MOD->moduleId == P71641_MODULE_ID || MOD->moduleId == P71741_MODULE_ID )
    {
        RKLog( "%s Error: I should have incorporated some codes for 641 or 741\n", name );
        return EXIT_FAILURE;
    }

    // Copy over the ifc, etc.
    MOD->exitCode = TRXD_EXIT_CODE_NO_ERROR;
    MOD->ifcArgs = ifcArgs;

    // Other parameters that I added, we can use MOD->name from now on
    strncpy(MOD->name, name, 63);
    MOD->verb = verb;
    MOD->active = 1;
    MOD->loopCount = 16;
    MOD->useInternalClock = false;
    MOD->ddcDecimation = MOD->p716xBrdResrc.DDCDecMin;
    MOD->txBufSize = TRXD_MAX_TX_SAMPLES * sizeof( cint16_t );
    MOD->rxBufSize = TRXD_MAX_RX_SAMPLES * sizeof( cint16_t );
    MOD->rxGateCount = TRXD_MAX_RX_SAMPLES;
    MOD->fid = NULL;

    // Derived expected returns for sanity checks
    MOD->expectedTxCaptureCount = MOD->txBufSize * NUM_TX_DMA_BUFS / sizeof( cint16_t );
    
    // My own semaphore
    if ( sem_init( &MOD->semHead, 0, 0 ) )
    {
        RKLog( "%s Error initializing the semaphore for MOD->semHead.", MOD->name );
    }
    
    // Display some information
    if ( MOD->verb > 1 )
    {
        printf( "\n" );
        
        // Report BAR addresses
        PTKHLL_DisplayBarAddresses( PROGRAM_ID, MOD );
        
        // Display PCIe information
        displayPcieLinkStatus( MOD );
        
        // Display board information
        displayBoardInfo( MOD );
        
        // Display some other information of the board
        if ( MOD->verb > 2 )
        {
            // check for available channels
            displayChannels( MOD );
            
            // display EEPROM values
            displayEEPromValues( MOD );
        }
        
        printf( "\n" );
        
        RKLog( ">%s p716xRegs @ %p   p716xBrdResrc @ %p   moduleId = %lu",
              MOD->name, &MOD->p716xRegs, &MOD->p716xBrdResrc, MOD->moduleId );
        
        RKLog( ">%s DAC Default @ %s Hz    ADC Default @ %s Hz",
              MOD->name, RKIntegerToCommaStyleString( MOD->p716xBrdResrc.dacDefaultFreq ), RKIntegerToCommaStyleString( MOD->p716xBrdResrc.adcDefaultFreq ) );
        
        RKLog( ">%s numDAC = %d   numDDC = %d (DecMin = %d)",
              MOD->name, MOD->p716xBrdResrc.numDAC, MOD->p716xBrdResrc.numDDC, MOD->p716xBrdResrc.DDCDecMin );
    }
    
//    P716xDacDmaAbort( &MOD->p716xRegs, P716x_DAC1 );
//    for ( i = 0; i < NUM_RX; i++ )
//    {
//        P716xAdcDmaAbort( &MOD->p716xRegs, P716x_ADC1 + i );
//    }

    if ( MOD->verb )
    {
        RKLog( ">%s Allocating DMA data buffers ...", MOD->name );
    }
    
    // Open a DMA channel for output
    unsigned int dmaChannel = 0;
    
    status = PTK716X_DMAOpen( MOD->hDev, dmaChannel, &MOD->txDmaHandle );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
        RKLog( "%s Error opening TX DMA.", MOD->name );
        return exitHandler( MOD );
    }
    if ( MOD->verb )
    {
        RKLog( ">%s TX DMA opened.", MOD->name );
    }
    
    // Allocate the DMA data buffer
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++ ) {
        status = PTK716X_DMAAllocMem( MOD->txDmaHandle, MOD->txBufSize, &MOD->txDmaBuf[ k ], TRUE );
        //status = PTK716X_DMAAllocMem( MOD->txDmaHandle, MOD->txBufSize / NUM_TX_DMA_BUFS, &MOD->txDmaBuf[ k ], TRUE );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_DMA_DATA_ALLOCATION;
            RKLog( "Error allocating TX DMA buf[%d].", k );
            return exitHandler( MOD );
        }
        if ( MOD->verb > 1 )
        {
            RKLog( " - buf[%d] @ %p", k, &MOD->txDmaBuf[ k ] );
        }
    }
    // Set the tx counter to 0
    MOD->txTic = 0;
    
    // Open a DMA channel for each input
    for ( i = 0; i < NUM_RX; i++ )
    {
        // Use a different channel than the previous
        dmaChannel++;
        
        status = PTK716X_DMAOpen( MOD->hDev, dmaChannel, &MOD->rxDmaHandle[ i ] );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
            RKLog( "ERROR. Unable to open ADC DMA[%d].", i );
            return exitHandler( MOD );
        }
        if ( MOD->verb )
        {
            RKLog( ">%s RX DMA[%d] opened.", MOD->name, i );
        }
        
        // Use multiple (NUM_RX_DMA_BUFS) buffers per DMA
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            // DDC data for input [ i ]
            status = PTK716X_DMAAllocMem( MOD->rxDmaHandle[ i ], MOD->rxBufSize, &MOD->rxDmaBuf[ i ][ k ], TRUE );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_ADC0_DMA_ALLOCATION + i;
                RKLog( "%s ERROR. Failed to allocate receive ADC DMA buf[%d][%d]", MOD->name, i, k );
                return exitHandler( MOD );
            }
            if ( MOD->verb > 2 )
            {
                RKLog( ">%s - buf[%d][%d] @ %p", MOD->name, i, k, &MOD->rxDmaBuf[ i ][ k ] );
            }
            memset( MOD->rxDmaBuf[ i ][ k ].usrBuf, 0x5a, MOD->rxBufSize );
            
            // Metadata for input[ i ]
            status = PTK716X_DMAAllocMem( MOD->rxDmaHandle[ i ], P716x_META_DATA_BUF_SIZE, &MOD->mdDmaBuf[ i ][ k ], TRUE );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_ADC0_META_DATA_ALLOCATION + i;
                RKLog( "ERROR. Failed to allocate metadata ADC DMA buf[%d][%d].", i, k );
                return exitHandler( MOD );
            }
            if ( MOD->verb > 2 )
            {
                RKLog( ">%s -  md[%d] @ %p", MOD->name, i, &MOD->mdDmaBuf[ i ] );
            }
        }
        
        // Actual data is in 16-bit I, 16-bit Q
        MOD->rxHostBuf[ i ] = ( char * )malloc( NUM_RX_DMA_BUFS * MOD->rxBufSize );

        // Set the rx counter to 0
        MOD->rxTic[ i ] = 0;
    }
    
//    status = PTKIFC_MutexCreate( MOD->ifcArgs, 0 );
//    if ( status != PTK716X_STATUS_OK )
//    {
//        MOD->exitCode = TRXD_EXIT_CODE_MUTEX_ALLOCATION;
//        RKLog( "ERROR. Failed to allocate mutex." );
//        return exitHandler( MOD );
//    }

    MOD->trig = trigModuleAlloc( MOD->BAR2Base );

    // Assign the output pointer for return
    *modRes = MOD;

    return 0;
}

// -------------------------------------------------------------------------------------------------

int moduleAlloc( MODULE_RESRC **MOD )
{
    return moduleAllocVerbose( MOD, 1 );
}

// -------------------------------------------------------------------------------------------------
//
// 716xInitXXXXRegs() − applies parameter table to registers
//
int moduleInit( MODULE_RESRC *MOD )
{
    int   i, k;
    DWORD status;
    unsigned int ret;
    
    struct timeval t0, t1;
    
    if ( NUM_RX_DMA_BUFS == 1 )
    {
        MOD->exitCode = TRXD_EXIT_CODE_INVALID_PREPROCESSOR;
        RKLog( "I am not programmed to execute single-descriptor operations." );
        return exitHandler( MOD );
    }
    
    //MOD->rxGateCount = TRXD_MAX_RX_SAMPLES;
    
    // -------------------------------------------------- clock / sync --------------------------------------------------
    
    MOD->p716xGlobalParams.extRefClkFreq               = TRXD_REF_CLK_FREQ;
    MOD->p716xGlobalParams.brdClkFreq                  = TRXD_BRD_CLK_FREQ;
    MOD->p716xGlobalParams.clockAFreq                  = TRXD_BRD_CLK_FREQ;
    MOD->p716xGlobalParams.clockBFreq                  = TRXD_BRD_CLK_FREQ;                                // DAC's maximum input rate is 250 MHz
    if ( MOD->useInternalClock )
    {
        MOD->p716xGlobalParams.sbusParams.clockMaster      = P716x_SBUS_CTRL1_CLK_MASTER_ENABLE;
        MOD->p716xGlobalParams.sbusParams.vcxoOutput       = P716x_SBUS_CTRL1_VCXO_OUT_ENABLE;
        MOD->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_VCXO_SBUS_CLKA_REF; // Internal clock
    } else {
        MOD->p716xGlobalParams.sbusParams.clockMaster      = P716x_SBUS_CTRL1_CLK_MASTER_DISABLE;
        MOD->p716xGlobalParams.sbusParams.vcxoOutput       = P716x_SBUS_CTRL1_VCXO_OUT_ENABLE;
        MOD->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_VCXO_EXT_CLK_REF;    // use external 10-MHz clock as reference
    }
    MOD->p716xGlobalParams.sbusParams.clockASource     = P716x_CLK_CTRL_STAT_FPGA_CLKA_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock A
    MOD->p716xGlobalParams.sbusParams.clockBSource     = P716x_CLK_CTRL_STAT_FPGA_CLKB_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock B

    if ( MOD->verb )
    {
        RKLog( ">%s ERef @ %11s Hz", MOD->name, RKIntegerToCommaStyleString( MOD->p716xGlobalParams.extRefClkFreq ) );
        RKLog( ">%s FPGA @ %11s Hz", MOD->name, RKIntegerToCommaStyleString( MOD->p716xGlobalParams.brdClkFreq ) );
        RKLog( ">%s  ADC @ %11s Hz", MOD->name, RKIntegerToCommaStyleString( MOD->p716xGlobalParams.clockAFreq ) );
        RKLog( ">%s  DAC @ %11s Hz", MOD->name, RKIntegerToCommaStyleString( MOD->p716xGlobalParams.clockBFreq ) );
    }
    
    status = P716xCdcCalcDividers( &MOD->p716xRegs,
                                  &MOD->p716xGlobalParams.cdcParams,
                                  MOD->p716xGlobalParams.brdClkFreq,
                                  MOD->p716xGlobalParams.extRefClkFreq );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_BAD_CDC_PARAMS_FOR_REF_CLK;
        RKLog( "%s Unable to derive CDC parameters for the reference clock.", MOD->name );
        return exitHandler( MOD );
    }

    status = P716xValidateBrdClkFreq( &MOD->p716xGlobalParams, &MOD->p716xRegs );
    if ( status != PTK716X_STATUS_OK )
    {
         RKLog( "%s ERROR. Unable to program clock as specified. Error code = %x", MOD->name, status );
    }

    
    P716xDacSampFreqValidate( &MOD->p716xRegs, TRXD_BRD_CLK_FREQ, TRXD_BRD_CLK_FREQ, 0, &status );
    RKLog( ">%s divValuePtr = %x\n", MOD->name, status );

    // Apply the global register parameters table: CDC, SBUS, ADC, DDC, DAC, etc.
    P716xInitGlobalRegs( &MOD->p716xGlobalParams, &MOD->p716xRegs );
    
    // Wait for clocks to lock
    if ( !MOD->useInternalClock )
    {
        RKLog( "%s Waiting for REF clock to lock ...", MOD->name );
        do
        {
            P716x_REG_READ( MOD->p716xRegs.clockControlStatus, status );
        } while ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) == 0 || ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) == 0 );
        // Bit 7 (MSG) of the first register STATUS0 of DAC5688 is PLL_lock (pg 15 of DAC5688 manual)
        RKLog( "%s Clocks locked.", MOD->name );
    }

    // ---------------------------------------------------- ADC / DDC setup -----------------------------------------------------
    
    rxInit( MOD );

    // -------------------------------------------------- DAC / DUC parameters ---------------------------------------------------

    //    txInit( MOD );

    trigModuleInit( MOD->trig );

    //loadWaveform( MOD );
    makeHops( MOD );

    txInit( MOD );
    return 0;
}

void rxInit( MODULE_RESRC *MOD )
{
    int i, k;
    DWORD status;
    
    for ( i = 0; i < NUM_RX; i++ )
    {
        P716xAdcDmaAbort( &MOD->p716xRegs, P716x_ADC1 + i );
    }
    
    // -------------------------------------------------- ADC / DDC parameters --------------------------------------------------

    for ( i = 0; i < NUM_RX; i++ )
    {
        MOD->p716xAdcParams[ i ].dataSource          = P716x_ADC_DATA_CTRL_DATA_SRC_ADC_1 + i;
        MOD->p716xAdcParams[ i ].dataPackMode        = P716x_ADC_DATA_CTRL_PACK_MODE_IQ_DATA_PACK;
        MOD->p716xAdcParams[ i ].dataSelect          = P716x_ADC_DATA_CTRL_USR_DATA_SEL_USER;
        MOD->p716xAdcParams[ i ].rateDivide          = 1;
        MOD->p716xAdcParams[ i ].userDataValidEnable = P716x_ADC_GATE_TRIG_CTRL_USER_DVAL_ENABLE;
        MOD->p716xAdcParams[ i ].timestamp           = P716x_ADC_DATA_CTRL_TIMESTAMP_ENABLE;
        MOD->p716xAdcParams[ i ].gateTrigEnable      = P716x_ADC_GATE_TRIG_CTRL_GATE_TRIG_IN_ENABLE;
        
        MOD->p716xDdcParams[ i ].tuningFreq          = TRXD_IF_FREQ;
        MOD->p716xDdcParams[ i ].iDataInputSel       = P716x_DDC_INP_MUX_CTRL_DDC_IDATA_SEL_ADC1 + i;
        MOD->p716xDdcParams[ i ].qDataInputSel       = P716x_DDC_INP_MUX_CTRL_DDC_QDATA_SEL_ZERO;
        MOD->p716xDdcParams[ i ].cmplxInput          = P716x_DDC_INP_MUX_CTRL_CMPLX_INP_DISABLE;
        MOD->p716xDdcParams[ i ].accSync             = P716x_DDC_CH_CTRL1_ACC_SYNC_ENABLE;
        MOD->p716xDdcParams[ i ].firStage2           = P716x_DDC_CH_CTRL1_ST2_FIR_ENABLE;
        MOD->p716xDdcParams[ i ].offsetSpectrum      = P716x_DDC_CH_CTRL2_OFST_SPEC_DISABLE;
        MOD->p716xDdcParams[ i ].inverseSpectrum     = P716x_DDC_CH_CTRL2_INVRS_SPEC_DISABLE;
        MOD->p716xDdcParams[ i ].ddcOut              = P716x_DDC_CH_CTRL2_DDC_OUT_ENABLE;
        MOD->p716xDdcParams[ i ].fmtrSync            = P716x_DDC_CH_CTRL2_FMTR_SYNC_ENABLE;
        MOD->p716xDdcParams[ i ].coreSync            = P716x_DDC_CORE_CTRL_CORE_SYNC_ENABLE;
        
        MOD->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE1 ].firSync  = P716x_DDC_CH_CTRL2_ST1_FIR_SYNC_ENABLE;
        MOD->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE2 ].firSync  = P716x_DDC_CH_CTRL2_ST2_FIR_SYNC_ENABLE;
        
        status = PTKHLL_VerifyRamPath( P716x_ADC1 + i, &MOD->p716xRegs, &MOD->p716xAdcParams[ i ] );
        if ( status == 0 )
        {
            RKLog( "%s INFO : No onboard RAM available for ADC channel %d.", MOD->name, i );
        }
        else
        {
            RKLog( ">%s ADC[%d] RAM path activated.", MOD->name, i );
        }
        
        unsigned int actualDecimation = 0;
        
        k = P716xCalcDdcStageDecimation( MOD->ddcDecimation,
                                        &MOD->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE1 ].decimation,
                                        &MOD->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE2 ].decimation,
                                        &actualDecimation,
                                        &MOD->p716xDdcParams[ i ].firStage2,
                                        &MOD->p716xBrdResrc );
        
        // If there was an error setting the decimation ratio
        if ( k )
        {
            RKLog( ">%s Decimation[%d] reset to %d", MOD->name, i, actualDecimation );
        }
    }
    
    // Initialize address table of all the receive channels
    for ( i = 0; i < NUM_RX; i++ )
    {
        status = P716xInitAdcRegs( &MOD->p716xAdcParams[ i ], &MOD->p716xRegs, i );
        if ( status )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ADC_PARAMS;
            RKLog( "%s ERROR. Unable to apply ADC parameters for cahnnel %d.", MOD->name, i );
            return exitHandler( MOD );
        }
        
        // Somehow no return from this function
        P716xInitDdcRegs( &MOD->p716xDdcParams[ i ], &MOD->p716xDdcRegs, i, MOD->p716xGlobalParams.brdClkFreq );
        
        status = PTKHLL_DdcLoadFilter( MOD->moduleId, P716x_ADC1 + i, P716x_DDC_STAGE1, &MOD->p716xDdcRegs, &MOD->p716xDdcParams[ i ] );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE1;
            RKLog( "%s Error setting stage 1 DDC filter.", MOD->name );
            return exitHandler( MOD );
        }
        RKLog( ">%s Stage 1 DDC[%d] filter set.", MOD->name, i );
        
        if ( MOD->p716xDdcParams[ i ].firStage2 == P716x_DDC_CH_CTRL1_ST2_FIR_ENABLE )
        {
            status = PTKHLL_DdcLoadFilter( MOD->moduleId, P716x_ADC1 + i, P716x_DDC_STAGE2, &MOD->p716xDdcRegs, &MOD->p716xDdcParams[ i ] );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE2;
                RKLog( "Error setting stage 2 DDC filter." );
                return exitHandler( MOD );
            }
            RKLog( ">%s Stage 2 DDC[%d] filter set.", MOD->name, i );
        }
    }
    
    // Receive link list & descriptors
    P716x_ADC_TRIG_CTRL_LLIST_DEFINITION  rxLListDef;
    P716x_ADC_DMA_LLIST_DESCRIPTOR        rxDmaDesc;
    
    // Setting up the channel triggering
    for ( i = 0; i < NUM_RX; i++ )
    {
        // Trigger setup for the channel
        P716xSetAdcGateTrigCtrlTriggerClearState( MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RESET );
        P716xSetAdcGateTrigCtrlTriggerMode(       MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_MODE_TRIG );
        P716xSetAdcGateTrigCtrlTrigLinkListState( MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_LLIST_RESET );
        
        // NOTE: .length is in number of 32−bit words.
        rxLListDef.delay = 1;
        rxLListDef.repeat = 1;                                                                  // Repetitions per trigger
//        rxLListDef.length = ( MOD->rxBufSize >> 2 ) - 1;                                        // The last index
        rxLListDef.length = MOD->rxGateCount - 1;                                      // The last index
        rxLListDef.linkCtrl = P716x_ADC_ICTRL_LLIST_NEXT_LINK_CTRL_TRIG;
        
        // Apply the link list definition, set the link list start index to 0
        P716xInitAdcTrigCtrlLListLink( &rxLListDef, &MOD->p716xRegs, P716x_ADC1 + i, 0 );
        P716xSetAdcTrigLinkedListStart( MOD->p716xRegs.adcRegs[ i ].trigCtrlLListStart, 0 );
        
        // Return the trigger clear bit to 0, release trigger linked list state machine from reset
        P716xSetAdcGateTrigCtrlPpsLatchState(     MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_PPS_LATCH_ENABLE );
        P716xSetAdcGateTrigCtrlTrigLinkListState( MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_LLIST_RUN );
        P716xSetAdcGateTrigCtrlTriggerClearState( MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RUN );
        
        // Reset the DMA linked list engine and FIFO
        P716xAdcDmaReset( &MOD->p716xRegs, P716x_ADC1 + i );
        
        // Setup and apply the descriptor
        int dnum = 0;
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            // Descriptors for data
            rxDmaDesc.linkCtrlWord
            = ( ( dnum + 1 ) << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
            | P716x_ADC_DMA_CWORD_START_MODE_AUTO
            | P716x_ADC_DMA_CWORD_META_DATA_MODE_STORE;
//            rxDmaDesc.xferLength = MOD->rxBufSize;
            rxDmaDesc.xferLength = MOD->rxGateCount * sizeof( cint16_t );
            P716xSetAdcDmaLListDescriptorAddress( MOD->rxDmaBuf[ i ][ k ].kernBuf, &rxDmaDesc.mswAddress, &rxDmaDesc.lswAddress );
            if ( MOD->verb > 2 )
            {
                RKLog( ">%s - dmaDescriptor.linkCtrlWord = 0x%08x", MOD->name, rxDmaDesc.linkCtrlWord );
            }
            // Apply the descriptor parameters
            P716xInitAdcDmaLListDescriptor( &rxDmaDesc, &MOD->p716xRegs, P716x_ADC1 + i, dnum++ );
            
            // Descriptors for corresponding metadata
            if ( k < ( NUM_RX_DMA_BUFS - 1 ) )
            {
                // Not the last descriptor
                rxDmaDesc.linkCtrlWord
                = ( ( dnum + 1 ) << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                | P716x_ADC_DMA_CWORD_META_DATA_LINK_META_DATA
                | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                | P716x_ADC_DMA_CWORD_PAYLOAD_SIZE_512
                | P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE;
            }
            else
            {
                // The last descriptors
                rxDmaDesc.linkCtrlWord
                = ( 0 << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                | P716x_ADC_DMA_CWORD_META_DATA_LINK_META_DATA
                | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                | P716x_ADC_DMA_CWORD_PAYLOAD_SIZE_512
                | P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE
                | P716x_ADC_DMA_CWORD_END_OF_CHAIN_DISABLE;
            }
            rxDmaDesc.xferLength = P716x_META_DATA_BUF_SIZE;
            P716xSetAdcDmaLListDescriptorAddress( MOD->mdDmaBuf[ i ][ k ].kernBuf, &rxDmaDesc.mswAddress, &rxDmaDesc.lswAddress );
            if ( MOD->verb > 2 )
            {
                RKLog( ">%s - rxDmaDesc.linkCtrlWord = 0x%08x", MOD->name, rxDmaDesc.linkCtrlWord );
            }
            // Apply the descriptor parameters
            P716xInitAdcDmaLListDescriptor( &rxDmaDesc, &MOD->p716xRegs, P716x_ADC1 + i, dnum++ );
        }
        
        // Flush the CPU caches, ADC input FIFOs
        //PTK716X_DMASyncCpu( &MOD->rxDmaBuf[ i ][ 0 ] );
        //PTK716X_DMASyncCpu( &MOD->mdDmaBuf[ i ][ 0 ] );
        P716xAdcFifoFlush( &MOD->p716xRegs, P716x_ADC1 + i );
        
        // Put Input DMA FIFO in reset
        P716xSetAdcDmaCtrlDmaInFifoResetState( MOD->p716xRegs.adcRegs[ i ].dmaControl, P716x_ADC_DMA_CTRL_DMA_INPUT_FIFO_RESET );
        
        time_t seconds = time(NULL);
        P716xTimestampStart( &MOD->p716xRegs, ( unsigned int )seconds );
        
        // Enable the DMA interrupt
        status = PTK716X_intEnable( MOD->hDev, PTK716X_PCIE_INTR_ADC_ACQ_MOD1 << i, P716x_ADC_INTR_LINK_END, ( PVOID )MOD, &adcDmaIntHandler );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
            RKLog( "%s Error. Unable to enable RX interrupt for ADC[%d.", MOD->name, i );
            return exitHandler( MOD );
        }
        RKLog( ">%s ADC[%d] interrupt enabled.", MOD->name, i );

        // Clear all interrupt flags
        P716xClearAdcInterruptFlag( MOD->p716xRegs.adcRegs[ i ].interruptFlag, P716x_ADC_INTR_REG_MASK );
        
        // Release Input DMA FIFO Reset
        P716xSetAdcDmaCtrlDmaInFifoResetState( MOD->p716xRegs.adcRegs[ i ].dmaControl, P716x_ADC_DMA_CTRL_DMA_INPUT_FIFO_RUN );
        
        // Flush the CPU caches again
        //PTK716X_DMASyncCpu( &MOD->rxDmaBuf[ i ][ 0 ] );
        //PTK716X_DMASyncCpu( &MOD->mdDmaBuf[ i ][ 0 ] );
        
        //RKLog( "DMA[%d] will run.", i );
    }

    for ( i = 0; i < NUM_RX; i++ )
    {
        P716xAdcDmaStart( &MOD->p716xRegs, P716x_ADC1 + i );
    }
}

void txInit( MODULE_RESRC *MOD )
{
    int                  k;
    DWORD                status;
    unsigned int         ret;
    struct timeval       t0, t1;

    // There is one DAC on this board
    const int dacChan = 0;

    // DAC data control register
    MOD->p716xDacParams.dataSource      = P716x_DAC_DATA_CTRL_DATA_SRC_DMA_RAM;
    MOD->p716xDacParams.syncOutEnable   = P716x_DAC_DATA_CTRL_SYNC_OUT_ENABLE;
    MOD->p716xDacParams.rateDivide      = 1;
    MOD->p716xDacParams.triggerMode     = P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_TRIG;
    MOD->p716xDacParams.gateTrigEnable  = P716x_DAC_GATE_TRIG_CTRL_GATE_TRIG_ENABLE;
    MOD->p716xDacParams.llistStartIndex = 0;

    // Apply the DAC parameters
    status = P716xInitDacRegs( &MOD->p716xDacParams, &MOD->p716xRegs, P716x_DAC1 );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC;
        return exitHandler( MOD );
    }

    // Detect clock B
    RKLog( "%s Verifying DAC CLK from FPGA is present ...", MOD->name );
    do
    {
        status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptStatus, P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT );
        BaseboardDelayuS( 10 );
    } while (status == P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT);
    RKLog( "%s FPGA clock detected.", MOD->name );

    // Set DAC5688 parameters
    // Note: CLK2 of DAC5688 is always connected to CLKB
    // When PLL is disabled, CLK2 directly provides clock for DAC
    MOD->dac5688Params.synchrClkin     = DAC5688_CONFIG1_SYNCHR_CLKIN_CLEAR;             // No dual-clock mode
    MOD->dac5688Params.interpValue     = DAC5688_CONFIG1_INTERP_VALUE_4X;                // Interpolation: 200 Mbps x 4 --> 800 Msps DAC output
    MOD->dac5688Params.diffClkEna      = DAC5688_CONFIG2_DIFFCLK_DISABLE;
    MOD->dac5688Params.clk1InEna       = DAC5688_CONFIG2_CLK1_IN_DISABLE;                // CLKO_CLK1 pin as input, which is used for the clock multiplier
    MOD->dac5688Params.clk1cInEna      = DAC5688_CONFIG2_CLK1C_IN_DISABLE;               // Disable to be in single ended mode and output lock status of the PLL
    MOD->dac5688Params.fir4Ena         = DAC5688_CONFIG2_FIR4_ENABLE;                    // FIR4 Inverse SINC filter
    MOD->dac5688Params.mixerEna        = DAC5688_CONFIG2_MIXER_ENABLE;                   // Enable the DUC mixing
    MOD->dac5688Params.outputDelay     = DAC5688_CONFIG4_OUTPUT_DELAY_2NS_DELAY;
    MOD->dac5688Params.mixerGain       = DAC5688_CONFIG5_MIXER_GAIN_SET;
    MOD->dac5688Params.ncoPhase        = M_PI_2;
    //MOD->dac5688Params.ncoPhase        = 0.0;
    MOD->dac5688Params.ncoFrequency    = TRXD_IF_FREQ;                                   // Set NCO Frequency to our IF (Hz)
    MOD->dac5688Params.ncoSel          = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
    MOD->dac5688Params.ncoRegSel       = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
    MOD->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
    MOD->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
    MOD->dac5688Params.fifoSel         = DAC5688_CONFIG23_SYNC_FROM_PIN;
    //MOD->dac5688Params.io1p83p3        = DAC5688_CONFIG26_IO_1P8_3P3_SET;
    MOD->dac5688Params.pllEna          = DAC5688_CONFIG26_PLL_ENABLE;                    // Enable the PLL
    MOD->dac5688Params.dacACoarseGain  = 0x07 << 4 & DAC5688_CONFIG27_COARSE_DACA_MASK;  // CONFIG27 - coarse_daca - (D07, D06, D05, D04)
    MOD->dac5688Params.dacBCoarseGain  = 0x07      & DAC5688_CONFIG27_COARSE_DACB_MASK;  // CONFIG27 - coarse_daca - (D03, D02, D01, D00)
    MOD->dac5688Params.pllMvalue       = DAC5688_CONFIG29_PLL_M_VALUE_16;                // M / N = 4 --> 800 Msps output
    MOD->dac5688Params.pllNvalue       = DAC5688_CONFIG29_PLL_N_VALUE_4;                 // M / N = 4 --> 800 Msps output
    MOD->dac5688Params.pllRange        = 0x08      & DAC5688_CONFIG30_PLL_RANGE_MASK;    // CONFIG30 - PLL_range - (D03, D02, D01, D00)
    MOD->dac5688Params.pllGain         = 0x03 << 4 & DAC5688_CONFIG30_PLL_GAIN_MASK;     // CONFIG30 - PLL_gain  - (D05, D04)

    if ( MOD->verb > 1 )
    {
        RKLog( ">%s DAC PLL : [ M = %s  N = %s ]\n",
              MOD->name,
              MOD->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_1 ? "1" :
              ( MOD->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_2 ? "2" :
               ( MOD->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_4 ? "4" :
                ( MOD->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_8 ? "8" :
                 ( MOD->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_16 ? "16" :
                  ( MOD->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_32 ? "32" : "Invalid" ) ) ) ) ),
              MOD->dac5688Params.pllNvalue == DAC5688_CONFIG29_PLL_N_VALUE_1 ? "1" :
              ( MOD->dac5688Params.pllNvalue == DAC5688_CONFIG29_PLL_N_VALUE_2 ? "2" :
               ( MOD->dac5688Params.pllNvalue == DAC5688_CONFIG29_PLL_N_VALUE_4 ? "4" :
                ( MOD->dac5688Params.pllNvalue == DAC5688_CONFIG29_PLL_N_VALUE_8 ? "8" : "Invalid" ) ) )
              );
    }

    if ( MOD->verb )
    {
        RKLog( ">%s DAC coarse gain : [ A = 0x%02X  B = 0x%02X ]",
              MOD->name, MOD->dac5688Params.dacACoarseGain >> 4, MOD->dac5688Params.dacBCoarseGain & 0x0F );
    }

    // Apply the DAC5688 parameters
    ret = DAC5688InitDac5688Regs( MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, &MOD->dac5688Params, 800.0e6 );
    if ( ret )
    {
        unsigned int ncoRegVal;
        DAC5688CalcDacNcoFreqValue(TRXD_IF_FREQ, 800.0e6, &MOD->dac5688Params, &ncoRegVal);

        if ( MOD->verb > 1 || ( ret == 2 && ncoRegVal > ( 1 << 31 ) ) || ret > 3 )
        {
            RKLog( ">%s ncoRegVal = %s", RKIntegerToCommaStyleString( ncoRegVal ), MOD->name );

            RKLog( ">%s DAC5688InitDac5688Regs() returned %d (Calculated frequency register value %s)\n",
                  MOD->name, ret,
                  ret == 1 ? "> 32-bits" :
                  ( ret == 2 ? "violates the Nyquist limit" :
                   ( ret == 3 ? "> 32-bits and violates the Nyquist limit" : "is unexplainable" ) ) );
        }
    }
    RKLog( ">%s DAC5688 intialized.", MOD->name );

    // Flush the CPU caches
    PTK716X_DMASyncCpu( &MOD->txDmaBuf[ dacChan ] );

    // Wait until the PLL is locked if it is used
    if ( MOD->dac5688Params.pllEna == DAC5688_CONFIG26_PLL_ENABLE )
    {
        unsigned char pllLock;
        do
        {
            pllLock = DAC5688_REG_READ( ( unsigned int * )MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, 0 ) & 0x80;
            BaseboardDelayuS( 100 );
        } while ( ! pllLock );
        RKLog( "%s PLL locked.", MOD->name );
    }

    // Clear & arm the trigger;
    P716xSetDacGateTrigCtrlTrigClearState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_ASSERT );  // ASSERT = RESET
    P716xSetDacGateTrigCtrlTrigClearState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_DEASSERT );

    // Reset & release DAC link list state machine
    P716xSetDacGateTrigCtrlOutLListResetState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_OUT_CTRL_LLIST_RESET );
    P716xSetDacGateTrigCtrlOutLListResetState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_OUT_CTRL_LLIST_RUN );

    // Reset & release DMA controller & the DMA FIFO
    P716xSetDacDmaCtrlDmaResetState( MOD->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RESET );
    P716xSetDacDmaCtrlDmaResetState( MOD->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RUN );

    // Transmit link list & descriptors
    P716x_DAC_OCTRL_LLIST_DEFINITION     txLListDef;
    P716x_DAC_DMA_LLIST_DESCRIPTOR       txDmaDesc;

    // Set up DMA descriptor
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++)
    {
        txLListDef.delay = 1;
        txLListDef.repeat = 1;
        txLListDef.length = MOD->txBufSize / sizeof( cint16_t ) - 1;             // Length in sample count minus one
        txLListDef.ramLength = MOD->txBufSize / sizeof( cint16_t ) - 1;          // NOTE: Different for QDR memory
        if ( k == 0 )
        {
            txLListDef.ramOffset = 0;
        }
        else
        {
            txLListDef.ramOffset = k * ( MOD->txBufSize  / sizeof( cint16_t ) ) - 1;     // Read data from the corresponding RAM offset
        }
        txLListDef.continueImmed = P716x_DAC_OCTRL_LLIST_CONTINUE_WAIT_FOR_TRIG;         // Wait for trigger
        txLListDef.reserved = 0;

        if ( k > 0 && ( txLListDef.ramLength != ( ( ( txLListDef.ramLength + 1 ) / 8 ) * 8 - 1 )
                       || txLListDef.ramOffset != ( ( ( txLListDef.ramOffset + 1 ) / 8 ) * 8 - 1 ) ) )
        {
            RKLog( "%s ERROR. txLListDef.length and txLListDef.ramLength must be in multiple of 8 minus 1.", MOD->name );
        }

        if ( k < ( NUM_TX_DMA_BUFS - 1 ) )
        {
            // Every link list continues to the first
            txLListDef.nextLinkDef = k + 1;
        }
        else
        {
            // The last link list continues to the first
            txLListDef.nextLinkDef = 0;
        }

        // Initialize the definition
        P716xInitDacOCtrlLList(&txLListDef, &MOD->p716xRegs, P716x_DAC1 + dacChan, k );
    }

    // Set up DMA descriptor
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++) {
        if ( k < ( NUM_TX_DMA_BUFS - 1 ) )
        {
            // Everyone else besides the last descriptor
            txDmaDesc.linkCtrlWord
            = ( ( k + 1 ) << P716x_DAC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
            | P716x_DAC_DMA_CWORD_READ_REQ_SIZE_1024
            | P716x_DAC_DMA_CWORD_READ_REQ_SIZE_MODE_MANUAL
            | P716x_DAC_DMA_CWORD_START_MODE_AUTO
            | P716x_DAC_DMA_CWORD_LINK_END_INTR_DISABLE
            | P716x_DAC_DMA_CWORD_CHAIN_END_INTR_DISABLE
            | P716x_DAC_DMA_CWORD_END_OF_CHAIN_DISABLE;
        }
        else
        {
            // The last descriptors
            txDmaDesc.linkCtrlWord
            = ( 0 << P716x_DAC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
            | P716x_DAC_DMA_CWORD_READ_REQ_SIZE_1024
            | P716x_DAC_DMA_CWORD_READ_REQ_SIZE_MODE_MANUAL
            | P716x_DAC_DMA_CWORD_START_MODE_AUTO
            | P716x_DAC_DMA_CWORD_LINK_END_INTR_DISABLE
            | P716x_DAC_DMA_CWORD_CHAIN_END_INTR_ENABLE
            | P716x_DAC_DMA_CWORD_END_OF_CHAIN_ENABLE;
        }
        txDmaDesc.xferLength = MOD->txBufSize;
        P716xSetDacDmaLListDescriptorAddress( MOD->txDmaBuf[ k ].kernBuf, &txDmaDesc.mswAddress, &txDmaDesc.lswAddress );
        if ( MOD->verb > 2 )
        {
            RKLog( ">%s - txDmaDesc.linkCtrlWord = 0x%08x", MOD->name, txDmaDesc.linkCtrlWord );
        }
        // Apply the descriptor parameters
        P716xInitDacDmaLListDescriptor( &txDmaDesc, &MOD->p716xRegs, P716x_DAC1 + dacChan, k );
    }

    // Enable Ram Path
    P716xSetDacRamCtrlRamPathEnable( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_PATH_ENABLE );
    RKLog( ">%s DAC[%d] RAM path activated.", MOD->name, dacChan );

    if ( ( status = P716xGetDacChanStatPwrMgmntAcquireType( MOD->p716xRegs.dacRegs[ dacChan ].chanStatPowerMgmnt ) ) == P716x_DAC_CHAN_STAT_PWR_MGMNT_ACQ_TYPE_DDR )
    {
        P716xSetDacRamCtrlDDRDataDirection( MOD->p716xRegs.dacRegs[dacChan].ramControl, P716x_DAC_RAM_CTRL_DDR_DATA_DIR_WRITE );
        // This is the delay following a trigger issued by the user.
        // By default, the Dac Output Gate delay is set to 0x30, which
        // works fine with QDR memory.  But for DDR memory, this value
        // needs to be higher
        //
        const unsigned int gate_delay = 0x7F;
        P716xSetDacOutGateDelayValue( MOD->p716xRegs.dacRegs[ dacChan ].outGateDelay, gate_delay );
    }

    // Flush the CPU caches, DAC input FIFOs
    P716xDacFifoFlush( &MOD->p716xRegs, P716x_DAC1 + dacChan );

    //  Clear all DAC interrupt flags
    P716xClearDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_ALL );

    // Before DMA starts, confirm that the status is not set
    status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_CHAIN_END );
    if ( status != 0 )
    {
        MOD->exitCode = TRXD_EXIT_CODE_DAC_SET_TOO_EARLY;
        RKLog( "%s ERROR. Premature DAC interrupt flag.", MOD->name );
        return exitHandler( MOD );
    }

    gettimeofday( &t0, NULL );

    // Start the DAC DMA
    P716xDacDmaStart( &MOD->p716xRegs, dacChan );

    status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_CHAIN_END );
    RKLog( "%s Waiting for Chain-End flag %d", MOD->name, status );
    do
    {
        status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_CHAIN_END );
        BaseboardDelayuS( 10 );
    } while ( status != P716x_DAC_INTR_CHAIN_END );

    RKLog( "%s Waiting for data transfer complete", MOD->name );

    do
    {
        status = P716xGetDacDmaStatus( MOD->p716xRegs.dacRegs[ dacChan ].dmaStatus, P716x_DAC_DMA_STAT_ALL_DATA_RCV );
        BaseboardDelayuS( 10 );
    } while ( status != P716x_DAC_DMA_STAT_ALL_DATA_RCV );

    gettimeofday( &t1, NULL );

    RKLog( "%s DAC buffering took %.3f ms", MOD->name, timeval_delta(t0, t1) * 1000.0 );

    status = P716xGetDacCaptCount( MOD->p716xRegs.dacRegs[ dacChan ].ramCaptureCount );

    if (status == MOD->expectedTxCaptureCount)
    {
        RKLog( ">%s Capture count = " HIGHLIGHT_GREEN( "%s" ) " / " HIGHLIGHT_GREEN( "%s" ), MOD->name, RKIntegerToCommaStyleString( status ), RKIntegerToCommaStyleString( MOD->expectedTxCaptureCount ) );
    }
    else
    {
        RKLog( ">%s Capture count = " HIGHLIGHT_RED( "%s" ) " / " HIGHLIGHT_GREEN( "%s" ), MOD->name, RKIntegerToCommaStyleString( status ), RKIntegerToCommaStyleString( MOD->expectedTxCaptureCount ) );
    }

    // Restore back to 'READ' direction
    if ( ( status = P716xGetDacChanStatPwrMgmntAcquireType( MOD->p716xRegs.dacRegs[ dacChan ].chanStatPowerMgmnt ) ) == P716x_DAC_CHAN_STAT_PWR_MGMNT_ACQ_TYPE_DDR )
    {
        P716xSetDacRamCtrlDDRDataDirection( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_DDR_DATA_DIR_READ );
    }

    // Flush the CPU caches again
    for (k = 0; k < NUM_TX_DMA_BUFS; k++ )
    {
        PTK716X_DMASyncIo( &MOD->txDmaBuf[ k ] );
        PTK716X_DMASyncCpu( &MOD->txDmaBuf[ k ] );
    }

#ifdef WANT_FIFO_EMPTY_INT

    P716xSetDacInterruptEnable( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, PP716x_DAC_INTR_TRIG_CMPLT | 716x_DAC_INTR_DMA_OUT_FIFO_EMPTY);
    RKLog( "Trigger Complete Interrupt is enabled" );

    status = PTK716X_intEnable( MOD->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY, MOD, dacFiFoEmptyHandler );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
        RKLog( "DAC[%d] interrupt enabling error.", dacChan );
        return exitHandler( MOD );
    }
    P716xSetDacInterruptEnable( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_LINK_END | P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY );

#else

    P716xSetDacInterruptEnable( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY);
    RKLog( "Trigger Complete Interrupt is enabled" );

#endif

    // Connect and Enable Interrupt: P716x_DAC_INTR_LINK_END
    status = PTK716X_intEnable( MOD->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_TRIG_CMPLT, MOD, dacDmaIntHandler );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
        RKLog( "%s DAC[%d] interrupt enabling error.", MOD->name, dacChan );
        return exitHandler( MOD );
    }

    P716xDacFifoFlush( &MOD->p716xRegs, P716x_DAC1 + dacChan );

    // Reset & Release Capture Memory
    P716xSetDacRamCtrlRamResetState( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_RESET );
    P716xSetDacRamCtrlRamResetState( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_RUN );

    //status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_ALL_DATA_RCV );
    //printf( "---- Data Receive flag = 0x%016lx\n", status );

    // -------------------------------------------------- Clear and Sync --------------------------------------------------

    //P716xRegDump( &MOD->p716xRegs, stderr );

    // Set the User LED to something we connected in user-app-container
    P716xSetLedCtrlUserLedSource( MOD->p716xRegs.LEDControl, P716x_LED_CTRL_USER_LED_SRC_USER_DRIVE );

    // Start all the DMAs
    P716xDacDmaStart( &MOD->p716xRegs, P716x_DAC1 );
    //    for ( i = 0; i < NUM_RX; i++ )
    //    {
    //        P716xAdcDmaStart( &MOD->p716xRegs, P716x_ADC1 + i );
    //    }
    
}

// ----------------------------------------------------------------------------------------------------

void dacDmaIntHandler( PVOID hDev, LONG dacChan, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    MODULE_RESRC *MOD = ( MODULE_RESRC * )userData;
    
    const int i = ( int )dacChan - P716x_DAC1;

    // Confirm this is a wanted interrupt
    if ( intResult->intFlag & P716x_DAC_INTR_TRIG_CMPLT )
    {
        if ( MOD->loopCount-- <= 1 && MOD->active )
        {
            printf( "\033[1;35m <-   Deactivate\033[0m\n" );
            // Deactivate the master
            MOD->active = 0;

            // Disable the interrupt end
            P716xMaskDacInterrupt( MOD->p716xRegs.dacRegs[ i ].interruptEnable, P716x_DAC_INTR_LINK_END );

            BaseboardDelayuS( 500 );
        }
        MOD->txTic++;

        // Post semaphore for dataCollector()
        PTKIFC_SemaphorePost( MOD->ifcArgs, i );
    }

    int k = 0;
    for (k = 0; k < NUM_RX; k++) {
        int j = ( int )( ( intResult->intCounter - 1 ) % NUM_RX_DMA_BUFS );
        memcpy( &MOD->rxHostBuf[ k ][ j * MOD->rxBufSize ], MOD->rxDmaBuf[ k ][ j ].usrBuf, MOD->rxGateCount * sizeof(cint16_t) );
//        MOD->rxTic[ k ]++;
    }
    
    if ( intResult->intFlag & P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY )
    {
        fprintf(stderr, "DAC FIFO empty %d\n", ( int )intResult->intCounter );
    }
}


void adcDmaIntHandler( PVOID hDev, LONG adcChan, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    MODULE_RESRC *MOD = ( MODULE_RESRC * )userData;
    
    const int k = ( int )adcChan - P716x_ADC1;

    if ( ! MOD->active ) {
        return;
    }

//    int j = ( int )( ( intResult->intCounter - 1 ) % NUM_RX_DMA_BUFS );

    //printf( "\033[1;3%dm   -> adcDmaIntHandler[%d]\033[0m   %d  %zu\n", (i > 1 ? 6 : i + 2), i, k, intResult->intCounter );

//    memcpy( &MOD->rxHostBuf[ k ][ j * MOD->rxBufSize ], MOD->rxDmaBuf[ k ][ j ].usrBuf, MOD->rxGateCount * sizeof(cint16_t) );
    MOD->rxTic[ k ]++;
    MOD->rxLost[ k ] = intResult->intLost;

    #ifdef WAIT_FOR_RX_SEM
    PTKIFC_SemaphorePost( MOD->ifcArgs, 4 + k );
    #endif
}

void dacFiFoEmptyHandler( PVOID hDev, LONG dacChan, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    // MODULE_RESRC *M = ( MODULE_RESRC * )userData;
    fprintf(stderr, "DAC FIFO empty %d\n", ( int )intResult->intCounter );
}

// ----------------------------------------------------------------------------------------------------

void setPRT( MODULE_RESRC *MOD, const float period )
{
    return setDualPRT( MOD, period, period );
}

void setDualPRT( MODULE_RESRC *MOD, const float period1, const float period2 )
{
    // Keep a local copy
    MOD->prt_1 = period1;
    MOD->prt_2 = period2;
    // Set the FPGA registers
    MOD->trig->prt_1 = ( uint32_t )( MOD->p716xGlobalParams.brdClkFreq * period1 );
    MOD->trig->prt_2 = ( uint32_t )( MOD->p716xGlobalParams.brdClkFreq * period2 );
    trigModuleUpdate( MOD->trig );
}

void startPulsing( MODULE_RESRC *MOD )
{
    trigModuleStart( MOD->trig );
}

void stopPulsing( MODULE_RESRC *MOD )
{
    trigModuleStop( MOD->trig );
}

void startModule( MODULE_RESRC *MOD )
{
    if ( pthread_create( &MOD->tidBoardBusMonitor, NULL, boardBusMonitor, ( void * )MOD ) > 0 )
    {
        RKLog( "ERROR. Failed setting up sync boardBusMonitor().\n" );
    }

    if ( pthread_create( &MOD->tidDataCollector, NULL, dataCollector, ( void * )MOD ) > 0 )
    {
        RKLog( "ERROR. Failed setting up dataCollector().\n" );
    }

    RKLog( "Wait until dataCollector() is ready to fire ...\n" );
    sem_wait( &MOD->semHead );

    startPulsing( MOD );
}

void stopModule( MODULE_RESRC *MOD )
{
    int i;
    struct timespec ts = {1, 0};

    #ifdef DEBUG_HEAVY

    FILE *fid = fopen( "dac5866-reg.txt", "w" );
    DAC5688RegDump( ( unsigned int * )MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, fid );
    fclose( fid );

    #endif

    // One second ahead to time out
    if ( clock_gettime( CLOCK_REALTIME, &ts ) == -1 )
    {
        RKLog( "ERROR. Failed in clock_gettime().\n" );
    }
    ts.tv_sec += 5;

    // Wait for dataCollector() to end
    sem_timedwait( &MOD->semHead, &ts );
}

void waitUntilModuleEnded( MODULE_RESRC *MOD )
{
    int i;
    struct timespec ts = {0, 0};

    while ( MOD->active )
        usleep( 100000 );

    if ( MOD->verb )
    {
        RKLog( "Device deactivated.\n" );
    }

    // One second ahead to time out
    if ( clock_gettime( CLOCK_REALTIME, &ts ) == -1 )
    {
        RKLog( "ERROR. Failed in clock_gettime().\n" );
    }
    ts.tv_sec += 5;

    // Wait for dataCollector() to end
    sem_timedwait( &MOD->semHead, &ts );

    if ( MOD->verb )
    {
        RKLog( "Module ended.\n" );
    }
}

int checkGateCount( MODULE_RESRC *MOD )
{
    if ( MOD->rxGateCount > TRXD_BRD_CLK_FREQ / MOD->ddcDecimation * MOD->prt_1 )
    {
        RKLog( "ERROR. Receive length cannot be longer than the PRT.\n" );
        return 1;
    }
    return 0;
}

