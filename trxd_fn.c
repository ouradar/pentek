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
    }
    for ( i = 0; i < NUM_RX; i++ )
    {
        PTK716X_DMASyncCpu( &MOD->rxDmaBuf[ i ][ 0 ] );
        PTK716X_DMASyncCpu( &MOD->mdDmaBuf[ i ][ 0 ] );
    }

    BaseboardDelayuS( 100 );
    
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
            status = PTKIFC_SemaphoreWait( moduleResrc->ifcArgs, 4 + k, 0 );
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

    RKLog( "dataCollector() ending ...  rxTic = %d %d %d", MOD->rxTic[ 0 ], MOD->rxTic[ 1 ], MOD->rxTic[ 2 ] );

    printf( "\033[1;37m" );

    RKLog( "Writing last frame of data ..." );

    printf( "\033[0m" );

    // There is a MATLAB script vis.m in this collection. Use it to view the data in MATLAB.
    FILE *fid = fopen( "test.bin", "w" );
    int16_t np = NUM_RX_DMA_BUFS;
    fwrite(&np, sizeof(int16_t), 1, fid);
    for ( i = 0; i < NUM_RX; i ++ )
    {
        fwrite( MOD->rxHostBuf[ i ], sizeof(char), np * MOD->rxBufSize, fid );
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
    PTKIFC_SemaphoreDestroy( moduleResrc->ifcArgs, 0 );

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
        PTKIFC_SemaphoreDestroy( moduleResrc->ifcArgs, 4 + i );
    }

    PTKIFC_MutexDestroy( moduleResrc->ifcArgs, 0 );

    if ( moduleResrc->verb )
    {
        RKLog( "Closing device ..." );
    }
    
    // Close any open devices
    PTKHLL_DeviceClose( moduleResrc );
    
    // Library was initialized, uninit now
    PTK716X_LibUninit();
    
    // Release all OS-dependent resources
    PTKIFC_UnInit( moduleResrc->ifcArgs );
    
    // Release my creations
    sem_destroy( &moduleResrc->semHead );

    // Free all the malloc() correspondence
    free( moduleResrc->ifcArgs );
    
    if ( moduleResrc->verb )
    {
        RKLog( "All done." );
    }
    
    return moduleResrc->exitCode;
}

// -------------------------------------------------------------------------------------------------

//
// NOTE: This function will be called by PTKHLL_DeviceFindAndOpen()
//

int PTKHLL_DeviceInit( MODULE_RESRC *moduleResrc )
{
    int i, k;
    
    // get actual module ID
    moduleResrc->moduleId = P716xGetFPGACodeTypeFPGAModuleId( ( volatile unsigned int * )( moduleResrc->BAR0Base + P716x_FPGA_CODE_TYPE ) );
    
    // set BAR4 to NULL, for 78110 or Onyx modules
    if ( ( moduleResrc->moduleId == P78110_MODULE_ID ) || ( ( moduleResrc->moduleId & 0x000FFF00 ) == 0x71700 ) )
    {
        moduleResrc->BAR4Base = ( BAR_ADDR )NULL;
    }
    
    // initialize register address and board resource tables
    P716xInitRegAddr( moduleResrc->BAR0Base, &moduleResrc->p716xRegs, &moduleResrc->p716xBrdResrc, ( unsigned int )moduleResrc->moduleId );
    
    P716xInitDdcRegAddr( moduleResrc->BAR2Base, &moduleResrc->p716xDdcRegs );

    //P716xInitBFormRegAddr( moduleResrc->BAR2Base, &moduleResrc->p716xBFormRegs );
    
    // reset all registers to default values
    P716xResetRegs( &moduleResrc->p716xRegs );
    //DAC5688ResetDac5688Regs( moduleResrc->p716xRegs.dacRegs[ 0 ].serialAddr );
    
    // load global parameter table with default values
    P716xSetGlobalDefaults( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xGlobalParams );
    
    // load DAC parameter tables with default values
    P716xSetDacDefaults( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xDacParams );
    
    // load DAC5688 parameter tables with default values;
    DAC5688SetParamsDefaults( &moduleResrc->dac5688Params );
    
    // Set all buffers to NULL
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++ )
    {
        moduleResrc->txDmaBuf[ k ].usrBuf = NULL;
    }

    // load ADC & DDC parameter rables with default values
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
    
    // RK framework related init
    sprintf( rkGlobalParameters.program, "TRXD" );
    rkGlobalParameters.stream = stdout;
    
    // Initialize OS-dependent Resources
    ifcArgs = ( IFC_ARGS * )malloc( sizeof( IFC_ARGS ) );
    PTKIFC_Init( ifcArgs );
    
    // Initialize the PTK716X library
    status = PTK716X_LibInit();
    if ( status != PTK716X_STATUS_OK )
    {
        RKLog( "Error initializing the library." );
        return EXIT_FAILURE;
    }
    
    // Find and open a Pentek device
    if ( verb )
    {
        RKLog( "Scanning for modules ..." );
    }
    MODULE_RESRC *MOD = PTKHLL_DeviceFindAndOpen( IDTable, &status );
    if ( status == 0 )
    {
        // No module found
        RKLog( "ERROR. Could not find any transceiver modules." );
        return EXIT_FAILURE;
    }
    else if ( status > 1 )
    {
        // More than one module found, select the very first one or modify next time.
        PTKHLL_DeviceSelect( MOD );
    }

    if ( MOD->moduleId == P71641_MODULE_ID || MOD->moduleId == P71741_MODULE_ID )
    {
        RKLog( "ERROR: I should have incorporated some codes for 641 or 741\n" );
        return EXIT_FAILURE;
    }

    // Assign the output pointer for return
    *modRes = MOD;
    
    // Copy over the ifc, etc.
    MOD->exitCode = TRXD_EXIT_CODE_NO_ERROR;
    MOD->ifcArgs = ifcArgs;

    // Other parameters that I added
    MOD->verb = verb;
    MOD->active = 1;
    MOD->loopCount = 10 * 1000;
    MOD->ddcDecimation = MOD->p716xBrdResrc.DDCDecMin;
    MOD->txBufSize = TRXD_MAX_TX_SAMPLES * sizeof( cint16_t );
    MOD->rxBufSize = TRXD_MAX_RX_SAMPLES * sizeof( cint16_t );
    MOD->fid = NULL;

    // Derived expected returns for sanity checks
    MOD->expectedTxCaptureCount = MOD->txBufSize * NUM_TX_DMA_BUFS / sizeof( cint16_t );
    
    // My own semaphore
    if ( sem_init( &MOD->semHead, 0, 0 ) )
    {
        RKLog( "Error initializing the semaphore for MOD->semHead." );
    }
    
    // Display some information
    if ( MOD->verb > 1 )
    {
        printf( "\n" );
        
        // Report BAR addresses
        PTKHLL_DisplayBarAddresses( ( char * )PROGRAM_ID, MOD );
        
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
        
        RKLog( "p716xRegs @ %p   p716xBrdResrc @ %p   moduleId = %lu",
              &MOD->p716xRegs, &MOD->p716xBrdResrc, MOD->moduleId );
        
        RKLog( "DAC Default @ %s Hz    ADC Default @ %s Hz",
              RKIntegerToCommaStyleString( MOD->p716xBrdResrc.dacDefaultFreq ), RKIntegerToCommaStyleString( MOD->p716xBrdResrc.adcDefaultFreq ) );
        
        RKLog( "numDAC = %d   numDDC = %d (DecMin = %d)",
              MOD->p716xBrdResrc.numDAC, MOD->p716xBrdResrc.numDDC, MOD->p716xBrdResrc.DDCDecMin );
    }
    
