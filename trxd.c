#include "trxd.h"

static int  exitHandler( MODULE_RESRC *moduleResrc )
{
    // Abort DMA
    P716xDacDmaAbort( &moduleResrc->p716xRegs, ( unsigned int )moduleResrc->dacChan );
    
    // Close and Dealloc the DMA
//    PTK716X_DMAFreeMem()
    //    PTK716X_DMAClose()
    
    // Close any open devices
    PTKHLL_DeviceClose( moduleResrc );
    
    // Library was initialized, uninit now
    PTK716X_LibUninit();
    
    // Release all OS-dependent resources
    PTKIFC_UnInit( ( moduleResrc->ifcArgs ) );
    
    return( ( moduleResrc->exitCode ) );
}

/**************************************************************************/

//
// NOTE: This function will be called by PTKHLL_DeviceFindAndOpen()
//

static int PTKHLL_DeviceInit( MODULE_RESRC *moduleResrc )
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

    // reset all registers to default values
    P716xResetRegs( &moduleResrc->p716xRegs );
    
    // load global parameter table with default values
    P716xSetGlobalDefaults( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xGlobalParams );
    
    // ------------ Bill said not needed ------------------- ( pending 2015/11/7 )
    
//    // initialize CDC registers address and board resource tables
//    P716xCdcInitRegAddr( moduleResrc->BAR0Base, &moduleResrc->p716xRegs );
//    
//    P716xCdcResetRegs( &moduleResrc->p716xRegs );
//    
//    // load
//    P716xCdcSetDefaults( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xCdcParams );
    
    // -----------------------------------------------------
    
    // load DAC parameter tables with default values
    P716xSetDacDefaults( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xDacParams );
    
    // load DAC5688 parameter tables with default values;
    DAC5688SetParamsDefaults( &moduleResrc->dac5688Params );
    
    // Set all buffers to NULL
    moduleResrc->txDmaBuf.usrBuf = NULL;
    for ( i = 0; i < 3; i++ ) {
        for ( k = 0; k < NUM_DMA_BUFS; k++ ) {
            moduleResrc->rxDmaBuf[ i ][ k ].usrBuf = NULL;
        }
        moduleResrc->mdDmaBuf[ i ].usrBuf = NULL;
    }
    
    // report BAR addresses
    PTKHLL_DisplayBarAddresses( PROGRAM_ID, moduleResrc );
    
    // display PCIe information
    displayPcieLinkStatus( moduleResrc );
    
    // display board information
    displayBoardInfo( moduleResrc );
    
    // check for available channels
    //displayChannels( moduleResrc );
    
    // display EEPROM values
    //displayEEPromValues( moduleResrc );
    
    return 0;
}

int loadWaveform( MODULE_RESRC *MOD )
{
    // Allocate DMA?
    
    // Convert samples to the required format
    
    // Initiate DMA transfer
    
    // Setup DAC parameters
    
    // Setup DAC5688 chip parameters
    
    // Setup more registers for other parameters: PLL, interpolation, etc.
    
    // Retrieve DAC CLK
    
    // generate channel-packed IQ data
    int ii = 0;
    float m, t;
    int16_t *sample = ( int16_t * )MOD->txDmaBuf.usrBuf;
    
    // set the very first sample to be a sharp peak (for scope triggering)
    //    *sample++ = 0;      // t = 0
    //    *sample++ = 32767;  // t = 0
    //    *sample++ = 0;      // t = 1
    //    *sample++ = 0;      // t = 1
    //    *sample++ = 32767;  // t = 2
    //    *sample++ = 0;      // t = 2
    
    *sample++ = 32767;  // t = 0 channel A
    *sample++ = 32767;  // t = 0 channel B
    
    const int pwn = 3200;
    const float phi = M_PI * ((pwn - 2) * 0.0001f) * (2 * 0.001f);
    
    // emulate < 100% duty cycle
    const float chirpRate = 0.0001f;
    for ( ii = 2; ii < pwn; ii += 2 )
    {
        t = ( float )ii * 0.0001f;
        // channel 1
        m = ( float )( ii        ) * chirpRate;
        *sample++ = ( int16_t )( 10000.0f * cosf( M_PI * m * t ) );
        //*sample++ = ( int16_t )10000.0f;
        
        // channel 2
        
        m = ( float )( 2 * pwn - ii ) * chirpRate;
        //*sample++ = ( int16_t )( 10000.0f * cosf( M_PI * m * t - phi ) );
        
        //*sample++ = ( int16_t )( 10000.0f * cosf( M_PI * m * t ) );
        
        *sample++ = ( int16_t )10000.0f;
    }
    
    RKLog( "Expected pulsewidth = %.2f us\n", ( float )ii * 0.5e6f / MOD->p716xGlobalParams.brdClkFreq );
    
    for ( ; ii < MOD->txBufSize; ii++ )
    {
        *sample++ = 0;
    }
    
    RKLog( "Total buffer width = %.2f ms\n", ( float )MOD->txBufSize * 0.5e3f / MOD->p716xGlobalParams.brdClkFreq );

    
    
    return 0;
}

