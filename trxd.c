#include "trxd.h"

static int  exitHandler( MODULE_RESRC *moduleResrc )
{
    // Abort DMA
    P716xDacDmaAbort( &moduleResrc->p716xRegs, ( unsigned int )moduleResrc->dacChan );
    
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

int loadWaveform( MODULE_RESRC *moduleResrc )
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
    int16_t *sample = ( int16_t * )moduleResrc->txDmaBuf.usrBuf;
    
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
    const float chirpRate = 0.001f;
    for ( ii = 2; ii < pwn; ii += 2 )
    {
        t = ( float )ii * 0.0001f;
        // channel 1
        m = ( float )( ii        ) * chirpRate;
        //*sample++ = ( int16_t )( 10000.0f * cosf( M_PI * m * t ) );
        *sample++ = ( int16_t )10000.0f;
        
        // channel 2
        
        m = ( float )( 2 * pwn - ii ) * chirpRate;
        //*sample++ = ( int16_t )( 10000.0f * cosf( M_PI * m * t - phi ) );
        
        //*sample++ = ( int16_t )( 10000.0f * cosf( M_PI * m * t ) );
        
        *sample++ = ( int16_t )10000.0f;
    }
    
    RKLog( "Expected pulsewidth = %.2f us\n", ( float )ii * 0.5e6f / moduleResrc->p716xGlobalParams.brdClkFreq );
    
    for ( ; ii < moduleResrc->txBufSize; ii++ )
    {
        *sample++ = 0;
    }
    
    RKLog( "Total buffer width = %.2f ms\n", ( float )moduleResrc->txBufSize * 0.5e3f / moduleResrc->p716xGlobalParams.brdClkFreq );

    
    
    return 0;
}

void ducDmaIntHandler( PVOID hDev, LONG intSource, PVOID userData, PTK716X_INT_RESULT *intResult )
{
//    P716x_DAC_REG_ADDR *dacRegs = ( P716x_DAC_REG_ADDR * )userData;
    
    MODULE_RESRC *moduleResrc = ( MODULE_RESRC *)userData;
    
    P716x_DAC_REG_ADDR *dacRegs = &moduleResrc->p716xRegs.dacRegs[ 0 ];
    
    // Confirm this is a DUC DMA interrupt
    if ( intResult->intFlag & P716x_DAC_INTR_LINK_END )
    {
        if ( --loopCount <= 0 )
        {
            P716xMaskDacInterrupt( dacRegs->interruptEnable, P716x_DAC_INTR_LINK_END );
            
            // Post semaphore for main program
            PTKIFC_SemaphorePost( moduleResrc->ifcArgs, moduleResrc->dacChan );
        }
    }
}


/**************************************************************************/