//    P716xDacDmaAbort( &MOD->p716xRegs, P716x_DAC1 );
//    for ( i = 0; i < NUM_RX; i++ )
//    {
//        P716xAdcDmaAbort( &MOD->p716xRegs, P716x_ADC1 + i );
//    }

    if ( MOD->verb )
    {
        RKLog( "Allocating DMA data buffers ..." );
    }
    
    // Open a DMA channel for output
    unsigned int dmaChannel = 0;
    
    status = PTK716X_DMAOpen( MOD->hDev, dmaChannel, &MOD->txDmaHandle );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
        RKLog( "Error opening TX DMA." );
        return exitHandler( MOD );
    }
    if ( MOD->verb )
    {
        RKLog( "TX DMA opened." );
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
            RKLog( "RX DMA[%d] opened.", i );
        }
        
        // Use multiple (NUM_RX_DMA_BUFS) buffers per DMA
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            // DDC data for input [ i ]
            status = PTK716X_DMAAllocMem( MOD->rxDmaHandle[ i ], MOD->rxBufSize, &MOD->rxDmaBuf[ i ][ k ], TRUE );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_ADC0_DMA_ALLOCATION + i;
                RKLog( "ERROR. Failed to allocate receive ADC DMA buf[%d][%d]", i, k );
                return exitHandler( MOD );
            }
            if ( MOD->verb > 2 )
            {
                RKLog( " - buf[%d][%d] @ %p", i, k, &MOD->rxDmaBuf[ i ][ k ] );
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
                RKLog( " -  md[%d] @ %p", i, &MOD->mdDmaBuf[ i ] );
            }
        }
        
        // Actual data is in 16-bit I, 16-bit Q
        MOD->rxHostBuf[ i ] = ( char * )malloc( NUM_RX_DMA_BUFS * MOD->rxBufSize );

        // Set the rx counter to 0
        MOD->rxTic[ i ] = 0;
    }
    
    status = PTKIFC_MutexCreate( MOD->ifcArgs, 0 );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_MUTEX_ALLOCATION;
        RKLog( "ERROR. Failed to allocate mutex." );
        return exitHandler( MOD );
    }

    MOD->trig = trigModuleAlloc( MOD->BAR2Base );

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
    
    // -------------------------------------------------- clock / sync --------------------------------------------------
    
    MOD->p716xGlobalParams.extRefClkFreq               = TRXD_REF_CLK_FREQ;
    MOD->p716xGlobalParams.brdClkFreq                  = TRXD_BRD_CLK_FREQ;
    MOD->p716xGlobalParams.clockAFreq                  = TRXD_BRD_CLK_FREQ;
    MOD->p716xGlobalParams.clockBFreq                  = TRXD_BRD_CLK_FREQ;                                // DAC's maximum input rate is 250 MHz
    
    MOD->p716xGlobalParams.sbusParams.clockMaster      = P716x_SBUS_CTRL1_CLK_MASTER_ENABLE;
    MOD->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_VCXO_EXT_CLK_REF;        // use external 10-MHz clock as reference
    
    MOD->p716xGlobalParams.sbusParams.clockASource     = P716x_CLK_CTRL_STAT_FPGA_CLKA_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock A
    MOD->p716xGlobalParams.sbusParams.gateASyncAMaster = P716x_SBUS_CTRL1_GATEA_SYNCA_MASTER_ENABLE;
    MOD->p716xGlobalParams.sbusParams.clockBSource     = P716x_CLK_CTRL_STAT_FPGA_CLKB_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock B
    MOD->p716xGlobalParams.sbusParams.gateBSyncBMaster = P716x_SBUS_CTRL1_GATEB_SYNCB_MASTER_ENABLE;

    if ( MOD->verb )
    {
        RKLog( "ERef @ %11s Hz", RKIntegerToCommaStyleString( MOD->p716xGlobalParams.extRefClkFreq ) );
        RKLog( "FPGA @ %11s Hz", RKIntegerToCommaStyleString( MOD->p716xGlobalParams.brdClkFreq ) );
        RKLog( " ADC @ %11s Hz", RKIntegerToCommaStyleString( MOD->p716xGlobalParams.clockAFreq ) );
        RKLog( " DAC @ %11s Hz", RKIntegerToCommaStyleString( MOD->p716xGlobalParams.clockBFreq ) );
    }
    
    status = P716xCdcCalcDividers( &MOD->p716xRegs,
                                  &MOD->p716xGlobalParams.cdcParams,
                                  MOD->p716xGlobalParams.brdClkFreq,
                                  MOD->p716xGlobalParams.extRefClkFreq );
    if ( status != PTK716X_STATUS_OK ) {
        MOD->exitCode = TRXD_EXIT_CODE_BAD_CDC_PARAMS_FOR_REF_CLK;
        RKLog( "Unable to derive CDC parameters for the reference clock. ");
        return exitHandler( MOD );
    }
    
    // Initialize the global address table: CDC, SBUS, ADC, DDC, DAC, etc.
    P716xInitGlobalRegs( &MOD->p716xGlobalParams, &MOD->p716xRegs );
    
    // Wait for clocks to lock
    do
    {
        P716x_REG_READ( MOD->p716xRegs.clockControlStatus, status );
    } while ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) == 0 || ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) == 0 );
    // Bit 7 (MSG) of the first register STATUS0 of DAC5688 is PLL_lock (pg 15 of DAC5688 manual)
    RKLog( "Clocks locked." );

    // -------------------------------------------------- ADC / DDC parameters --------------------------------------------------
    
    for ( i = 0; i < NUM_RX; i++ )
    {
        //MOD->p716xAdcParams[ i ].dataSource          = P716x_ADC_DATA_CTRL_DATA_SRC_ADC_1 + i;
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
            RKLog( "INFO : No onboard RAM available for ADC channel %d.", i );
        }
        else
        {
            RKLog( "ADC[%d] RAM path activated.", i );
        }
        
        unsigned int actualDecimation = 0;
        
        ret = P716xCalcDdcStageDecimation( MOD->ddcDecimation,
                                          &MOD->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE1 ].decimation,
                                          &MOD->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE2 ].decimation,
                                          &actualDecimation,
                                          &MOD->p716xDdcParams[ i ].firStage2,
                                          &MOD->p716xBrdResrc );
        
        // If there was an error setting the decimation ratio
        if ( ret )
        {
            RKLog( "Decimation[%d] reset to %d", i, actualDecimation );
        }
    }
    
    // Initialize address table of all the receive channels
    for ( i = 0; i < NUM_RX; i++ )
    {
        status = P716xInitAdcRegs( &MOD->p716xAdcParams[ i ], &MOD->p716xRegs, i );
        if ( status )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ADC_PARAMS;
            RKLog( "ERROR. Unable to apply ADC parameters for cahnnel %d.", i );
            return exitHandler( MOD );
        }

        // Somehow no return from this function
        P716xInitDdcRegs( &MOD->p716xDdcParams[ i ], &MOD->p716xDdcRegs, i, MOD->p716xGlobalParams.brdClkFreq );
        
        status = PTKHLL_DdcLoadFilter( MOD->moduleId, P716x_ADC1 + i, P716x_DDC_STAGE1, &MOD->p716xDdcRegs, &MOD->p716xDdcParams[ i ] );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE1;
            RKLog( "Error setting stage 1 DDC filter." );
            return exitHandler( MOD );
        }
        RKLog( "Stage 1 DDC[%d] filter set.", i );
        
        if ( MOD->p716xDdcParams[ i ].firStage2 == P716x_DDC_CH_CTRL1_ST2_FIR_ENABLE )
        {
            status = PTKHLL_DdcLoadFilter( MOD->moduleId, P716x_ADC1 + i, P716x_DDC_STAGE2, &MOD->p716xDdcRegs, &MOD->p716xDdcParams[ i ] );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE2;
                RKLog( "Error setting stage 2 DDC filter." );
                return exitHandler( MOD );
            }
            RKLog( "Stage 2 DDC[%d] filter set.", i );
        }
    }
    
    // Toggle sync to synchronize all DDC channels
    //P716xPulseGenerate( MOD->p716xRegs.syncAGenerate );
    