void ducDmaIntHandler( PVOID hDev, LONG intSource, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    MODULE_RESRC *M = ( MODULE_RESRC *)userData;
    
    P716x_DAC_REG_ADDR *dacRegs = &M->p716xRegs.dacRegs[ M->dacChan ];
    
    printf( "ducDmaIntHandler\n" );
    
    // Confirm this is a DUC DMA interrupt
    if ( intResult->intFlag & P716x_DAC_INTR_LINK_END )
    {
        if ( --M->loopCount <= 0 )
        {
            P716xMaskDacInterrupt( dacRegs->interruptEnable, P716x_DAC_INTR_LINK_END );
            
            // Post semaphore for main program
            PTKIFC_SemaphorePost( M->ifcArgs, M->dacChan );
        }
    }
}

void ddcDmaIntHandler( PVOID hDev, LONG dmaChannel, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    MODULE_RESRC *M = ( MODULE_RESRC *)userData;

    IFC_ARGS *ifcArgs = M->ifcArgs;
    PTKIFC_SemaphorePost( ifcArgs, (int)( 4 + dmaChannel ) );
}


/**************************************************************************/

int main( int argc, char **argv )
{
    int i, k;

    IFC_ARGS             ifcArgs;
    MODULE_RESRC        *MOD           = NULL;
    int                 *IDTable       = ( int * )&P716xValidIdTable;
    DWORD                numDevices;

    P716x_DAC_DMA_DESCRIPT_CWORD_PARAMS  dacDmaCword;
    P716x_DAC_DMA_LLIST_DESCRIPTOR       dacDmaDescriptor;

    DWORD                libStat          = PTK716X_STATUS_UNDEFINED;
    DWORD                status           = PTK716X_STATUS_OK;

    int                  ret;

    
    // RK framework related init
    sprintf( rkGlobalParameters.program, "TRXD" );
    rkGlobalParameters.stream = stdout;

    // Initialize OS-dependent Resources
    PTKIFC_Init( &ifcArgs );
    
    // Initialize the PTK716X library
    libStat = PTK716X_LibInit();
    if ( libStat != PTK716X_STATUS_OK )
    {
        RKLog( "Error initializing the library." );
        return EXIT_FAILURE;
    }
    
    // Find and open a Pentek device
    RKLog( "Scanning for modules\n" );
    printf( "\n" );
    MOD = PTKHLL_DeviceFindAndOpen( IDTable, &numDevices );
    if ( numDevices == 0 )
    {
        // no module found
        RKLog( "Could not find any transceiver modules.\n" );
        return EXIT_FAILURE;
    }
    
    // Copy over the library stat, ifc, etc.
    MOD->exitCode = TRXD_EXIT_CODE_NO_ERROR;
    MOD->ifcArgs = &ifcArgs;
    
    // other parameters that I added
    MOD->active = TRUE;
    MOD->dacChan = 0;
    MOD->loopCount = 5000;
    MOD->txBufSize = 400000;
    MOD->rxBufSize = 400000;
    MOD->ddcDecimation = MOD->p716xBrdResrc.DDCDecMin;

    // Copy out some parameters for convenient coding
    const int dacChan = MOD->dacChan;
    
    printf( "\n" );
    RKLog( "p716xRegs @ %p   p716xBrdResrc @ %p   moduleId = %lu",
            &MOD->p716xRegs,
            &MOD->p716xBrdResrc,
            MOD->moduleId );
    
    // ------------------------- alloc --------------------------
    
    RKLog( "Allocating DMA data buffers ...\n" );
    
    
    // Open a DMA channel for input
    unsigned int dmaChannel = 0;
    
    status = PTK716X_DMAOpen( MOD->hDev, dmaChannel, &MOD->txDmaHandle );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
        RKLog( "Error opening DMA channel for TX\n" );
        return exitHandler( MOD );
    }
    
    // Allocate the DMA data buffer
    status = PTK716X_DMAAllocMem( MOD->txDmaHandle, MOD->txBufSize << 2, &MOD->txDmaBuf, TRUE );
    
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_DMA_DATA_ALLOCATION;
        RKLog( "Error allocating transmit DMA buffer.\n" );
        return exitHandler( MOD );
    }
    
    for ( i = 0; i < NUM_RX; i++ )
    {
        // Open a DMA channel for input[ i ]
        unsigned int dmaChannel = 4 + i;       // 0 - 3 are reserved for TX
        status = PTK716X_DMAOpen( MOD->hDev, dmaChannel, &MOD->rxDmaHandle[ i ] );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
            RKLog( "Error opening DMA channel for RX %d\n", i );
            return exitHandler( MOD );
        }
        
        for ( k = 0; k < NUM_DMA_BUFS; k++ ) {
            status = PTK716X_DMAAllocMem( MOD->rxDmaHandle[ i ], MOD->rxBufSize, &MOD->rxDmaBuf[ i ][ k ], TRUE );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_RX0_DMA_ALLOCATION + i;
                RKLog( "Error allocating receive DMA buffer [ %d ][ %d ]\n", i, k );
                return exitHandler( MOD );
            }
        }

        // Metadata for input[ i ]
        status = PTK716X_DMAAllocMem( MOD->rxDmaHandle[ i ], P716x_META_DATA_BUF_SIZE, &MOD->mdDmaBuf[ i ], TRUE );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_RX0_META_DATA_ALLOCATION + i;
            RKLog( "Error allocating metadata DMA buffer %d.\n", i );
            return exitHandler( MOD );
        }
    }

    RKLog( "DMA data buffers allocated.\n" );


    // -------------------------------------------------- timing --------------------------------------------------
    
    MOD->p716xGlobalParams.brdClkFreq                  = TRXD_BRD_CLK_FREQ;
    MOD->p716xGlobalParams.clockAFreq                  = TRXD_BRD_CLK_FREQ;
    MOD->p716xGlobalParams.clockBFreq                  = TRXD_BRD_CLK_FREQ;                                // DAC's maximum input rate is 250 MHz

    MOD->p716xGlobalParams.sbusParams.vcxoOutput       = P716x_SBUS_CTRL1_VCXO_OUT_ENABLE;
    MOD->p716xGlobalParams.sbusParams.clockMaster      = P716x_SBUS_CTRL1_CLK_MASTER_ENABLE;
    MOD->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_VCXO_EXT_CLK_REF;        // use external 10-MHz clock as reference