int main( int argc, char **argv )
{
    int i;

    IFC_ARGS             ifcCurrent;
    MODULE_RESRC        *moduleResrc   = NULL;
    int                 *IDTable       = ( int * )&P716xValidIdTable;
    DWORD                numDevices;

    P716x_DAC_DMA_DESCRIPT_CWORD_PARAMS  dacDmaCword;
    P716x_DAC_DMA_LLIST_DESCRIPTOR       dacDmaDescriptor;

    DWORD                libStat          = PTK716X_STATUS_UNDEFINED;
    DWORD                status           = PTK716X_STATUS_OK;

    int                  ret;

    
    loopCount = 1000;

    // Set all buffers to NULL
//    dmaTxBuffer.usrBuf = NULL;
//    for ( i = 0; i < 3; i++ ) {
//        dmaRxBuffer[ i ].usrBuf = NULL;
//        dmaRxBuffer[ i + 3 ].usrBuf = NULL;
//    }
//    dmaMetaDataBuffer.usrBuf = NULL;
    
    sprintf( rkGlobalParameters.program, "TRXD" );
    rkGlobalParameters.stream = stdout;

    // Initialize OS-dependent Resources
    PTKIFC_Init( &ifcCurrent );
    
    // initialize the PTK716X library
    libStat = PTK716X_LibInit();
    if ( libStat != PTK716X_STATUS_OK )
    {
        RKLog( "Error initializing the library." );
        return EXIT_FAILURE;
    }
    
    // find and open Pentek devices
    RKLog( "Scanning for modules\n" );
    printf( "\n" );
    moduleResrc = PTKHLL_DeviceFindAndOpen( IDTable, &numDevices );
    if ( numDevices == 0 )
    {
        // no module found
        RKLog( "Could not find any transceiver modules.\n" );
        return EXIT_FAILURE;
    }
    
    // Copy over the library stat, ifc, etc.
    moduleResrc->exitCode = TRXD_EXIT_CODE_NO_ERROR;
    moduleResrc->ifcArgs = &ifcCurrent;
    
    // other parameters that I added
    moduleResrc->active = TRUE;
    moduleResrc->dacChan = 0;
    moduleResrc->loopCount = 100000;
    moduleResrc->txBufSize = 400000;
    moduleResrc->rxBufSize = 400000;
    moduleResrc->ddcDecimation = moduleResrc->p716xBrdResrc.DDCDecMin;

    printf( "\n" );
    RKLog( "p716xRegs @ %p   p716xBrdResrc @ %p   moduleId = %lu",
            &moduleResrc->p716xRegs,
            &moduleResrc->p716xBrdResrc,
            moduleResrc->moduleId );
    
    // ------------------------- alloc --------------------------
    
    RKLog( "Allocating DMA data buffers ...\n" );
    
    
    // Open a DMA channel for input
    unsigned long dmaChannel = 0;
    
    status = PTK716X_DMAOpen( moduleResrc->hDev, dmaChannel, &moduleResrc->txDmaHandle );
    if ( status != PTK716X_STATUS_OK )
    {
        moduleResrc->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
        RKLog( "Error opening DMA channel for TX\n" );
        return exitHandler( moduleResrc );
    }
    
    // Allocate the DMA data buffer
    status = PTK716X_DMAAllocMem( moduleResrc->txDmaHandle, moduleResrc->txBufSize << 2, &moduleResrc->txDmaBuf, TRUE );
    
    if ( status != PTK716X_STATUS_OK )
    {
        moduleResrc->exitCode = TRXD_EXIT_CODE_DMA_DATA_ALLOCATION;
        RKLog( "Error allocating transmit DMA buffer.\n" );
        return exitHandler( moduleResrc );
    }
    
    for ( i = 0; i < 3; i++ )
    {
        // Open a DMA channel for input[ i ]
        unsigned long dmaChannel = 1 + i;       // 1 was used for TX
        status = PTK716X_DMAOpen( moduleResrc->hDev, dmaChannel, &moduleResrc->rxDmaHandle[ i ] );
        if ( status != PTK716X_STATUS_OK )
        {
            moduleResrc->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
            RKLog( "Error opening DMA channel for RX %d\n", i );
            return exitHandler( moduleResrc );
        }
        
        status = PTK716X_DMAAllocMem( moduleResrc->rxDmaHandle[ i ], moduleResrc->rxBufSize, &moduleResrc->rxDmaBuf[ i ][ 0 ], TRUE );
        if ( status != PTK716X_STATUS_OK )
        {
            moduleResrc->exitCode = TRXD_EXIT_CODE_RX0_DMA_ALLOCATION + i;
            RKLog( "Error allocating receive DMA buffer %d\n", i );
            return exitHandler( moduleResrc );
        }
        
        status = PTK716X_DMAAllocMem( moduleResrc->rxDmaHandle[ i ], moduleResrc->rxBufSize, &moduleResrc->rxDmaBuf[ i ][ 1 ], TRUE );
        if ( status != PTK716X_STATUS_OK )
        {
            moduleResrc->exitCode = TRXD_EXIT_CODE_RX0_DMA_ALLOCATION + i;
            RKLog( "Error allocating receive DMA buffer %d\n", i );
            return exitHandler( moduleResrc );
        }

        // Metadata for input[ i ]
        status = PTK716X_DMAAllocMem( moduleResrc->rxDmaHandle[ i ], P716x_META_DATA_BUF_SIZE, &moduleResrc->mdDmaBuf[ i ], TRUE );
        if ( status != PTK716X_STATUS_OK )
        {
            moduleResrc->exitCode = TRXD_EXIT_CODE_RX0_META_DATA_ALLOCATION + i;
            RKLog( "Error allocating metadata DMA buffer %d.\n", i );
            return exitHandler( moduleResrc );
        }
    }
    
    RKLog( "DMA data buffers allocated.\n" );


    // -------------------------------------------------- timing --------------------------------------------------
    
    moduleResrc->p716xGlobalParams.brdClkFreq                  = TRXD_BRD_CLK_FREQ;
    moduleResrc->p716xGlobalParams.clockAFreq                  = TRXD_BRD_CLK_FREQ;
    moduleResrc->p716xGlobalParams.clockBFreq                  = TRXD_BRD_CLK_FREQ;                                // DAC's maximum input rate is 250 MHz
    
    moduleResrc->p716xGlobalParams.sbusParams.vcxoOutput       = P716x_SBUS_CTRL1_VCXO_OUT_ENABLE;
    moduleResrc->p716xGlobalParams.sbusParams.clockMaster      = P716x_SBUS_CTRL1_CLK_MASTER_ENABLE;
    moduleResrc->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_VCXO_EXT_CLK_REF;        // use external 10-MHz clock as reference

//    moduleResrc->p716xGlobalParams.sbusParams.vcxoOutput       = P716x_SBUS_CTRL1_VCXO_OUT_DISABLE;
//    moduleResrc->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_EXT_CLK;
    
    moduleResrc->p716xGlobalParams.sbusParams.clockASource     = P716x_CLK_CTRL_STAT_FPGA_CLKB_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock A
    moduleResrc->p716xGlobalParams.sbusParams.gateASyncAMaster = P716x_SBUS_CTRL1_GATEA_SYNCA_MASTER_ENABLE;
    moduleResrc->p716xGlobalParams.sbusParams.gateARecSource   = P716x_SBUS_CTRL2_GATEA_RCV_SRC_GATE_REG;
    moduleResrc->p716xGlobalParams.sbusParams.syncARecSource   = P716x_SBUS_CTRL2_SYNCA_RCV_SRC_SYNC_REG;
    
    moduleResrc->p716xGlobalParams.sbusParams.clockBSource     = P716x_CLK_CTRL_STAT_FPGA_CLKB_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock B
    moduleResrc->p716xGlobalParams.sbusParams.gateBSyncBMaster = P716x_SBUS_CTRL1_GATEB_SYNCB_MASTER_ENABLE;
    moduleResrc->p716xGlobalParams.sbusParams.gateBRecSource   = P716x_SBUS_CTRL2_GATEB_RCV_SRC_GATE_REG;
    moduleResrc->p716xGlobalParams.sbusParams.syncBRecSource   = P716x_SBUS_CTRL2_SYNCB_RCV_SRC_SYNC_REG;

//    status = P716xCdcCalcDividers( &moduleResrc->p716xRegs, &moduleResrc->p716xGlobalParams.cdcParams, moduleResrc->p716xGlobalParams.brdClkFreq, TRXD_REF_CLK_FREQ );
//    if ( status != PTK716X_STATUS_OK )
//    {
//        RKLog( "Error deriving CDC parameters.  status = %d\n", status );
//        moduleResrc->exitCode = TRXD_EXIT_CODE_CDC_CALC;
//        return exitHandler( moduleResrc );
//    }
    
//    status = P716xCdcCalcDividers( &moduleResrc->p716xRegs, &moduleResrc->p716xGlobalParams.cdcParams, moduleResrc->p716xGlobalParams.clockBFreq, TRXD_REF_CLK_FREQ );
//    if ( status != PTK716X_STATUS_OK )
//    {
//        RKLog( "Error deriving CDC parameters.  status = %d\n", status );
//        moduleResrc->exitCode = TRXD_EXIT_CODE_CDC_CALC;
//        return exitHandler( moduleResrc );
//    }


//    unsigned int divDAC = P716xCdcDetermineClockDivider( &moduleResrc->p716xRegs, TRXD_DAC_CLK_FREQ, moduleResrc->p716xGlobalParams.brdClkFreq, 0 );
//    unsigned int divDDC = P716xCdcDetermineClockDivider( &moduleResrc->p716xRegs, TRXD_DDC_CLK_FREQ, moduleResrc->p716xGlobalParams.brdClkFreq, 0 );
//    RKLog( "divDAC = %lu   divDDC = %lu\n", divDAC, divDDC );
    
    RKLog( "numDAC = %d   numDDC = %d (DecMin = %d)\n",
          moduleResrc->p716xBrdResrc.numDAC, moduleResrc->p716xBrdResrc.numDDC, moduleResrc->p716xBrdResrc.DDCDecMin );
    
    RKLog( "Ext. Ref @ %s Hz\n",
          RKIntegerToCommaStyleString(moduleResrc->p716xGlobalParams.extRefClkFreq));
    
    RKLog( "Board @ %s Hz   Clock A @ %s Hz   Clock B @ %s Hz\n",
          RKIntegerToCommaStyleString(moduleResrc->p716xGlobalParams.brdClkFreq),
          RKIntegerToCommaStyleString(moduleResrc->p716xGlobalParams.clockAFreq),
          RKIntegerToCommaStyleString(moduleResrc->p716xGlobalParams.clockBFreq));

    // DAC frequency to the maximum for maximum fidelity
    //moduleResrc->p716xBrdResrc.dacDefaultFreq  = TRXD_DAC_CLK_FREQ * 0.5;                            // Maximum DAC clock 800 MHz
    //moduleResrc->p716xBrdResrc.adcDefaultFreq  = TRXD_ADC_CLK_FREQ;                                  // Maximum ADC clock 200 MHz
    
    RKLog( "DAC Default @ %s Hz\n", RKIntegerToCommaStyleString( moduleResrc->p716xBrdResrc.dacDefaultFreq ) );
    RKLog( "ADC Default @ %s Hz\n", RKIntegerToCommaStyleString( moduleResrc->p716xBrdResrc.adcDefaultFreq ) );

    // -------------------------------------------------- DAC / DUC parameters ---------------------------------------------------
    

    // DAC data control register
    moduleResrc->p716xDacParams.dataSource     = P716x_DAC_DATA_CTRL_DATA_SRC_DMA_RAM;
    moduleResrc->p716xDacParams.rateDivide     = 1;
    
    // DAC Gate / Trigger control register
    moduleResrc->p716xDacParams.triggerMode    = P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_TRIG;
    moduleResrc->p716xDacParams.gateTrigEnable = P716x_DAC_GATE_TRIG_CTRL_GATE_TRIG_ENABLE;

    // set DAC5688 parameters
    moduleResrc->dac5688Params.inselMode       = DAC5688_CONFIG1_INSELMODE_NORMAL;
    moduleResrc->dac5688Params.interpValue     = DAC5688_CONFIG1_INTERP_VALUE_4X;             // Interpolation factor, 200 Mbps x 4 --> 800 Msps DAC output
    moduleResrc->dac5688Params.diffClkEna      = DAC5688_CONFIG2_DIFFCLK_DISABLE;
    moduleResrc->dac5688Params.clk1InEna       = DAC5688_CONFIG2_CLK1_IN_DISABLE;             //
    moduleResrc->dac5688Params.clk1cInEna      = DAC5688_CONFIG2_CLK1C_IN_DISABLE;            //
    moduleResrc->dac5688Params.fir4Ena         = DAC5688_CONFIG2_FIR4_ENABLE;
    moduleResrc->dac5688Params.mixerEna        = DAC5688_CONFIG2_MIXER_ENABLE;                // Enable the DUC mixing
    moduleResrc->dac5688Params.ncoFrequency    = TRXD_IF_FREQ;                                // Set NCO Frequency to our IF (Hz)
    moduleResrc->dac5688Params.ncoSel          = DAC5688_CONFIG22_SYNC_SIF_SIG;               // Software sync for all functions
    moduleResrc->dac5688Params.ncoRegSel       = DAC5688_CONFIG22_SYNC_SIF_SIG;
    moduleResrc->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_SYNC_SIF_SIG;
    moduleResrc->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_SYNC_SIF_SIG;
    moduleResrc->dac5688Params.fifoSel         = DAC5688_CONFIG23_SYNC_SIF_SIG;
    moduleResrc->dac5688Params.pllMvalue       = DAC5688_CONFIG29_PLL_M_VALUE_8;
    moduleResrc->dac5688Params.pllNvalue       = DAC5688_CONFIG29_PLL_N_VALUE_2;
    moduleResrc->dac5688Params.pllGain         = 0x10;
    moduleResrc->dac5688Params.pllRange        = 0x01;
    moduleResrc->dac5688Params.dacACoarseGain  = 0xF0L;
    moduleResrc->dac5688Params.dacBCoarseGain  = 0xF0L;
    
    // -------------------------------------------------- ADC / DDC parameters --------------------------------------------------

    for ( i = 0; i < 3; i++ )
    {
        moduleResrc->p716xAdcParams[ i ].gateTrigEnable      = P716x_ADC_GATE_TRIG_CTRL_GATE_TRIG_IN_ENABLE;
        moduleResrc->p716xAdcParams[ i ].dataPackMode        = P716x_ADC_DATA_CTRL_PACK_MODE_IQ_DATA_PACK;
        moduleResrc->p716xAdcParams[ i ].rateDivide          = 1;
        moduleResrc->p716xAdcParams[ i ].dataSelect          = P716x_ADC_DATA_CTRL_USR_DATA_SEL_USER;          // set channel data select to the DDC
        moduleResrc->p716xAdcParams[ i ].userDataValidEnable = P716x_ADC_GATE_TRIG_CTRL_USER_DVAL_ENABLE;      // set channel data select to the DDC

        moduleResrc->p716xDdcParams[ i ].tuningFreq          = TRXD_IF_FREQ;
        moduleResrc->p716xDdcParams[ i ].coreSync            = P716x_DDC_CORE_CTRL_CORE_SYNC_ENABLE;
        moduleResrc->p716xDdcParams[ i ].accSync             = P716x_DDC_CH_CTRL1_ACC_SYNC_ENABLE;
        moduleResrc->p716xDdcParams[ i ].fmtrSync            = P716x_DDC_CH_CTRL2_FMTR_SYNC_ENABLE;
        moduleResrc->p716xDdcParams[ i ].ddcOut              = P716x_DDC_CH_CTRL2_DDC_OUT_ENABLE;
        
        moduleResrc->p716xDdcParams[ i ].iDataInputSel       = P716x_DDC_INP_MUX_CTRL_DDC_IDATA_SEL_ADC1 + i;
        moduleResrc->p716xDdcParams[ i ].qDataInputSel       = P716x_DDC_INP_MUX_CTRL_DDC_QDATA_SEL_ZERO;
        moduleResrc->p716xDdcParams[ i ].cmplxInput          = P716x_DDC_INP_MUX_CTRL_CMPLX_INP_DISABLE;

        status = PTKHLL_VerifyRamPath( 0, &moduleResrc->p716xRegs, &moduleResrc->p716xAdcParams[ i ] );
        if ( status == 0 )
        {
            RKLog( "INFO : No onboard RAM available for channel %d.\n", i );
        }

        unsigned actualDecimation = 0;
        
        ret = P716xCalcDdcStageDecimation( moduleResrc->ddcDecimation,
                                          &moduleResrc->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE1 ].decimation,
                                          &moduleResrc->p716xDdcParams[ i ].stage[ P716x_DDC_STAGE2 ].decimation,
                                          &actualDecimation,
                                          &moduleResrc->p716xDdcParams[ i ].firStage2,
                                          &moduleResrc->p716xBrdResrc );

        // If there was an error setting the decimation ratio
        if ( ret )
        {
            RKLog( "Actual decimation[ %d ] = %d\n", i, actualDecimation );
        }
        
        // enable FIR sync for both stages
        moduleResrc->p716xDdcParams[ i ].stage[P716x_DDC_STAGE1].firSync = P716x_DDC_CH_CTRL2_ST1_FIR_SYNC_ENABLE;
        moduleResrc->p716xDdcParams[ i ].stage[P716x_DDC_STAGE2].firSync = P716x_DDC_CH_CTRL2_ST2_FIR_SYNC_ENABLE;
    }
    
    
    // Apply the registers with desired program parameters: CDC, SBUS, ADC, DDC, DAC, etc.
    P716xInitGlobalRegs( &moduleResrc->p716xGlobalParams, &moduleResrc->p716xRegs );
    
    status = P716xInitDacRegs( &moduleResrc->p716xDacParams, &moduleResrc->p716xRegs, 0 );
    if ( status != PTK716X_STATUS_OK )
    {
        moduleResrc->exitCode = TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC;
        return exitHandler( moduleResrc );
    }
    
    // Apply the parameters
    const int dacChan = moduleResrc->dacChan;
    
    //DAC5688InitDac5688Regs( ( unsigned int * )( moduleResrc->p716xRegs.dacRegs[ dacChan ].serialAddr ), &moduleResrc->dac5688Params, TRXD_DAC_CLK_FREQ );
    DAC5688InitDac5688Regs( ( unsigned int * )( moduleResrc->p716xRegs.dacRegs[ dacChan ].serialAddr ), &moduleResrc->dac5688Params, TRXD_BRD_CLK_FREQ );
    DAC5688GenerateSifSync( ( unsigned int * )( moduleResrc->p716xRegs.dacRegs[ dacChan ].serialAddr ));

    
    
    for ( i = 0; i < 3; i++ ) {
        status = P716xInitAdcRegs( &moduleResrc->p716xAdcParams[ i ], &moduleResrc->p716xRegs, i );
        if ( status ) {
            RKLog( "Error applying ADC parameters for cahnnel %d.\n", i );
            moduleResrc->exitCode = TRXD_EXIT_CODE_RX_PARAMS;
            return exitHandler( moduleResrc );
        }
        P716xInitDdcRegs( &moduleResrc->p716xDdcParams[ i ], &moduleResrc->p716xDdcRegs, i, moduleResrc->p716xGlobalParams.brdClkFreq );
    
        status = PTKHLL_DdcLoadFilter( moduleResrc->moduleId, i, P716x_DDC_STAGE1, &moduleResrc->p716xDdcRegs, &moduleResrc->p716xDdcParams[ i ] );
        if ( status != PTK716X_STATUS_OK ) {
            moduleResrc->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE1;
            RKLog( "Error setting stage 1 DDC filter.\n" );
            return exitHandler( moduleResrc );
        }

        if ( moduleResrc->p716xDdcParams[ i ].firStage2 == P716x_DDC_CH_CTRL1_ST2_FIR_ENABLE ) {
            status = PTKHLL_DdcLoadFilter( moduleResrc->moduleId, i, P716x_DDC_STAGE2, &moduleResrc->p716xDdcRegs, &moduleResrc->p716xDdcParams[ i ] );
            if ( status != PTK716X_STATUS_OK ) {
                moduleResrc->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE2;
                RKLog( "Error setting stage 2 DDC filter.\n" );
                return exitHandler( moduleResrc );
            }
        }
    }
    
    // Create threads for each input channel
    // Create semaphore for exclusive access
    
    // Pulse the gate
    
    // Eventually, wait for all threads to finish
    // Use moduleResrc->active
    
    
    
    // Toggle sync to synchronize all DDC channels
    P716xPulseGenerate( moduleResrc->p716xRegs.syncAGenerate );

    RKLog( "DDC synchronized.\n" );
    
    loadWaveform( moduleResrc );
    

    
    
    RKLog( "DAC PLL M = %s  N = %s\n",
          moduleResrc->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_1 ? "1" :
          ( moduleResrc->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_2 ? "2" :
           ( moduleResrc->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_4 ? "4" :
            ( moduleResrc->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_8 ? "8" :
             ( moduleResrc->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_16 ? "16" :
              ( moduleResrc->dac5688Params.pllMvalue == DAC5688_CONFIG29_PLL_M_VALUE_32 ? "32" : "Invalid" ) ) ) ) ),
          moduleResrc->dac5688Params.pllNvalue == DAC5688_CONFIG29_PLL_N_VALUE_1 ? "1" :
          ( moduleResrc->dac5688Params.pllNvalue == DAC5688_CONFIG29_PLL_N_VALUE_2 ? "2" :
           ( moduleResrc->dac5688Params.pllNvalue == DAC5688_CONFIG29_PLL_N_VALUE_4 ? "4" :
            ( moduleResrc->dac5688Params.pllNvalue == DAC5688_CONFIG29_PLL_N_VALUE_8 ? "8" : "Invalid" ) ) )
          );

    

    // flush the CPU caches (see documentation of WDC_DMASyncCpu())
    PTK716X_DMASyncCpu( &moduleResrc->txDmaBuf );

    // Clear Trigger
    P716xSetDacGateTrigCtrlTrigClearState( moduleResrc->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_ASSERT );
    
    // for this example, select Gate mode
    P716xSetDacGateTrigCtrlTriggerMode( moduleResrc->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_GATE );
    //P716xSetDacGateTrigCtrlTriggerMode( moduleResrc->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_TRIG );
    
    // return trigger clear bit to Run mode
    P716xSetDacGateTrigCtrlTrigClearState( moduleResrc->p716xRegs.dacRegs[ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_DEASSERT );

    // Reset DMA controller & FIFO
    P716xSetDacDmaCtrlDmaResetState( moduleResrc->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RESET );
    
    // Release DMA controller & FIFO
    P716xSetDacDmaCtrlDmaResetState( moduleResrc->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RUN );

    // De-assert Gate B
    P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
    
    //RKLog( "Clear all DAC interrupt flags.\n" );
    
    // Clear all DAC flags
    P716xClearDacInterruptFlag( moduleResrc->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_ALL );
    
    // Reset & Release Out FIFO
    P716xDacFifoFlush( &moduleResrc->p716xRegs, dacChan );
    
    // Module DMA channel setup ------------------------------------
    
    /* Abort any existing transfers */
    P716xSetDacDmaCtrlDmaAdvanceState( moduleResrc->p716xRegs.dacRegs[ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_ADV_WAIT );
    
    /* Set up DMA descriptor */
    dacDmaCword.readReqSize        = P716x_DAC_DMA_CWORD_READ_REQ_SIZE_4096;
    
    dacDmaCword.readReqSizeMode    = P716x_DAC_DMA_CWORD_READ_REQ_SIZE_MODE_AUTO;
    
    dacDmaCword.nextLinkIndx       = 0;
    dacDmaCword.startMode          = P716x_DAC_DMA_CWORD_START_MODE_AUTO;
    dacDmaCword.linkEndIntr        = P716x_DAC_DMA_CWORD_LINK_END_INTR_ENABLE;
    dacDmaCword.chainEndIntr       = P716x_DAC_DMA_CWORD_CHAIN_END_INTR_DISABLE;
    dacDmaCword.chainEnd           = P716x_DAC_DMA_CWORD_END_OF_CHAIN_DISABLE;
    
    dacDmaDescriptor.linkCtrlWord  = P716xBuildDacDmaLListDescriptCword(&dacDmaCword);
    dacDmaDescriptor.xferLength    = ( unsigned int )moduleResrc->txBufSize << 2;
    dacDmaDescriptor.lswAddress    = ( unsigned int )moduleResrc->txDmaBuf.kernBuf;
    dacDmaDescriptor.mswAddress    = ( unsigned int )( ( ( unsigned long long )( moduleResrc->txDmaBuf.kernBuf ) ) >> 32 );
    
    // Program the DMA descriptor RAM
    P716xInitDacDmaLListDescriptor( &dacDmaDescriptor, &moduleResrc->p716xRegs, dacChan, 0 );
    
    unsigned int intrFlagPoll = P716x_PCIE_INTR_DAC_ACQ_MOD1 << dacChan;

    
    if ( INTERRUPT_ENABLED )
    {
        // Connect and Enable Interrupt
        //intrStat = PTK716X_intEnable( moduleResrc->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_LINK_END, &moduleResrc, dmaIntHandler );
        status = PTK716X_intEnable( moduleResrc->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_LINK_END, moduleResrc, ducDmaIntHandler );
        if ( status != PTK716X_STATUS_OK )
        {
            moduleResrc->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
            return exitHandler( moduleResrc );
        }
        
        RKLog( "Interrupt is enabled.\n" );
        
        // Create a DMA Complete semaphore for this DMA interrupt
        if ( ( PTKIFC_SemaphoreCreate( &ifcCurrent, dacChan ) ) < 0 )
        {
            moduleResrc->exitCode = TRXD_EXIT_CODE_SEMAPHORE_ALLOCATION;
            RKLog( "Error allocating semaphore.\n" );
            return exitHandler( moduleResrc );
        }
    }
    else
    {
        // This is the interrupt flag we are looking for
        intrFlagPoll = P716x_PCIE_INTR_DAC_ACQ_MOD1 << dacChan;
        
        RKLog( "Polling of flag 0x%x will be performed.\n", intrFlagPoll );
        
        // Before data is released, confirm that the flag is not set
        status = P716xReadPcieInterruptFlag( moduleResrc->p716xRegs.pcieInterruptFlag, intrFlagPoll );
        if ( status != 0 )
        {
            while ( TRUE )
                BaseboardDelayuS( 10 );
        }
        
        P716xSetDacInterruptEnable( moduleResrc->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_LINK_END );

    }

    // Start the DAC DMA - the DMA engine is armed, wait for trigger
    P716xDacDmaStart( &moduleResrc->p716xRegs, dacChan );
    


    

    
    
    

    pthread_t tid;

    ret = pthread_create( &tid, NULL, boardBusMonitor, ( void * )moduleResrc );
    if ( ret ) {
        RKLog( "Error setting up sync bus monitor.\n" );
    }
    
    
    
    
    

    // fire the gate --------------------------------------------------------------------

    P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE );

    /*

    RKLog( "Gate is generated.\n" );

    int loopCount = 1000;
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
    P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE);
    
    
    // main loop
    int loopCount = 1000;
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
        status = PTKIFC_SemaphoreWait( &ifcCurrent, dacChan, IFC_WAIT_STATE_MILSEC( loopCount * 5000 ) );
        
        if ( status != PTK716X_STATUS_OK )
        {
            // if we finished due to timeout, return error code
            moduleResrc->exitCode = 10;
            return exitHandler( moduleResrc );
        }
        else
        {
            P716xDacDmaAbort( &moduleResrc->p716xRegs, dacChan );
            
            RKLog( "Semaphore is received\n" );
            
            // Turn gate off
            P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
        }
    }
    else /* Polling */
    {
        while (loopCount--)
        {
            BaseboardDelayuS(10);
            
            // Flag should be set after data is released
            do
            {
                status = P716xReadPcieInterruptFlag( moduleResrc->p716xRegs.pcieInterruptFlag, intrFlagPoll );
            } while ( status != intrFlagPoll );
            
            // Mask the interrupt
            P716xMaskDacInterrupt( moduleResrc->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_LINK_END );
            
            // Clear upper level Flag
            P716xClearPcieInterruptFlag( moduleResrc->p716xRegs.pcieInterruptFlag, intrFlagPoll );
            
            // Clear End of Link Flag
            P716xClearDacInterruptFlag( moduleResrc->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_LINK_END );
            
            // Unmask the interrupt so the flags can be set again
            P716xUnmaskDacInterrupt( moduleResrc->p716xRegs.dacRegs[dacChan].interruptEnable, P716x_DAC_INTR_LINK_END );
            
        }  // end while()
        
        P716xDacDmaAbort( &moduleResrc->p716xRegs, dacChan );
        
        // Turn gate off after the desired loop count is reached
        P716xSetGateGenState( moduleResrc->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
    }
    
    
    // done
    return (exitHandler(&(moduleResrc)));
    
}