//    if ( MOD->verb )
//    {
//        RKLog( "Bus A (DDC) synchronized." );
//    }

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
        rxLListDef.delay = 20;
        rxLListDef.repeat = 1;                                                                  // Repetitions per trigger
        rxLListDef.length = ( MOD->rxBufSize >> 2 ) - 1;                                        // The last index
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
            rxDmaDesc.xferLength = MOD->rxBufSize;
            P716xSetAdcDmaLListDescriptorAddress( MOD->rxDmaBuf[ i ][ k ].kernBuf, &rxDmaDesc.mswAddress, &rxDmaDesc.lswAddress );
            if ( MOD->verb > 2 )
            {
                RKLog( " - dmaDescriptor.linkCtrlWord = 0x%08x", rxDmaDesc.linkCtrlWord );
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
                | P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE;
            }
            else
            {
                // The last descriptors
                rxDmaDesc.linkCtrlWord
                = ( 0 << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                | P716x_ADC_DMA_CWORD_META_DATA_LINK_META_DATA
                | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                | P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE
                | P716x_ADC_DMA_CWORD_END_OF_CHAIN_DISABLE;
            }
            rxDmaDesc.xferLength = P716x_META_DATA_BUF_SIZE;
            P716xSetAdcDmaLListDescriptorAddress( MOD->mdDmaBuf[ i ][ k ].kernBuf, &rxDmaDesc.mswAddress, &rxDmaDesc.lswAddress );
            if ( MOD->verb > 2 )
            {
                RKLog( " - rxDmaDesc.linkCtrlWord = 0x%08x", rxDmaDesc.linkCtrlWord );
            }
            // Apply the descriptor parameters
            P716xInitAdcDmaLListDescriptor( &rxDmaDesc, &MOD->p716xRegs, P716x_ADC1 + i, dnum++ );
        }
        
        // Flush the CPU caches, ADC input FIFOs
        PTK716X_DMASyncCpu( &MOD->rxDmaBuf[ i ][ 0 ] );
        PTK716X_DMASyncCpu( &MOD->mdDmaBuf[ i ][ 0 ] );
        P716xAdcFifoFlush( &MOD->p716xRegs, P716x_ADC1 + i );
        
        // Put Input DMA FIFO in reset
        P716xSetAdcDmaCtrlDmaInFifoResetState( MOD->p716xRegs.adcRegs[ i ].dmaControl, P716x_ADC_DMA_CTRL_DMA_INPUT_FIFO_RESET );
        
        time_t seconds = time(NULL);
        P716xTimestampStart( &MOD->p716xRegs, ( unsigned int )seconds );

        // Enable the DMA interrupt
        status = PTK716X_intEnable( MOD->hDev, PTK716X_PCIE_INTR_ADC_ACQ_MOD1 << i, P716x_ADC_INTR_LINK_END, ( PVOID )MOD, adcDmaIntHandler );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
            RKLog( "RX interrupt enabling error" );
            return exitHandler( MOD );
        }
        RKLog( "ADC[%d] interrupt enabled.", i );
        
        // Clear all interrupt flags
        P716xClearAdcInterruptFlag( MOD->p716xRegs.adcRegs[ i ].interruptFlag, P716x_ADC_INTR_REG_MASK );
        
        // Release Input DMA FIFO Reset
        P716xSetAdcDmaCtrlDmaInFifoResetState( MOD->p716xRegs.adcRegs[ i ].dmaControl, P716x_ADC_DMA_CTRL_DMA_INPUT_FIFO_RUN );
        
        // Flush the CPU caches again
        PTK716X_DMASyncCpu( &MOD->rxDmaBuf[ i ][ 0 ] );
        PTK716X_DMASyncCpu( &MOD->mdDmaBuf[ i ][ 0 ] );
        
        //RKLog( "DMA[%d] will run.", i );
        
        // Create a DMA complete semaphore for this DMA channel; Reminder: 0 is used for DUC
        if ( PTKIFC_SemaphoreCreate( MOD->ifcArgs, 4 + i ) < 0 )
        {
            MOD->exitCode = TRXD_EXIT_CODE_SEMAPHORE_ALLOCATION;
            RKLog( "Error creating semaphore for ADC[%d].\n", i );
            return exitHandler( MOD );
        }
    }
    
    // -------------------------------------------------- DAC / DUC parameters ---------------------------------------------------

    loadWaveform( MOD );

    // There is one DAC on this board
    const int dacChan = 0;

    // DAC data control register
    MOD->p716xDacParams.dataSource      = P716x_DAC_DATA_CTRL_DATA_SRC_DMA_RAM;
    MOD->p716xDacParams.syncOutEnable   = P716x_DAC_DATA_CTRL_SYNC_OUT_ENABLE;
    MOD->p716xDacParams.syncSelect      = P716x_DAC_DATA_CTRL_SYNC_SEL_SYNCB;
    MOD->p716xDacParams.rateDivide      = 1;
    MOD->p716xDacParams.triggerMode     = P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_TRIG;
    MOD->p716xDacParams.gateTrigEnable  = P716x_DAC_GATE_TRIG_CTRL_GATE_TRIG_ENABLE;
    MOD->p716xDacParams.localGate       = P716x_DAC_GATE_TRIG_CTRL_LCL_GATE_EN_ENABLE;
    MOD->p716xDacParams.llistStartIndex = 0;
    
    // Apply the DAC parameters
    status = P716xInitDacRegs( &MOD->p716xDacParams, &MOD->p716xRegs, P716x_DAC1 );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC;
        return exitHandler( MOD );
    }
    