//    moduleResrc->p716xGlobalParams.sbusParams.vcxoOutput       = P716x_SBUS_CTRL1_VCXO_OUT_DISABLE;
//    moduleResrc->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_EXT_CLK;
    
    MOD->p716xGlobalParams.sbusParams.clockASource     = P716x_CLK_CTRL_STAT_FPGA_CLKB_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock A
    MOD->p716xGlobalParams.sbusParams.gateASyncAMaster = P716x_SBUS_CTRL1_GATEA_SYNCA_MASTER_ENABLE;
    MOD->p716xGlobalParams.sbusParams.gateARecSource   = P716x_SBUS_CTRL2_GATEA_RCV_SRC_GATE_REG;
    MOD->p716xGlobalParams.sbusParams.syncARecSource   = P716x_SBUS_CTRL2_SYNCA_RCV_SRC_SYNC_REG;
    
    MOD->p716xGlobalParams.sbusParams.clockBSource     = P716x_CLK_CTRL_STAT_FPGA_CLKB_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock B
    MOD->p716xGlobalParams.sbusParams.gateBSyncBMaster = P716x_SBUS_CTRL1_GATEB_SYNCB_MASTER_ENABLE;
    MOD->p716xGlobalParams.sbusParams.gateBRecSource   = P716x_SBUS_CTRL2_GATEB_RCV_SRC_GATE_REG;
    MOD->p716xGlobalParams.sbusParams.syncBRecSource   = P716x_SBUS_CTRL2_SYNCB_RCV_SRC_SYNC_REG;

    status = P716xCdcCalcDividers( &MOD->p716xRegs, &MOD->p716xGlobalParams.cdcParams, MOD->p716xGlobalParams.brdClkFreq, TRXD_REF_CLK_FREQ );
    if ( status != PTK716X_STATUS_OK )
    {
        RKLog( "Error deriving CDC parameters.  status = %d\n", status );
        MOD->exitCode = TRXD_EXIT_CODE_CDC_CALC;
        return exitHandler( MOD );
    }
    
    status = P716xCdcCalcDividers( &MOD->p716xRegs, &MOD->p716xGlobalParams.cdcParams, MOD->p716xGlobalParams.clockBFreq, TRXD_REF_CLK_FREQ );
    if ( status != PTK716X_STATUS_OK )
    {
        RKLog( "Error deriving CDC parameters.  status = %d\n", status );
        MOD->exitCode = TRXD_EXIT_CODE_CDC_CALC;
        return exitHandler( MOD );
    }