//    // set DAC5688 parameters
//    MOD->dac5688Params.interpValue     = DAC5688_CONFIG1_INTERP_VALUE_4X;             // Interpolation: 200 Mbps x 4 --> 800 Msps DAC output
//    MOD->dac5688Params.diffClkEna      = DAC5688_CONFIG2_DIFFCLK_DISABLE;
//    MOD->dac5688Params.clk1InEna       = DAC5688_CONFIG2_CLK1_IN_DISABLE;             //
//    MOD->dac5688Params.clk1cInEna      = DAC5688_CONFIG2_CLK1C_IN_DISABLE;            // Disable so we can check the lock status of the PLL
//    MOD->dac5688Params.fir4Ena         = DAC5688_CONFIG2_FIR4_DISABLE;
//    MOD->dac5688Params.mixerEna        = DAC5688_CONFIG2_MIXER_ENABLE;                // Enable the DUC mixing
//    MOD->dac5688Params.mixerGain       = DAC5688_CONFIG5_MIXER_GAIN_CLEAR;
//    MOD->dac5688Params.ncoFrequency    = TRXD_IF_FREQ;                                // Set NCO Frequency to our IF (Hz)
//    MOD->dac5688Params.ncoPhase        = M_PI_2;
//    MOD->dac5688Params.ncoSel          = DAC5688_CONFIG22_SYNC_SIF_SIG;               // Software sync for all functions
//    MOD->dac5688Params.ncoRegSel       = DAC5688_CONFIG22_SYNC_SIF_SIG;
//    MOD->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_SYNC_SIF_SIG;
//    MOD->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_SYNC_SIF_SIG;
//    MOD->dac5688Params.fifoSel         = DAC5688_CONFIG23_SYNC_SIF_SIG;
//    MOD->dac5688Params.pllEna          = DAC5688_CONFIG26_PLL_ENABLE;                 // Enable / disable the PLL
//    MOD->dac5688Params.io1p83p3        = DAC5688_CONFIG26_IO_1P8_3P3_SET;
//    MOD->dac5688Params.dacACoarseGain  = 0x07 << 4;                                   // CONFIG27 - coarse_daca - s4567
//    MOD->dac5688Params.dacBCoarseGain  = 0x07;                                        // CONFIG27 - coarse_daca - s0123
//    MOD->dac5688Params.pllMvalue       = DAC5688_CONFIG29_PLL_M_VALUE_8;              // M / N = 4 --> 800 Msps output
//    MOD->dac5688Params.pllNvalue       = DAC5688_CONFIG29_PLL_N_VALUE_2;              // M / N = 4 --> 800 Msps output
//    MOD->dac5688Params.pllGain         = 0x03 << 4;                                   // CONFIG30 - PLL_gain  - s45
//    MOD->dac5688Params.pllRange        = 0x08;                                        // CONFIG27 - PLL_range - s0123

    // Detect clock B
    RKLog( "Verifying DAC CLK from FPGA is present ...");
    do
    {
        status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptStatus, P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT );
        BaseboardDelayuS( 10 );
    } while (status == P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT);
    RKLog( "FPGA clock detected." );

    // set DAC5688 parameters
    MOD->dac5688Params.synchrClkin     = DAC5688_CONFIG1_SYNCHR_CLKIN_CLEAR;          // No dual-clock mode
    MOD->dac5688Params.interpValue     = DAC5688_CONFIG1_INTERP_VALUE_4X;             // Interpolation: 200 Mbps x 4 --> 800 Msps DAC output

    MOD->dac5688Params.diffClkEna      = DAC5688_CONFIG2_DIFFCLK_DISABLE;
    MOD->dac5688Params.clk1InEna       = DAC5688_CONFIG2_CLK1_IN_DISABLE;             // CLKO_CLK1 pin as input, which is used for the clock multiplier
    MOD->dac5688Params.clk1cInEna      = DAC5688_CONFIG2_CLK1C_IN_DISABLE;            // Disable to be in single ended mode and output lock status of the PLL
    MOD->dac5688Params.fir4Ena         = DAC5688_CONFIG2_FIR4_DISABLE;                // FIR4 Inverse SINC filter
    MOD->dac5688Params.mixerEna        = DAC5688_CONFIG2_MIXER_ENABLE;                // Enable the DUC mixing

//    MOD->dac5688Params.clkDivSyncEna   = DAC5688_CONFIG5_CLK_SYNC_DIV_ENABLE;
//    MOD->dac5688Params.clkDivSyncSel   = DAC5688_CONFIG5_CLK_SYNC_DIV_SEL_SET;
    MOD->dac5688Params.mixerGain       = DAC5688_CONFIG5_MIXER_GAIN_SET;

    MOD->dac5688Params.ncoPhase        = 0;
    MOD->dac5688Params.ncoFrequency    = TRXD_IF_FREQ;                                // Set NCO Frequency to our IF (Hz)

//    MOD->dac5688Params.ncoSel          = DAC5688_CONFIG22_SYNC_SIF_SIG;
//    MOD->dac5688Params.ncoRegSel       = DAC5688_CONFIG22_SYNC_SIF_SIG;
//    MOD->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_SYNC_SIF_SIG;
//    MOD->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_SYNC_SIF_SIG;
//    MOD->dac5688Params.fifoSel         = DAC5688_CONFIG23_SYNC_SIF_SIG;

    MOD->dac5688Params.ncoSel          = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
    MOD->dac5688Params.ncoRegSel       = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
    MOD->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
    MOD->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
//    MOD->dac5688Params.fifoSel         = DAC5688_CONFIG23_1ST_TRANSITION_DA_MSB;
    MOD->dac5688Params.fifoSel         = DAC5688_CONFIG23_SYNC_FROM_PIN;

//    MOD->dac5688Params.ncoSel          = DAC5688_CONFIG22_TXENABLE_FROM_FIFO_OUTPUT;
//    MOD->dac5688Params.ncoRegSel       = DAC5688_CONFIG22_TXENABLE_FROM_FIFO_OUTPUT;
//    MOD->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_TXENABLE_FROM_FIFO_OUTPUT;
//    MOD->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_TXENABLE_FROM_FIFO_OUTPUT;
//    MOD->dac5688Params.fifoSel         = DAC5688_CONFIG23_TXENABLE_FROM_PIN;