//    unsigned int divDAC = P716xCdcDetermineClockDivider( &moduleResrc->p716xRegs, TRXD_DAC_CLK_FREQ, moduleResrc->p716xGlobalParams.brdClkFreq, 0 );
//    unsigned int divDDC = P716xCdcDetermineClockDivider( &moduleResrc->p716xRegs, TRXD_DDC_CLK_FREQ, moduleResrc->p716xGlobalParams.brdClkFreq, 0 );
//    RKLog( "divDAC = %lu   divDDC = %lu\n", divDAC, divDDC );
    
    RKLog( "numDAC = %d   numDDC = %d (DecMin = %d)\n",
          MOD->p716xBrdResrc.numDAC, MOD->p716xBrdResrc.numDDC, MOD->p716xBrdResrc.DDCDecMin );
    
    RKLog( "Ext. Ref @ %s Hz\n",
          RKIntegerToCommaStyleString(MOD->p716xGlobalParams.extRefClkFreq));
    
    RKLog( "Board @ %s Hz   Clock A @ %s Hz   Clock B @ %s Hz\n",
          RKIntegerToCommaStyleString(MOD->p716xGlobalParams.brdClkFreq),
          RKIntegerToCommaStyleString(MOD->p716xGlobalParams.clockAFreq),
          RKIntegerToCommaStyleString(MOD->p716xGlobalParams.clockBFreq));

    // DAC frequency to the maximum for maximum fidelity
    //moduleResrc->p716xBrdResrc.dacDefaultFreq  = TRXD_DAC_CLK_FREQ * 0.5;                            // Maximum DAC clock 800 MHz
    //moduleResrc->p716xBrdResrc.adcDefaultFreq  = TRXD_ADC_CLK_FREQ;                                  // Maximum ADC clock 200 MHz
    
    RKLog( "DAC Default @ %s Hz\n", RKIntegerToCommaStyleString( MOD->p716xBrdResrc.dacDefaultFreq ) );
    RKLog( "ADC Default @ %s Hz\n", RKIntegerToCommaStyleString( MOD->p716xBrdResrc.adcDefaultFreq ) );

    // -------------------------------------------------- DAC / DUC parameters ---------------------------------------------------
    

    // DAC data control register
    MOD->p716xDacParams.dataSource     = P716x_DAC_DATA_CTRL_DATA_SRC_DMA_RAM;
    MOD->p716xDacParams.rateDivide     = 1;
    
    // DAC Gate / Trigger control register
    MOD->p716xDacParams.triggerMode    = P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_TRIG;
    MOD->p716xDacParams.gateTrigEnable = P716x_DAC_GATE_TRIG_CTRL_GATE_TRIG_ENABLE;

    // set DAC5688 parameters
    MOD->dac5688Params.inselMode       = DAC5688_CONFIG1_INSELMODE_NORMAL;
    MOD->dac5688Params.interpValue     = DAC5688_CONFIG1_INTERP_VALUE_2X;             // Interpolation factor, 200 Mbps x 4 --> 800 Msps DAC output
    MOD->dac5688Params.diffClkEna      = DAC5688_CONFIG2_DIFFCLK_DISABLE;
    MOD->dac5688Params.clk1InEna       = DAC5688_CONFIG2_CLK1_IN_DISABLE;             //
    MOD->dac5688Params.clk1cInEna      = DAC5688_CONFIG2_CLK1C_IN_DISABLE;            // Disable so we can check the lock status of the PLL
    MOD->dac5688Params.fir4Ena         = DAC5688_CONFIG2_FIR4_ENABLE;
    MOD->dac5688Params.mixerEna        = DAC5688_CONFIG2_MIXER_ENABLE;                // Enable the DUC mixing
    MOD->dac5688Params.ncoFrequency    = TRXD_IF_FREQ;                                // Set NCO Frequency to our IF (Hz)
    MOD->dac5688Params.ncoSel          = DAC5688_CONFIG22_SYNC_SIF_SIG;               // Software sync for all functions
    MOD->dac5688Params.ncoRegSel       = DAC5688_CONFIG22_SYNC_SIF_SIG;
    MOD->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_SYNC_SIF_SIG;
    MOD->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_SYNC_SIF_SIG;
    MOD->dac5688Params.fifoSel         = DAC5688_CONFIG23_SYNC_SIF_SIG;
    MOD->dac5688Params.pllEna          = DAC5688_CONFIG26_PLL_DISABLE;                // Disable the PLL
    MOD->dac5688Params.pllMvalue       = DAC5688_CONFIG29_PLL_M_VALUE_8;
    MOD->dac5688Params.pllNvalue       = DAC5688_CONFIG29_PLL_N_VALUE_2;
    MOD->dac5688Params.io1p83p3        = DAC5688_CONFIG26_IO_1P8_3P3_SET;
    MOD->dac5688Params.pllGain         = 0x01;
    MOD->dac5688Params.pllRange        = 0x01;
    MOD->dac5688Params.dacACoarseGain  = 0xF0L;
    MOD->dac5688Params.dacBCoarseGain  = 0xF0L;
    
    // -------------------------------------------------- ADC / DDC parameters --------------------------------------------------

    for ( i = 0; i < NUM_RX; i++ )
    {
        MOD->p716xAdcParams[ i ].gateTrigEnable      = P716x_ADC_GATE_TRIG_CTRL_GATE_TRIG_IN_ENABLE;
        MOD->p716xAdcParams[ i ].dataPackMode        = P716x_ADC_DATA_CTRL_PACK_MODE_IQ_DATA_PACK;
        MOD->p716xAdcParams[ i ].rateDivide          = 1;
        MOD->p716xAdcParams[ i ].dataSelect          = P716x_ADC_DATA_CTRL_USR_DATA_SEL_USER;          // set channel data select to the DDC
        MOD->p716xAdcParams[ i ].userDataValidEnable = P716x_ADC_GATE_TRIG_CTRL_USER_DVAL_ENABLE;      // set channel data select to the DDC

        MOD->p716xDdcParams[ i ].tuningFreq          = TRXD_IF_FREQ;
        MOD->p716xDdcParams[ i ].coreSync            = P716x_DDC_CORE_CTRL_CORE_SYNC_ENABLE;
        MOD->p716xDdcParams[ i ].accSync             = P716x_DDC_CH_CTRL1_ACC_SYNC_ENABLE;
        MOD->p716xDdcParams[ i ].fmtrSync            = P716x_DDC_CH_CTRL2_FMTR_SYNC_ENABLE;
        MOD->p716xDdcParams[ i ].ddcOut              = P716x_DDC_CH_CTRL2_DDC_OUT_ENABLE;
        
        MOD->p716xDdcParams[ i ].iDataInputSel       = P716x_DDC_INP_MUX_CTRL_DDC_IDATA_SEL_ADC1 + i;
        MOD->p716xDdcParams[ i ].qDataInputSel       = P716x_DDC_INP_MUX_CTRL_DDC_QDATA_SEL_ZERO;
        MOD->p716xDdcParams[ i ].cmplxInput          = P716x_DDC_INP_MUX_CTRL_CMPLX_INP_DISABLE;

        status = PTKHLL_VerifyRamPath( 0, &MOD->p716xRegs, &MOD->p716xAdcParams[ i ] );
        if ( status == 0 )
        {
            RKLog( "INFO : No onboard RAM available for channel %d.\n", i );
        }

        unsigned actualDecimation = 0;
        
        ret = P716xCalcDdcStageDecimation( MOD->ddcDecimation,
                                          &MOD->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE1 ].decimation,
                                          &MOD->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE2 ].decimation,
                                          &actualDecimation,
                                          &MOD->p716xDdcParams[ i ].firStage2,
                                          &MOD->p716xBrdResrc );

        // If there was an error setting the decimation ratio
        if ( ret )
        {
            RKLog( "Actual decimation[ %d ] = %d\n", i, actualDecimation );
        }
        
        // Enable FIR sync for both stages
        MOD->p716xDdcParams[ i ].stage[P716x_DDC_STAGE1].firSync = P716x_DDC_CH_CTRL2_ST1_FIR_SYNC_ENABLE;
        MOD->p716xDdcParams[ i ].stage[P716x_DDC_STAGE2].firSync = P716x_DDC_CH_CTRL2_ST2_FIR_SYNC_ENABLE;
    }
    

    
    // Apply the global parameters: CDC, SBUS, ADC, DDC, DAC, etc.
    P716xInitGlobalRegs( &MOD->p716xGlobalParams, &MOD->p716xRegs );
    
    
    
    // Apply the DAC parameters
    status = P716xInitDacRegs( &MOD->p716xDacParams, &MOD->p716xRegs, P716x_DAC1 );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC;
        return exitHandler( MOD );
    }
    
    // Apply the DAC5688 parameters
    DAC5688InitDac5688Regs( ( unsigned int * )( MOD->p716xRegs.dacRegs[ dacChan ].serialAddr ), &MOD->dac5688Params, TRXD_BRD_CLK_FREQ );

    
    // Sync
    DAC5688GenerateSifSync( ( unsigned int * )( MOD->p716xRegs.dacRegs[ dacChan ].serialAddr ));
    
    // Flush the CPU caches
    PTK716X_DMASyncCpu( &MOD->txDmaBuf );

    
    // Setup all the receive channels
    for ( i = 0; i < NUM_RX; i++ ) {
        status = P716xInitAdcRegs( &MOD->p716xAdcParams[ i ], &MOD->p716xRegs, i );
        if ( status )
        {
            RKLog( "Error applying ADC parameters for cahnnel %d.\n", i );
            MOD->exitCode = TRXD_EXIT_CODE_RX_PARAMS;
            return exitHandler( MOD );
        }
        P716xInitDdcRegs( &MOD->p716xDdcParams[ i ], &MOD->p716xDdcRegs, i, MOD->p716xGlobalParams.brdClkFreq );
    
        status = PTKHLL_DdcLoadFilter( MOD->moduleId, i, P716x_DDC_STAGE1, &MOD->p716xDdcRegs, &MOD->p716xDdcParams[ i ] );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE1;
            RKLog( "Error setting stage 1 DDC filter.\n" );
            return exitHandler( MOD );
        }

        if ( MOD->p716xDdcParams[ i ].firStage2 == P716x_DDC_CH_CTRL1_ST2_FIR_ENABLE )
        {
            status = PTKHLL_DdcLoadFilter( MOD->moduleId, i, P716x_DDC_STAGE2, &MOD->p716xDdcRegs, &MOD->p716xDdcParams[ i ] );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE2;
                RKLog( "Error setting stage 2 DDC filter.\n" );
                return exitHandler( MOD );
            }
        }
    }
    
    // Create threads for each input channel
    // Create semaphore for exclusive access
    
    // Pulse the gate
    
    // Eventually, wait for all threads to finish
    // Use moduleResrc->active
    
    
    
    // Toggle sync to synchronize all DDC channels
    P716xPulseGenerate( MOD->p716xRegs.syncAGenerate );

    RKLog( "DDC synchronized.\n" );
    

    P716x_ADC_TRIG_CTRL_LLIST_DEFINITION  rxLListDef;
    P716x_ADC_DMA_LLIST_DESCRIPTOR        dmaDescriptor[ NUM_DMA_BUFS ];

    // Setting up the channel triggering
    for ( i = 0; i < NUM_RX; i++ )
    {
        // Trigger setup for the channel
        P716xSetAdcGateTrigCtrlTriggerClearState( MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RESET );
        P716xSetAdcGateTrigCtrlTriggerMode(       MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_MODE_TRIG );
        P716xSetAdcGateTrigCtrlTrigLinkListState( MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_LLIST_RESET );
        
        rxLListDef.delay = 4;
        rxLListDef.repeat = 0;
        rxLListDef.length = NUM_DMA_BUFS * ( MOD->rxBufSize >> 2 ) - 1;
        rxLListDef.linkCtrl = P716x_ADC_ICTRL_LLIST_NEXT_LINK_CTRL_TRIG;
 
        // Apply the link list definition, set the link list start index to 0
        P716xInitAdcTrigCtrlLListLink( &rxLListDef, &MOD->p716xRegs, i, 0 );
        P716xSetAdcTrigLinkedListStart( MOD->p716xRegs.adcRegs[ i ].trigCtrlLListStart, 0 );

        // Return the trigger clear bit to 0, release trigger linked list state machine from reset
        P716xSetAdcGateTrigCtrlTriggerClearState( MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RUN );
        P716xSetAdcGateTrigCtrlTrigLinkListState( MOD->p716xRegs.adcRegs[ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_LLIST_RUN );
     
        // Setup and apply the descriptor
        for ( k = 0; k < NUM_DMA_BUFS; k++ )
        {
            if ( k == 0 )
            {
                // First descriptor
                if ( NUM_DMA_BUFS == 1 )
                {
                    // Single descriptor setup
                    dmaDescriptor[ k ].linkCtrlWord
                    = ( 0 << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                    | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                    | P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE
                    | P716x_ADC_DMA_CWORD_END_OF_CHAIN_DISABLE;
                }
                // Multiple descriptor setup
                else
                {
                    dmaDescriptor[ k ].linkCtrlWord
                    = ( ( k + 1 ) << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                    | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                    | P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE;
                }
            }
            else if ( k != ( NUM_DMA_BUFS - 1 ) )
            {
                dmaDescriptor[ k ].linkCtrlWord
                = ( ( k + 1 ) << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                | P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE;
            }
            else
            {
                dmaDescriptor[ k ].linkCtrlWord
                = ( 0 << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                | P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE
                | P716x_ADC_DMA_CWORD_END_OF_CHAIN_DISABLE;
            }
            
            dmaDescriptor[ k ].xferLength = MOD->rxBufSize;
            P716xSetAdcDmaLListDescriptorAddress( MOD->rxDmaBuf[ i ][ k ].kernBuf, &dmaDescriptor[ k ].mswAddress, &dmaDescriptor[ k ].lswAddress );
            
            // Apply the descriptor parameters
            P716xInitAdcDmaLListDescriptor( &dmaDescriptor[ k ], &MOD->p716xRegs, P716x_ADC1 + i, k );
        }
        
        // Reset the DMA linked list engine and FIFO
        P716xAdcDmaReset( &MOD->p716xRegs, P716x_ADC1 + i );

        // Put Input DMA FIFO in reset
        P716xSetAdcDmaCtrlDmaInFifoResetState( MOD->p716xRegs.adcRegs[ i ].dmaControl, P716x_ADC_DMA_CTRL_DMA_INPUT_FIFO_RESET );
        
        // Enable the DMA interrupt
        PTKIFC_MutexLock(MOD->ifcArgs, 0, ( unsigned long )IFC_WAIT_STATE_FOREVER );
        status = PTK716X_intEnable( MOD->hDev, PTK716X_PCIE_INTR_ADC_ACQ_MOD1 << i, P716x_ADC_INTR_LINK_END, ( PVOID )( MOD->ifcArgs ), ddcDmaIntHandler );
        PTKIFC_MutexUnlock( MOD->ifcArgs, 0 );

        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
            RKLog( "RX interrupt enabling error" );
            return exitHandler( MOD );
        }
        
        // Create a DMA complete semaphore for this DMA channel
        if ( PTKIFC_SemaphoreCreate( &ifcArgs, 4 + i ) < 0 )
        {
            MOD->exitCode = TRXD_EXIT_CODE_SEMAPHORE_ALLOCATION;
            RKLog( "Error creating semaphore for ADC.\n" );
            return exitHandler( MOD );
        }

        // Flush the CPU caches, ADC input FIFOs
        PTK716X_DMASyncCpu( &MOD->rxDmaBuf[ i ][ 0 ] );
        P716xAdcFifoFlush( &MOD->p716xRegs, P716x_ADC1 + i );

        // Clear all interrupt flags
        P716xClearAdcInterruptFlag( MOD->p716xRegs.adcRegs[ i ].interruptFlag, P716x_ADC_INTR_REG_MASK );

        // Release Input DMA FIFO Reset
        P716xSetAdcDmaCtrlDmaInFifoResetState( MOD->p716xRegs.adcRegs[ i ].dmaControl, P716x_ADC_DMA_CTRL_DMA_INPUT_FIFO_RUN );
        
        // Flush the CPU caches again
        PTK716X_DMASyncCpu( &MOD->rxDmaBuf[ i ][ 0 ] );

        // Start the DMA
        P716xAdcDmaStart( &MOD->p716xRegs, P716x_ADC1 + i );
    }
 

 
    // Setup link list for transmit
    P716x_DAC_OCTRL_LLIST_DEFINITION      txLListDef;
    txLListDef.delay     = 1;
    txLListDef.length    = MOD->txBufSize - 1;
    txLListDef.repeat    = 1;
    txLListDef.ramOffset = 0;
    
    


    
    
    // Set buffer to a value, for debug only
    memset( MOD->txDmaBuf.usrBuf, 0x5a, MOD->txBufSize << 2 );

    //loadWaveform( MOD );
    

    
    
    RKLog( "DAC PLL M = %s  N = %s\n",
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

    


    // Clear Trigger
    P716xSetDacGateTrigCtrlTrigClearState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_ASSERT );
    
    // for this example, select Gate mode
    P716xSetDacGateTrigCtrlTriggerMode( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_GATE );
    //P716xSetDacGateTrigCtrlTriggerMode( moduleResrc->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_TRIG );
    
    // return trigger clear bit to Run mode
    P716xSetDacGateTrigCtrlTrigClearState( MOD->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_DEASSERT );

    // Reset DMA controller & FIFO
    P716xSetDacDmaCtrlDmaResetState( MOD->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RESET );
    
    // Release DMA controller & FIFO
    P716xSetDacDmaCtrlDmaResetState( MOD->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RUN );

    // De-assert Gate B
    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
    
    //RKLog( "Clear all DAC interrupt flags.\n" );
    
    // Clear all DAC flags
    P716xClearDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_ALL );
    
    // Reset & Release Out FIFO
    P716xDacFifoFlush( &MOD->p716xRegs, P716x_DAC1 + dacChan );
    
    
    // Module DMA channel setup ------------------------------------
    
    /* Abort any existing transfers */
    P716xSetDacDmaCtrlDmaAdvanceState( MOD->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_ADV_WAIT );
    
    /* Set up DMA descriptor */
    dacDmaCword.readReqSize        = P716x_DAC_DMA_CWORD_READ_REQ_SIZE_4096;
    
    dacDmaCword.readReqSizeMode    = P716x_DAC_DMA_CWORD_READ_REQ_SIZE_MODE_AUTO;
    
    dacDmaCword.nextLinkIndx       = 0;
    dacDmaCword.startMode          = P716x_DAC_DMA_CWORD_START_MODE_AUTO;
    dacDmaCword.linkEndIntr        = P716x_DAC_DMA_CWORD_LINK_END_INTR_ENABLE;
    dacDmaCword.chainEndIntr       = P716x_DAC_DMA_CWORD_CHAIN_END_INTR_DISABLE;
    dacDmaCword.chainEnd           = P716x_DAC_DMA_CWORD_END_OF_CHAIN_DISABLE;
    
    dacDmaDescriptor.linkCtrlWord  = P716xBuildDacDmaLListDescriptCword( &dacDmaCword );
    dacDmaDescriptor.xferLength    = ( unsigned int )MOD->txBufSize << 2;
    dacDmaDescriptor.lswAddress    = ( unsigned int )MOD->txDmaBuf.kernBuf;
    dacDmaDescriptor.mswAddress    = ( unsigned int )( ( ( unsigned long long )( MOD->txDmaBuf.kernBuf ) ) >> 32 );
    
    // Program the DMA descriptor to RAM for channel [ dacChan ] with descriptor index = 0
    P716xInitDacDmaLListDescriptor( &dacDmaDescriptor, &MOD->p716xRegs, P716x_DAC1 + dacChan, 0 );

    unsigned int intrFlagPoll = P716x_PCIE_INTR_DAC_ACQ_MOD1 << dacChan;

    
    if ( INTERRUPT_ENABLED )
    {
        // Connect and Enable Interrupt
        status = PTK716X_intEnable( MOD->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_LINK_END, MOD, ducDmaIntHandler );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
            RKLog( "DAC interrupt enabling error" );
            return exitHandler( MOD );
        }
        
        RKLog( "DAC interrupt enabled." );
        
        // Create a DMA Complete semaphore for this DMA interrupt
        if ( ( PTKIFC_SemaphoreCreate( &ifcArgs, dacChan ) ) < 0 )
        {
            MOD->exitCode = TRXD_EXIT_CODE_SEMAPHORE_ALLOCATION;
            RKLog( "Error creating semaphore for DAC." );
            return exitHandler( MOD );
        }
    }
    else
    {
        // This is the interrupt flag we are looking for
        intrFlagPoll = P716x_PCIE_INTR_DAC_ACQ_MOD1 << dacChan;
        
        RKLog( "Polling of flag 0x%x will be performed.", intrFlagPoll );
        
        // Before data is released, confirm that the flag is not set
        status = P716xReadPcieInterruptFlag( MOD->p716xRegs.pcieInterruptFlag, intrFlagPoll );
        if ( status != 0 )
        {
            RKLog( "Going into an infinite loop?");
            while ( TRUE )
                BaseboardDelayuS( 10 );
        }
        
        P716xSetDacInterruptEnable( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_LINK_END );

    }

    // Start the DAC DMA - the DMA engine is armed, wait for trigger
    P716xDacDmaStart( &MOD->p716xRegs, dacChan );
    


    

    
    
    

    pthread_t tid;

    ret = pthread_create( &tid, NULL, boardBusMonitor, ( void * )MOD );
    if ( ret ) {
        RKLog( "Error setting up sync bus monitor.\n" );
    }
    
    
    
    
    

    // fire the gate --------------------------------------------------------------------

    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE );

    //P716xPulseGenerate( MOD->p716xRegs.gateBGenerate );
    
    /*

    RKLog( "Gate is generated.\n" );

    while ( !( PTKIFC_Kbhit() ) && loopCount )
    {
        // When all the interrupts are handled, the semphore will be posted in the ISR
        status = PTKIFC_SemaphoreWait( &ifcCurrent, dacChan, IFC_WAIT_STATE_MILSEC( 10000 ) );
        if ( status != PTK716X_STATUS_OK )
        {
            // semaphore timeout
            moduleResrc->exitCode = TRXD_EXIT_CODE_SEMAPHORE_TIMEOUT;
            RKLog( "Timeout waiting for semaphore.\n" );
            return exitHandler( moduleResrc );
        }
        else
        {
            loopCount--;
        }
    }

    // Turn gate off after the desired LOOP_COUNT is reached
    P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );

     */

    /*--------------------------------------------------------
     
    // Arm trigger
    P716xSetDacGateTrigCtrlTrigClearState( moduleResrc->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_DEASSERT );
    
    
    // Trigger
    P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE );
    
    
    // main loop
    while ( !( PTKIFC_Kbhit() ) && loopCount )
    {
        // Trigger off - get ready for setting the next trigger
        P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
        
        status = PTKIFC_SemaphoreWait( &ifcCurrent , dacChan, IFC_WAIT_STATE_MILSEC( 10000 ) );
        if ( status != PTK716X_STATUS_OK )
        {
            // semaphore wait timed out
            moduleResrc->exitCode = 10;
            return exitHandler( moduleResrc );
        }
        
        loopCount--;
        
        // Trigger
        P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE);
    }
    
    // Mask the interrupt
    P716xMaskDacInterrupt( moduleResrc->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_TRIG_CMPLT );
    
    // Turn gate off
    P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
    */
     

    
    if ( INTERRUPT_ENABLED )
    {
        // When all the interrupts are handled, the semphore will be posted in the ISR
        status = PTKIFC_SemaphoreWait( &ifcArgs, dacChan, IFC_WAIT_STATE_MILSEC( 25000 ) );
        
        if ( status != PTK716X_STATUS_OK )
        {
            // if we finished due to timeout, return error code
            MOD->exitCode = TRXD_EXIT_CODE_SEMAPHORE_TIMEOUT;
            RKLog( "Semaphore timeout" );
            return exitHandler( MOD );
        }
        else
        {
            P716xDacDmaAbort( &MOD->p716xRegs, dacChan );
            
            RKLog( "Semaphore is received." );
            
            // Turn gate off
            P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
        }
    }
    else
    {
        // Polling
        while ( MOD->loopCount-- )
        {
            BaseboardDelayuS( 10 );
            
            // Flag should be set after data is released
            do
            {
                status = P716xReadPcieInterruptFlag( MOD->p716xRegs.pcieInterruptFlag, intrFlagPoll );
            } while ( status != intrFlagPoll );
            
            // Mask the interrupt
            P716xMaskDacInterrupt( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_LINK_END );
            
            // Clear upper level Flag
            P716xClearPcieInterruptFlag( MOD->p716xRegs.pcieInterruptFlag, intrFlagPoll );
            
            // Clear End of Link Flag
            P716xClearDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_LINK_END );
            
            // Unmask the interrupt so the flags can be set again
            P716xUnmaskDacInterrupt( MOD->p716xRegs.dacRegs[dacChan].interruptEnable, P716x_DAC_INTR_LINK_END );
            
        }
        
        P716xDacDmaAbort( &MOD->p716xRegs, dacChan );
        
        // Turn gate off after the desired loop count is reached
        P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
    }
    
    
    // done
    RKLog( "All done." );
    return exitHandler( MOD );
    
}