//    MOD->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_ALWAYS_ZERO;
//    MOD->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_ALWAYS_ZERO;
//    MOD->dac5688Params.io1p83p3        = DAC5688_CONFIG26_IO_1P8_3P3_SET;
    MOD->dac5688Params.pllEna          = DAC5688_CONFIG26_PLL_ENABLE;                 // Enable the PLL
    MOD->dac5688Params.dacACoarseGain  = 0x07 << 4;                                   // CONFIG27 - coarse_daca - (b4, b5, b6, b7)
    MOD->dac5688Params.dacBCoarseGain  = 0x07;                                        // CONFIG27 - coarse_daca - (b0, b1, b2, b3)
    MOD->dac5688Params.pllRange        = 0x08;                                        // CONFIG27 - PLL_range - (b0, b1, b2, b3)
    MOD->dac5688Params.pllMvalue       = DAC5688_CONFIG29_PLL_M_VALUE_16;             // M / N = 4 --> 800 Msps output
    MOD->dac5688Params.pllNvalue       = DAC5688_CONFIG29_PLL_N_VALUE_4;              // M / N = 4 --> 800 Msps output
    MOD->dac5688Params.pllGain         = 0x03 << 4;                                   // CONFIG30 - PLL_gain  - (b4, b5)
    
    if ( MOD->verb > 1 )
    {
        RKLog( "DAC PLL : [ M = %s  N = %s ]\n",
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
        RKLog( "DAC coarse gain : [ A = 0x%02X  B = 0x%02X ]",
              MOD->dac5688Params.dacACoarseGain >> 4, MOD->dac5688Params.dacBCoarseGain & 0x0F );
    }
    
    // Apply the DAC5688 parameters
    ret = DAC5688InitDac5688Regs( MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, &MOD->dac5688Params, TRXD_DAC_CLK_FREQ );
    if ( ret )
    {
        unsigned int ncoRegVal;
        DAC5688CalcDacNcoFreqValue(TRXD_IF_FREQ, TRXD_DAC_CLK_FREQ, &MOD->dac5688Params, &ncoRegVal);
        
        if ( MOD->verb > 1 || ( ret == 2 && ncoRegVal > ( 1 << 31 ) ) || ret > 3 )
        {
            RKLog( "ncoRegVal = %s", RKIntegerToCommaStyleString( ncoRegVal ) );
            
            RKLog( "DAC5688InitDac5688Regs() returned %d (Calculated frequency register value %s)\n", ret,
                  ret == 1 ? "> 32-bits" :
                  ( ret == 2 ? "violates the Nyquist limit" :
                   ( ret == 3 ? "> 32-bits and violates the Nyquist limit" : "is unexplainable" ) ) );
        }
    }
    RKLog( "DAC5688 intialized." );

    // Wait until the PLL is locked if it is used
    if ( MOD->dac5688Params.pllEna == DAC5688_CONFIG26_PLL_ENABLE )
    {
        unsigned char pllLock;
        do
        {
            pllLock = DAC5688_REG_READ( ( unsigned int * )MOD->p716xRegs.dacRegs[ 0 ].serialAddr, 0 ) & 0x80;
        } while ( ! pllLock );
        RKLog( "PLL locked.");
    }

    // Flush the CPU caches
    PTK716X_DMASyncCpu( &MOD->txDmaBuf[ 0 ] );

//    DAC5688SetDacNcoSel( MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, DAC5688_CONFIG22_TXENABLE_FROM_FIFO_OUTPUT );
//    DAC5688SetDacNcoRegSel( MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, DAC5688_CONFIG22_TXENABLE_FROM_FIFO_OUTPUT );

    // Toggle sync to synchronize all DAC channels
    DAC5688GenerateSifSync( MOD->p716xRegs.dacRegs[ dacChan ].serialAddr );
    
    //if ( MOD->verb ) {
    //    RKLog( "Bus B (DAC) synchronized." );
    //}

    // Transmit link list & descriptors
    P716x_DAC_OCTRL_LLIST_DEFINITION     txLListDef;
    P716x_DAC_DMA_LLIST_DESCRIPTOR       txDmaDesc;
    
    // Clear the Trigger; Set into Gate/Trig mode; Activate; Reset the DMA
    P716xSetDacGateTrigCtrlTrigClearState(     MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_ASSERT );  // ASSERT = RESET
    P716xSetDacGateTrigCtrlTriggerMode(        MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_TRIG );
    P716xSetDacGateTrigCtrlOutLListResetState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_OUT_CTRL_LLIST_RESET );

//    P716xSetDacDmaCtrlDmaResetState(       MOD->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RESET );

    // Reset & release DMA controller & the DMA FIFO
    P716xSetDacDmaCtrlDmaResetState( MOD->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RESET );
    P716xSetDacDmaCtrlDmaResetState( MOD->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RUN );

    // Set up DMA descriptor
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++)
    {
        txLListDef.delay = 10;
        txLListDef.repeat = 1;
        txLListDef.length = ( MOD->txBufSize / sizeof( cint16_t ) ) - 1;             // Sample count
        txLListDef.ramLength = ( MOD->txBufSize / sizeof( cint16_t ) ) - 1;          // NOTE: Different for QDR memory
        txLListDef.ramOffset = k * ( MOD->txBufSize  / sizeof( cint16_t ) );         // Read data from the corresponding RAM offset
        txLListDef.continueImmed = P716x_DAC_OCTRL_LLIST_CONTINUE_WAIT_FOR_TRIG;     // Wait for trigger
        txLListDef.reserved = 0;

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

    // Set output controller linked list start address
    P716xSetDacOutCtrlLListStart( MOD->p716xRegs.dacRegs[ dacChan ].outCtrllerLListStart, 0 );

    // Abort any existing transfers
    //P716xDacDmaAbort( &MOD->p716xRegs, P716x_DAC1 + dacChan );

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
            RKLog( " - txDmaDesc.linkCtrlWord = 0x%08x", txDmaDesc.linkCtrlWord );
        }
        // Apply the descriptor parameters
        P716xInitDacDmaLListDescriptor( &txDmaDesc, &MOD->p716xRegs, P716x_DAC1 + dacChan, k );
    }
    
    // Reset & Release Capture Memory
    P716xSetDacRamCtrlRamResetState( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_RESET );
    P716xSetDacRamCtrlRamResetState( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_RUN );

    // Enable Ram Path
    P716xSetDacRamCtrlRamPathEnable( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_PATH_ENABLE );
    RKLog( "DAC[%d] RAM path activated.", dacChan );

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
    
//    P716xSetDacGateTrigCtrlOutLListResetState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_OUT_CTRL_LLIST_RUN );
//    P716xSetDacGateTrigCtrlTrigClearState(     MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_RUN );
//    
    // Flush the CPU caches, DAC input FIFOs
    PTK716X_DMASyncCpu( &MOD->txDmaBuf[ 0 ] );
    P716xDacFifoFlush( &MOD->p716xRegs, P716x_DAC1 + dacChan );

    //  Clear all DAC interrupt flags
    P716xClearDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_ALL );
    
    // Before DMA starts, confirm that the status is not set
    status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[dacChan].interruptFlag, P716x_DAC_INTR_CHAIN_END );
    if ( status != 0 )
    {
        MOD->exitCode = TRXD_EXIT_CODE_DAC_SET_TOO_EARLY;
        RKLog( "ERROR. Premature DAC interrupt flag." );
        return exitHandler( MOD );
    }

    gettimeofday( &t0, NULL );
    
    // Start the DAC DMA
    P716xDacDmaStart( &MOD->p716xRegs, dacChan );

    status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_CHAIN_END );
    RKLog( "Waiting for Chain-End flag %d", status );
    do
    {
        status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_CHAIN_END );
        BaseboardDelayuS( 10 );
    } while ( status != P716x_DAC_INTR_CHAIN_END );

    RKLog( "Waiting for data transfer complete" );
    do
    {
        status = P716xGetDacDmaStatus( MOD->p716xRegs.dacRegs[ dacChan ].dmaStatus, P716x_DAC_DMA_STAT_ALL_DATA_RCV );
        BaseboardDelayuS( 10 );
    } while ( status != P716x_DAC_DMA_STAT_ALL_DATA_RCV );

    gettimeofday( &t1, NULL );
    
    RKLog( "DAC buffering took %.3f ms", timeval_delta(t0, t1) * 1000.0 );
    
    status = P716xGetDacCaptCount( MOD->p716xRegs.dacRegs[ dacChan ].ramCaptureCount );

    if (status == MOD->expectedTxCaptureCount)
    {
        RKLog( "Capture count = " HIGHLIGHT_GREEN( "%s" ) " / " HIGHLIGHT_GREEN( "%s" ), RKIntegerToCommaStyleString( status ), RKIntegerToCommaStyleString( MOD->expectedTxCaptureCount ) );
    }
    else
    {
        RKLog( "Capture count = " HIGHLIGHT_RED( "%s" ) " / " HIGHLIGHT_GREEN( "%s" ), RKIntegerToCommaStyleString( status ), RKIntegerToCommaStyleString( MOD->expectedTxCaptureCount ) );
    }

    // Flush the CPU caches again
    for (k = 0; k < NUM_TX_DMA_BUFS; k++ )
    {
        PTK716X_DMASyncCpu( &MOD->txDmaBuf[ k ] );
    }
    
    // Create a DMA Complete semaphore for this DAC
    if ( PTKIFC_SemaphoreCreate( MOD->ifcArgs, dacChan ) < 0 )
    {
        MOD->exitCode = TRXD_EXIT_CODE_SEMAPHORE_ALLOCATION;
        RKLog( "Error creating semaphore for DAC[%d].", dacChan );
        return exitHandler( MOD );
    }

//    P716xClearDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_ALL );
//    status = P716xGetDacDmaStatus( MOD->p716xRegs.dacRegs[ dacChan ].dmaStatus, P716x_DAC_DMA_STAT_ALL_DATA_RCV );

    // Clear Chain End interrupt flag
    P716xClearDacInterruptFlag( MOD->p716xRegs.dacRegs[dacChan].interruptFlag, P716x_DAC_INTR_ALL );

    // Connect and Enable Interrupt: P716x_DAC_INTR_LINK_END
    status = PTK716X_intEnable( MOD->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY | P716x_DAC_INTR_TRIG_CMPLT, MOD, dacDmaIntHandler );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
        RKLog( "DAC[%d] interrupt enabling error.", dacChan );
        return exitHandler( MOD );
    }

    P716xSetDacInterruptEnable( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_TRIG_CMPLT );
    RKLog( "Trigger Complete Interrupt is enabled" );
    
    P716xDacFifoFlush( &MOD->p716xRegs, P716x_DAC1 + dacChan );
    
    // Release Output Control Linked List state machine
    P716xSetDacGateTrigCtrlOutLListResetState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_OUT_CTRL_LLIST_RUN );

    // Restore back to 'READ' direction
    if ( ( status = P716xGetDacChanStatPwrMgmntAcquireType( MOD->p716xRegs.dacRegs[ dacChan ].chanStatPowerMgmnt ) ) == P716x_DAC_CHAN_STAT_PWR_MGMNT_ACQ_TYPE_DDR )
    {
        P716xSetDacRamCtrlDDRDataDirection( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_DDR_DATA_DIR_READ );
    }
    
    // Arm trigger
    //unsigned int gateSel = P716xGetDacGateTrigCtrlGateSelect( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl );
    //printf( "DAC gateSel = %d\n", gateSel);
    //P716xSetDacGateTrigCtrlGateSelect( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_GATE_AB_SEL_NORM );
    P716xSetDacGateTrigCtrlTrigClearState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_DEASSERT );
    

    // Reset & Release Capture Memory
//    P716xSetDacRamCtrlRamResetState( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_RESET );
//    P716xSetDacRamCtrlRamResetState( MOD->p716xRegs.dacRegs[ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_RUN );
//
    
    // Clear all DAC flags
//    P716xClearDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_ALL );
    
//    P716xSetDacInterruptEnable( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY | P716x_DAC_INTR_LINK_END );
    
//    RKLog( "DAC[%d] trigger complete interrupt enabled.", dacChan );

    #ifdef WANT_FIFO_EMPTY_INT

    status = PTK716X_intEnable( MOD->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY, MOD, dacFiFoEmptyHandler );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
        RKLog( "DAC[%d] interrupt enabling error.", dacChan );
        return exitHandler( MOD );
    }
    P716xSetDacInterruptEnable( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_LINK_END | P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY );

    #endif

    //status = P716xGetDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_ALL_DATA_RCV );
    //printf( "---- Data Receive flag = 0x%016lx\n", status );

    // -------------------------------------------------- Clear and Sync --------------------------------------------------

    //P716xRegDump( &MOD->p716xRegs, stderr );

    // Set the User LED to something we connected in user-app-container
    P716xSetLedCtrlUserLedSource( MOD->p716xRegs.LEDControl, P716x_LED_CTRL_USER_LED_SRC_USER_DRIVE );

    // Start all the DMAs
    P716xDacDmaStart( &MOD->p716xRegs, P716x_DAC1 );
    for ( i = 0; i < NUM_RX; i++ )
    {
        P716xAdcDmaStart( &MOD->p716xRegs, P716x_ADC1 + i );
    }

    trigModuleInit( MOD->trig );

    BaseboardDelayuS( 500 );

    return 0;
}

// ----------------------------------------------------------------------------------------------------

void dacDmaIntHandler( PVOID hDev, LONG dacChan, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    MODULE_RESRC *M = ( MODULE_RESRC * )userData;
    
    // const int i = ( int )dacChan - P716x_DAC1;
    const int i = 0;
    
    // Confirm this is a wanted interrupt
    if ( intResult->intFlag & P716x_DAC_INTR_TRIG_CMPLT )
    {
        if ( M->loopCount-- <= 0 && M->active )
        {
            printf( "\033[1;35m <-   Deactivate\033[0m\n" );
            // Deactivate the master
            M->active = 0;

            //stopPulsing( M );

            //P716xDacDmaAbort( &M->p716xRegs, P716x_DAC1 );
            
            // Disable the interrupt end
            P716xMaskDacInterrupt( M->p716xRegs.dacRegs[ i ].interruptEnable, P716x_DAC_INTR_LINK_END );

            BaseboardDelayuS( 500 );
        }
        M->txTic++;

        // Post semaphore for dataCollector()
        PTKIFC_SemaphorePost( M->ifcArgs, i );
    }
    
    if ( intResult->intFlag & P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY )
    {
        fprintf(stderr, "DAC FIFO empty %d\n", ( int )intResult->intCounter );
    }
}


void adcDmaIntHandler( PVOID hDev, LONG adcChan, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    MODULE_RESRC *M = ( MODULE_RESRC * )userData;
    
    const int i = ( int )adcChan - P716x_ADC1;
    
    if ( ! M->active ) {
        return;
    }

    int k = ( int )( ( intResult->intCounter - 1 ) % NUM_RX_DMA_BUFS );
//    int p = ( int )( ( intResult->intCounter - 1 ) % NUM_TEST_PULSES );
    int p = k;

    //printf( "\033[1;3%dm   -> adcDmaIntHandler[%d]\033[0m   %d  %zu\n", (i > 1 ? 6 : i + 2), i, k, intResult->intCounter );

    memcpy( &M->rxHostBuf[ i ][ p * M->rxBufSize ], M->rxDmaBuf[ i ][ k ].usrBuf, M->rxBufSize );
    M->rxTic[ i ]++;

    while ( intResult->intLost > 0 )
    {
        intResult->intLost--;
        intResult->intCounter++;

        k = k == NUM_RX_DMA_BUFS - 1 ? 0 : k + 1;
        //p = p == NUM_TEST_PULSES - 1 ? 0 : p + 1;
        p = k;
        memcpy( &M->rxHostBuf[ i ][ p * M->rxBufSize ], M->rxDmaBuf[ i ][ k ].usrBuf, M->rxBufSize );
        
        M->rxTic[ i ]++;
    }

    #ifdef WAIT_FOR_RX_SEM
    PTKIFC_SemaphorePost( M->ifcArgs, 4 + i );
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

    startPulsing(MOD);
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
    ts.tv_sec += 1;

    // Wait for dataCollector() to end
    sem_timedwait( &MOD->semHead, &ts );
}

void waitUntilModuleEnded( MODULE_RESRC *MOD )
{
    int i;
    struct timespec ts = {0, 0};

    while ( MOD->active )
        usleep( 100000 );

    // One second ahead to time out
    if ( clock_gettime( CLOCK_REALTIME, &ts ) == -1 )
    {
        RKLog( "ERROR. Failed in clock_gettime().\n" );
    }
    ts.tv_sec += 1;

    // Wait for dataCollector() to end
    sem_timedwait( &MOD->semHead, &ts );
}

