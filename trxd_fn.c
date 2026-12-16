//
//  trxd_fn.h
//
//  This script uses another coding style so that it is obvious that it is different than the interface
//  between the Pentek API and the other components.
//
//  Created by Boon Leng Cheong on 11/4/15.
//
//

#include "trxd_fn.h"

// include the functions copied from the example code show_info.c
#include "devinfo.h"

// include Pentek High-Level Library routines
#include "ptkhll.c"

#define SEMAPHORE_NAME "rk-trx"

void startPulseMonitor ( MODULE_RESRC *MOD );
void stopPulseMonitor ( MODULE_RESRC *MOD );
void startBoardMonitor ( MODULE_RESRC *MOD );
void stopBoardMonitor ( MODULE_RESRC *MOD );

// ----------------------------------------------------------------------------------------------------
#pragma mark - Local Functions

static double powerPretty ( double x, double normal )
{
    if ( x < normal - 50.0 )
    {
        return -INFINITY;
    }
    return x;
}

static int powerToEnum ( double x, double normal )
{
    if ( x < normal - 12.0 || !isfinite ( x ) )
    {
        return RKStatusEnumOff;
    }
    else if ( x < normal - 6.0 )
    {
        return RKStatusEnumStandby;
    }
    return RKStatusEnumNormal;
}

static int healthToEnum ( double x, double lowLevel, double warningLevel, double criticalLevel )
{
    if (x < lowLevel)
    {
        return RKStatusEnumStandby;
    }
    else if (x < warningLevel)
    {
        return RKStatusEnumNormal;
    }
    else if (x < criticalLevel)
    {
        return RKStatusEnumCritical;
    }
    else if (isfinite(x))
    {
        return RKStatusEnumBeyondCritical;
    }
    return RKStatusEnumNotWired;
}

static int healthToEnumWithCritical ( double x, double criticallyLow, double tooLow, double normalLow, double normalHigh, double tooHigh, double criticallyHigh )
{
    if ( x <= criticallyLow )
    {
        return RKStatusEnumCritical;
    }
    else if ( x <= tooLow)
    {
        return RKStatusEnumStandby;
    }
    else if ( x <= normalLow )
    {
        return RKStatusEnumStandby;
    }
    else if ( x > normalLow && x <= normalHigh)
    {
        return RKStatusEnumNormal;
    }
    else if ( x > normalHigh )
    {
        return RKStatusEnumStandby;
    }
    else if ( x > tooHigh )
    {
        return RKStatusEnumStandby;
    }
    else if ( x > criticallyHigh )
    {
        return RKStatusEnumCritical;
    }
    return RKStatusEnumInvalid;
}

static int checkGateCount ( MODULE_RESRC *MOD )
{
    if ( MOD->rxGateCount > MOD->p716xGlobalParams.clockAFreq / MOD->systemPreferences->ddcDecimation * MOD->prt_1 )
    {
        RKLog ( "%s ERROR. Receive length cannot be longer than the PRT.\n", MOD->name );
        return 1;
    }
    return 0;
}

static void restartModule ( void *input )
{
    MODULE_RESRC *MOD = ( MODULE_RESRC * ) input;
    usleep ( 100000 );
    stopModule ( MOD );
    startModule ( MOD );
}

static void waitForReceiveSamples ( MODULE_RESRC *MOD, const int count )
{
    int j = 0;
    int k = 0;
    while ( ( j == 0 || MOD->rxTic [ 0 ] [ j ]  <= count / INTR_GROUP || MOD->rxTic [ 1 ] [ j ] <= count / INTR_GROUP ) && k++ < 30 )
    {
        j = RKPreviousModuloS ( MIN ( MOD->dmaIndices [ 0 ], MOD->dmaIndices [ 1 ] ), NUM_RX_DMA_BUFS );
        usleep ( 100000 );
    }

    j = RKPreviousModuloS ( MIN ( MOD->dmaIndices [ 0 ], MOD->dmaIndices [ 1 ] ), NUM_RX_DMA_BUFS );
    if ( MOD->rxTic [ 0 ] [ j ] == 0 || MOD->rxTic [ 1 ] [ j ] == 0 )
    {
        RKLog ( "%s rxTic = {%s, %s} (x%d) (j = %d, k = %d)\n",
               MOD->name, RKIntegerToCommaStyleString ( MOD->rxTic [ 0 ] [ j ] ), RKIntegerToCommaStyleString ( MOD->rxTic [ 1 ] [ j ] ), INTR_GROUP, j, k );
        RKLog ( "%s Error. Transmit-receive chain does not behave correctly.\n", MOD->name );
        // Option 1: Send a message to client for shutdown or something
        // Option 2: Send a delayed shutdown and have pedzy / talia wake me up later.
    }
    else
    {
        RKLog( "%s Checked. rxTic = {%s, %s} (x %d) (j = %d, k = %d)\n",
              MOD->name, RKIntegerToCommaStyleString ( MOD->rxTic [ 0 ] [ j ] ), RKIntegerToCommaStyleString ( MOD->rxTic [ 1 ] [ j ] ), INTR_GROUP, j, k );
        RKMeasureNoise ( MOD->radar );
    }
}

// ----------------------------------------------------------------------------------------------------
#pragma mark - Interrupt Handlers

static void dacDmaIntHandler ( PVOID hDev, LONG dacChan, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    // Confirm this is a wanted interrupt
    if ( ( intResult->intFlag & P716x_DAC_INTR_TRIG_CMPLT ) == 0 )
    {
        fprintf ( stderr, "Unwanted DAC interrupt 0x%lx.\n", intResult->intFlag );
        return;
    }
    MODULE_RESRC * MOD = ( MODULE_RESRC * ) userData;

    MOD->txTic = intResult->intCounter;
}


static void adcDmaIntHandler ( PVOID hDev, LONG adcChan, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    // Confirm this is a wanted interrupt
    if ( ( intResult->intFlag & P716x_ADC_INTR_LINK_END ) == 0 )
    {
        fprintf ( stderr, "Unwanted ADC interrupt 0x%lx.\n", intResult->intFlag );
        return;
    }
    MODULE_RESRC *MOD = ( MODULE_RESRC * ) userData;

    pthread_mutex_lock ( &MOD->rxMutex [ adcChan ] );

    unsigned int k = MOD->dmaIndices [ adcChan ];

    MOD->rxLost [ adcChan ] = intResult->intLost;

    // Flush the data in the FIFOs between PCI and memory
    PTK716X_DMASyncIo ( &MOD->rxDmaBuf[ adcChan ] [ k ] );
    PTK716X_DMASyncIo ( &MOD->mdDmaBuf[ adcChan ] [ k ] );
    BaseboardDelayuS ( 50 );

    for ( int j = 0 ; j < INTR_GROUP ; j++ )
    {
        MOD->rxTic [ adcChan ] [ k ] = intResult->intCounter;

        // Post semaphore for dataCollector()
        if ( adcChan == 0 )
        {
            sem_post ( MOD->semRx );
        }

        // Update DMA index for the next iteration
        k = RKNextModuloS ( k, NUM_RX_DMA_BUFS );

        int wait = 0;
        while ( MOD->wrDmaBuf [ adcChan ] [ k ] == false && MOD->state & ModuleStateActive )
        {
            usleep( 1000 );
            if ( wait++ > 2 * NUM_RX_DMA_BUFS )
            {
                RKLog ( "%s Burst RX.  w = %d  count = %d\n", MOD->name, wait, MOD->rxBurstCount );
                MOD->rxBurstCount++;
                break;
            }
        }
        MOD->wrDmaBuf [ adcChan ] [ k ] = false;
    }

    MOD->dmaIndices [ adcChan ] = k;

    pthread_mutex_unlock ( &MOD->rxMutex [ adcChan ] );

    P716xAdcDmaStart( &MOD->p716xRegs, ( unsigned int ) ( P716x_ADC1 + adcChan ) );
}

static void dacFiFoEmptyHandler ( PVOID hDev, LONG dacChan, PVOID userData, PTK716X_INT_RESULT *intResult )
{
    fprintf ( stderr, "DAC FIFO empty %d\n", ( int ) intResult->intCounter );
}

// -------------------------------------------------------------------------------------------------
#pragma mark - Threads

void *dataCollector ( void *input )
{
    int i, k;
    int status;

    MODULE_RESRC *MOD = ( MODULE_RESRC * ) input;

    RKRadar *radar = MOD->radar;
    RKPulse *pulse;

    RKInt16C *xh;
    RKInt16C *xv;
    RKInt16C *rxh;
    RKInt16C *rxv;

    bool even = true;

    int rxErrorCount = 0;

    P716x_META_DATA *metaData;

    unsigned int expectedTriggerNumber = 1;
    unsigned int dmaIndexFromMetaData = 0;
    unsigned int dmaIndex = 0;

#if defined(_GNU_SOURCE)

    // Set my CPU core
    cpu_set_t cpuset;
    CPU_ZERO ( &cpuset );
    CPU_SET ( 18, &cpuset );
    sched_setaffinity ( 0, sizeof ( cpuset ), &cpuset );
    pthread_setaffinity_np ( me->tid, sizeof( cpu_set_t ), &cpuset );

#endif

    // Reset some counters
    for ( i = 0; i < NUM_RX; i++ )
    {
        MOD->rxLost [ i ] = 0;
    }
    MOD->rxUnderrunCount = 0;
    MOD->rxOverrunCount = 0;
    MOD->rxBurstCount = 0;
    MOD->sampleCounter = 0;
    MOD->triggerCounter = 0;
    MOD->triggerCounterOffset = 0;
    MOD->tic = 0;

    // Initialize the conditions of triggerNumber. See below about triggerNumber.
    for ( k = 0; k < NUM_RX; k++ )
    {
        for ( i = 0; i < NUM_RX_DMA_BUFS; i++ )
        {
            metaData = ( P716x_META_DATA * ) MOD->mdDmaBuf [ k ] [ i ].usrBuf;
            metaData->triggerNumber = i + 65280;
            MOD->wrDmaBuf [ k ] [ i ] = true;
        }
    }

    // Set ready flag so that startModule() knows it
    pthread_mutex_lock ( &MOD->mutex );
    MOD->state |= ModuleStateDataCollectorReady;
    pthread_mutex_unlock ( &MOD->mutex );

    RKLog ( "%s <DataCollector> Started.   triggerCounter = %d   state = 0x%x", MOD->name , MOD->triggerCounter, MOD->state );

    const int stride = 1;
    //int gateCount = MIN ( RKGetPulseCapacity ( radar ), ( MOD->rxGateCount - 230 ) / stride );
    int gateCount = MIN ( RKGetPulseCapacity ( radar ), MOD->rxGateCount / stride );
    float gateSize = 0.5f * 3.0e8f / ( MOD->p716xGlobalParams.clockBFreq / MOD->systemPreferences->ddcDecimation ) *  ( float ) stride;

    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( "%s <DataCollector> gateSize = %.2f m   gateCount = %s   state = 0x%02x\n",
               MOD->name, gateSize, RKIntegerToCommaStyleString ( gateCount), MOD->state );
    }

    // Getting busy
    while ( MOD->state & ModuleStateActive )
    {
        // Wait until an interrupt has been generated and received by adcDmaIntHandler(); or a sem_post() by stopModule()
        status = sem_wait( MOD->semRx );
        if ( status != 0 )
        {
            if ( rxErrorCount++ < 3 )
            {
                RKLog ( "%s Error in sem_wait()\n", MOD->name );
            }
            else if ( rxErrorCount == 3 )
            {
                RKLog ( "%s Last message repeated 3 times.\n", MOD->name );
                break;
            }
        }

        if ( ! ( MOD->state & ModuleStateActive ) )
        {
            break;
        }

        // Grab the meta data
        metaData = ( P716x_META_DATA * ) MOD->mdDmaBuf [ 0 ] [ dmaIndex ].usrBuf;

        // Meta data contains DMA index; divide by 2 since we are doing flip-flop between RX samples and metadata
        dmaIndexFromMetaData = P716xGetMetaDataParam ( metaData, P716x_META_DATA_LINK_NUM ) / 2;
        if ( dmaIndex != dmaIndexFromMetaData )
        {
            fprintf( stderr, "Inconsitency dmaIndex = %d != %d = metaData->dmaIndex\n", dmaIndex, dmaIndexFromMetaData );
        }

        // Fill in the header data for RadarKit
        pulse = RKGetVacantPulse ( radar );
        pulse->header.gateCount = gateCount;
        pulse->header.gateSizeMeters = gateSize;

        //
        // Update 2/27/2017 - The first part of this routine does not seem to get executed anymore with P716x_ADC_DMA_CWORD_START_MODE_MANUAL
        //
        // metaData->triggerNumber is actually a uint16_t counter in the gate array.
        // Since there are 256 link descriptors, the difference on the same spot should always be 256
        // The expected trigger number can be derived.
        // If it is metaData->triggerNumber is less than expectedTriggerNumber, there are a few possibilities:
        // (1) The triggerCounter is 256 smaller than expectedTriggerCounter, the meta data has not been transferred.
        // (2) The triggerCounter is 65280 larger than expectedTriggerCounter. This is actually 256 smaller in 16-bit field;
        //     This happens when expectedTriggerCounter is in [0 - 255] but old triggerCounter is in [65280 - 65535] (last 256 values)
        // (3) Differences other than (1) and (2) would be considerred overrun
        //
        if ( metaData->triggerNumber != expectedTriggerNumber )
        {
            int diff = ( int ) expectedTriggerNumber - ( int ) metaData->triggerNumber;
            if ( diff == 256 || diff == -65280 )
            {
                MOD->rxUnderrunCount++;
                if ( MOD->systemPreferences->verbose )
                {
                    RKLog( "%s Pre-mature interrupt: %d - %d = %d [%d]  (%lu %lu)\n",
                          MOD->name, expectedTriggerNumber, metaData->triggerNumber, diff, dmaIndex, MOD->rxLost [ 0 ], MOD->rxLost [ 1 ] );
                }
                i = 0;
                while ( metaData->triggerNumber != expectedTriggerNumber && MOD->state & ModuleStateActive && i < 10 )
                {
                    BaseboardDelayuS( 50 );
                    diff = ( int ) expectedTriggerNumber - ( int ) metaData->triggerNumber;
                    if ( MOD->systemPreferences->verbose )
                    {
                        RKLog ( "%s        +---- %2d ---: %d - %d = %d  MOD->state = %d\n",
                               MOD->name, i, expectedTriggerNumber, metaData->triggerNumber, diff, MOD->state );
                    }
                    i++;
                }
                if ( ! ( MOD->state & ModuleStateActive) )
                {
                    continue;
                }
            }
            else
            {
                MOD->rxOverrunCount += diff;
                if ( MOD->systemPreferences->verbose > 1 )
                {
                    RKLog ( "%s Exception.   Trig %04Xh - %04Xh = %d -> %d [D%02X]   wr = %d\n",
                           MOD->name, expectedTriggerNumber, metaData->triggerNumber, diff, MOD->rxOverrunCount, MOD->wrDmaBuf [ 0 ] [ dmaIndex ] );
                }
                expectedTriggerNumber = metaData->triggerNumber;
                //MOD->tic += 128 * ( MOD->prt_1 + MOD->prt_2 ) * 1000000;
                //MOD->triggerCounter = MOD->triggerCounterOffset + RKPreviousModuloS( metaData->triggerNumber, 65536 );
            }
        }

        pulse->header.n = MOD->triggerCounter;       // This is 0 for the very first time, != metaData->triggerNumber = 1
        pulse->header.i = MOD->sampleCounter;        // Another sample counter, should be the same as MOD->triggerCounter if everything works
        pulse->header.t = MOD->tic;                  // Time keeper as a function of PRT

        // Fill in the samples for RadarKit
        xh = RKGetInt16CDataFromPulse ( pulse, 0 );
        xv = RKGetInt16CDataFromPulse ( pulse, 1 );
        rxh = MOD->rxDmaBuf [ 0 ] [ dmaIndex ].usrBuf;
        rxv = MOD->rxDmaBuf [ 1 ] [ dmaIndex ].usrBuf;
        if ( stride > 1 )
        {
            for ( k = 0; k < gateCount; k++ )
            {
                *xh++ = *rxh;
                *xv++ = *rxv;
                rxh += stride;
                rxv += stride;
            }
        }
        else
        {
            memcpy ( xh, rxh, MOD->rxGateCount * sizeof ( RKInt16C ) );
            memcpy ( xv, rxv, MOD->rxGateCount * sizeof ( RKInt16C ) );
        }
        RKSetPulseHasData ( radar, pulse );

        if ( even )
        {
            even = false;
            MOD->tic += MOD->prt_1 * 1000000;
        }
        else
        {
            even = true;
            MOD->tic += MOD->prt_2 * 1000000;
        }

        // Prepare for the next round
        for ( k = 0; k < NUM_RX; k++ )
        {
            PTK716X_DMASyncCpu ( &MOD->rxDmaBuf [ k ] [ dmaIndex ] );
            PTK716X_DMASyncCpu ( &MOD->mdDmaBuf [ k ] [ dmaIndex ] );
            MOD->wrDmaBuf [ k ] [ dmaIndex ] = true;
        }
        MOD->sampleCounter++;
        MOD->triggerCounter = MOD->triggerCounterOffset + metaData->triggerNumber;
        expectedTriggerNumber = RKNextModuloS(expectedTriggerNumber, 65536);
        dmaIndex = RKNextModuloS ( dmaIndex, NUM_RX_DMA_BUFS );
        if ( expectedTriggerNumber == 0 )
        {
            MOD->triggerCounterOffset += 65536;
        }
    } // while ( MOD->state & ModuleStateWantInitialization ) ...

    // Unset the flag
    pthread_mutex_lock ( &MOD->mutex );
    MOD->state &= ~ModuleStateDataCollectorReady;
    pthread_mutex_unlock ( &MOD->mutex );

    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( "%s <DataCollector> Stopping ...\n", MOD->name );
    }

    return NULL;
}

// -------------------------------------------------------------------------------------------------

#define PRF_MEASURE_STRIDE 10

void *boardMonitor ( void *input )
{
    int i, j, k, k0, n, p, p0, N;
    int status;

    MODULE_RESRC *MOD = ( MODULE_RESRC * )input;

    RKRadar *radar = MOD->radar;

    RKHealth *health;

    bool refClock;
    unsigned int pllLock;

    // Set ready flag so that startModule() knows it
    pthread_mutex_lock ( &MOD->mutex );
    MOD->state |= ModuleStateBoardMonitorReady;
    pthread_mutex_unlock ( &MOD->mutex );

    i = 0;
    while ( ++i < 100 && MOD->tic < 1000000 && MOD->state & ModuleStateBoardMonitorActive )
    {
        usleep ( 10000 );
    }
    if ( i >= 100 )
    {
        RKLog( "%s <BoardMonitor> Gave up waiting for sampleCounter.   tic = %lld\n", MOD->name, MOD->tic );
    }

    RKLog( "%s <BoardMonitor> Started.\n", MOD->name );

    int lowPowerCount = 0;
    int lostReceiveCount = 0;

    int lag [ 3 ];
    unsigned long probeCount = 0;

    RKPulse *pulse;
    RKInt16C *u;
    RKComplex *w;
    RKComplex x, c;

    RKFloat rho;
    RKFloat normW;
    RKFloat normX;
    RKFloat rhoMax = 0.0f;
    int rhoIdx = -1;

    float pow;
    float powMax [ 2 ];
    float powMin [ 2 ];
    float powAvg [ 2 ];
    int idxMax [ 2 ];

    struct timeval t0, t;
    double dt = 0.2;
    double expectedPRF = 0.0;

    unsigned long rxTic [ PRF_MEASURE_STRIDE ];
    int rxTicIdx = 0;

    // Correction factors measured on March, 2017 to get true power measurements to the ADC.
    // const float powCor [ 2 ] = { -80.9f, -80.3f };

    // Opted to use the design value ~80.0
    // const float powCor = -80.0f; // This is the value from ADU to normalized unit
    const float *expectedTXPowerdBm = MOD->systemPreferences->expectedTXPowerdBm;

    while ( MOD->state & ModuleStateBoardMonitorActive )
    {
        gettimeofday( &t0, NULL );

        status = P716xGetClkCtrlStatCdcStatus ( MOD->p716xRegs.clockControlStatus, P716x_CDC_CLKB, P716x_CDC_CLK_STAT_DETECT );
        if ( status != P716x_CLK_CTRL_STAT_CDC_CLKB_DETECTED )
        {
            RKLog ( "%s Ref clock not detected.", MOD->name );
            refClock = false;
        }
        else
        {
            refClock = true;
        }

        status = P716xGetDacInterruptStatus ( MOD->p716xRegs.dacRegs [ 0 ].interruptStatus, P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT );
        if ( status == P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT )
        {
            RKLog ( "%s Warning. DAC clock not detected.", MOD->name );
        }

        if ( ( MOD->p716xGlobalParams.sbusParams.clockSelect & P716x_SBUS_CTRL1_CLK_SEL_MASK ) == P716x_SBUS_CTRL1_CLK_SEL_VCXO_EXT_CLK_REF )
        {
            P716x_REG_READ ( MOD->p716xRegs.clockControlStatus, status );
            if ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) == 0 || ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) == 0 )
            {
                RKLog ( "%s Warning. CDC Clocks not locked.  status = %x", MOD->name, status );
            }
        }

        // Bit 7 (MSG) of the first register STATUS0 of DAC5688 is PLL_lock (pg 15 of DAC5688 manual)
        if ( ( MOD->dac5688Params.pllEna & DAC5688_CONFIG26_PLL_ENA_MASK ) == DAC5688_CONFIG26_PLL_ENABLE )
        {
            pllLock = DAC5688_REG_READ ( ( unsigned int * ) MOD->p716xRegs.dacRegs [ 0 ].serialAddr, 0 ) & 0x80;
            if ( ! pllLock )
            {
                RKLog ( "%s Warning. PLL on DAC5688 is not locked.", MOD->name );
            }
        }

        P716xReadSysMonValues ( &MOD->sysMonValues, &MOD->p716xRegs );

        // Derive cross-correlation to the waveform
        // Assume 0 mean here
        // The pulse index to inspect
        // k = the pulse index to inspect
        // p = the waveform index to evaluate against
        //
        k0 = RKPreviousNModuloS ( radar->pulseIndex, radar->pulseEngine->filterGroupCount + 2, radar->desc.pulseBufferDepth );
        pulse = RKGetPulseFromBuffer( radar->pulses, k0 );                                   // The first pulse to inspect
        p0 = pulse->header.i % radar->pulseEngine->filterGroupCount;                         // Current designated filter to use

        rhoMax = 0.0f;
        rhoIdx = -1;

        for ( n = 0; n < radar->pulseEngine->filterGroupCount; n++ )
        {
            k = k0;                                                                          // Always restore to pulse index to inspect
            p = p0;                                                                          // Filter index to use
            c.i = 0.0f;
            c.q = 0.0f;
            normX = 0.0f;
            normW = 0.0f;
            int m = 0;
            for ( j = 0; j < radar->pulseEngine->filterGroupCount; j++ )
            {
                pulse = RKGetPulseFromBuffer( radar->pulses, k );                            // The pulse to inspect
                u = RKGetInt16CDataFromPulse( pulse, 0 );                                    // Only look at H channel, V is the same.
                w = radar->pulseEngine->filters [ p ] [ 0 ];                                 // Only use filter 0 of each group, no demultiplexing here.
                for ( i = 0; i < radar->pulseEngine->filterAnchors [ p ] [ 0 ].length; i++ )
                {
                    x.i = ( RKFloat ) u->i;
                    x.q = ( RKFloat ) u->q;
                    // Conjugate the filter coefficient, if UDC is used
                    if ( MOD->systemPreferences->useDigitalUpConverter )
                    {
                        c.i += ( x.i * w->i - x.q * w->q );
                        c.q += ( x.i * w->q + x.q * w->i );
                    }
                    else
                    {
                        c.i += ( x.i * w->i + x.q * w->q );
                        c.q += ( x.i * w->q - x.q * w->i );
                    }
                    normX += ( x.i * x.i + x.q * x.q );
                    normW += ( w->i * w->i + w->q * w->q );
                    #ifdef DEBUG_LEAP_EVAL
                    if (j < 2) {
                        printf("%2d %2d %2d / %2d %2d  x = %d %d -> %.2f %.2fi  w = %.2f %.2fi  c = %.2f  %d\n",
                               n, j, i, k, p,
                               u->i, u->q,
                               x.i, x.q, w->i, w->q, sqrtf(c.i*c.i + c.q*c.q) / (RKFloat)(m + 1), m);
                    }
                    #endif
                    m++;
                    u++;
                    w++;
                }
                k = RKNextModuloS ( k, radar->desc.pulseBufferDepth );
                p = RKNextModuloS ( p, radar->pulseEngine->filterGroupCount );
            }
            if ( normW - ( RKFloat ) radar->pulseEngine->filterGroupCount > 1.0e-2 )
            {
                RKLog ( "WARNING. The filter has a noise gain %.2f >> 1.0\n", normW / ( RKFloat ) radar->pulseEngine->filterGroupCount );
            }
            rho = sqrtf ( ( c.i * c.i + c.q * c.q ) / ( normW * normX ) );
            if ( rhoMax < rho )
            {
                rhoMax = rho;
                rhoIdx = n;
            }
            p0 = RKNextModuloS( p0, radar->pulseEngine->filterGroupCount );
        }

        // If there is transmit waveform, say even at amplitude 1000 for one sample, normX ~ 1.0e6
        //RKLog ( "%s normX = %.2f   %d  %d\n", MOD->name, normX, normX > 1.0e6 * radar->pulseEngine->filterGroupCount, rhoIdx );
        if ( normX > 1.0e6 * radar->pulseEngine->filterGroupCount && rhoIdx > 0 )
        {
            MOD->triggerCounterOffset += rhoIdx;
            MOD->sampleCounter += rhoIdx;
            RKLog ( "%s Leap pulse detected.\n", MOD->name );
        }

        // The pulse index to inspect
        k = RKPreviousNModuloS ( radar->pulseIndex, MOD->txDmaCount + 1, radar->desc.pulseBufferDepth );

        N = 0;
        for ( p = 0; p < 2; p++ )
        {
            powMax [ p ] = 0.0f;
            powMin [ p ] = LONG_MAX;
            powAvg [ p ] = 0.0f;
            idxMax [ p ] = -1;
        }
        for ( j = 0; j < MOD->txDmaCount; j++ )                  // Go through all waveforms: txDmaCount = waveform count
        {
            pulse = RKGetPulseFromBuffer ( radar->pulses, k );   // Current pulse of interest at index k
            for ( p = 0; p < 2; p++ )                            // H & V polarizations
            {
                u = RKGetInt16CDataFromPulse( pulse, p );        // Current polarization of interest at index p
                u += (MAX(0, MOD->rxTxGateCount / 2 - 1));       // Jump to N gates to be at the middle of a pulse
                for ( i = 0; i < 3; i++ )
                {
                    pow = u->i * u->i + u->q * u->q;
                    if ( powMax [ p ] < pow )
                    {
                        powMax [ p ] = pow;
                        idxMax [ p ] = i;
                    }
                    else if ( powMin [ p ] > pow )
                    {
                        powMin [ p ] = pow;

                    }
                    powAvg [ p ] += pow;
                    u++;
                    N++;
                }
            }
            k = RKNextModuloS ( k, radar->desc.pulseBufferDepth );
        }

        for ( p = 0; p < 2; p++ )
        {
            powMax [ p ] = 10.0f * log10f ( powMax [ p ] ) + MOD->systemPreferences->IFtoRFPowerOffsetdBm [ p ] - 80.0f;
            powMin [ p ] = 10.0f * log10f ( powMin [ p ] ) + MOD->systemPreferences->IFtoRFPowerOffsetdBm [ p ] - 80.0f;
            powAvg [ p ] = 10.0f * log10f ( powAvg [ p ] / N ) + MOD->systemPreferences->IFtoRFPowerOffsetdBm [ p ] - 80.0f;
        }

        // PRF from received pulses from channel 0
        j =  RKPreviousModuloS( MOD->dmaIndices [ 0 ], NUM_RX_DMA_BUFS );

        if ( MOD->expectPulses && MOD->tic >= 1000000 * PRF_MEASURE_STRIDE * dt )
        {
            MOD->measuredPRF = ( double ) ( MOD->rxTic [ 0 ][ j ] - rxTic [ rxTicIdx ] ) * INTR_GROUP / ( PRF_MEASURE_STRIDE * dt );
            expectedPRF = 1.0 / MOD->prt_1;
        }
        else
        {
            MOD->measuredPRF = 0.0;
            expectedPRF = 0.0;
        }
        rxTic [ rxTicIdx ] = MOD->rxTic [ 0 ][ j ];
        rxTicIdx = RKNextModuloS ( rxTicIdx, PRF_MEASURE_STRIDE );
        lag[ 0 ] = ( int ) ( MOD->rxTic [ 0 ][ j ] - MOD->sampleCounter );
        lag[ 1 ] = ( int ) ( MOD->rxTic [ 1 ][ j ] - MOD->sampleCounter );
        lag[ 2 ] = ( int ) ( MOD->txTic - MOD->sampleCounter );

        // Get vacant health node from RadarKit
        health = RKGetVacantHealth ( radar, RKHealthNodeTransceiver );
        sprintf ( health->string,
                 "{"
                 "\"10-MHz Clock\":{\"Value\":%s,\"Enum\":%d}, "
                 "\"DAC PLL\":{\"Value\":%s,\"Enum\":%d}, "
                 "\"FPGA Temp\":{\"Value\":\"%.1fdegC\",\"Enum\":%d}, "
                 "\"Core Volt\":{\"Value\":\"%.2f V\",\"Enum\":%d}, "
                 "\"Aux Volt\":{\"Value\":\"%.3f V\",\"Enum\":%d}, "
                 "\"XMC Volt\":{\"Value\":\"%.3f V\",\"Enum\":%d}, "
                 "\"XMC 3p3\":{\"Value\":\"%.3f V\",\"Enum\":%d}, "
                 "\"Transmit H\":{\"Value\":\"%.1f dBm\",\"Enum\":%d,\"Max\":\"%.1f dBm\",\"Min\":\"%.1f dBm\",\"Avg\":\"%.1f dBm\"}, "
                 "\"Transmit V\":{\"Value\":\"%.1f dBm\",\"Enum\":%d,\"Max\":\"%.1f dBm\",\"Min\":\"%.1f dBm\",\"Avg\":\"%.1f dBm\"}, "
                 "\"DAC QI\":{\"Value\":\"%.3f\",\"Enum\":%d}, "
                 "\"Waveform\":{\"Value\":\"%s\",\"Enum\":0}, "
                 "\"UnderOver\":[%u,%u], "
                 "\"Lags\":[%d,%d,%d], "
                 "\"Probe\":%lu}",
                 refClock ? "true" : "false", refClock ? RKStatusEnumNormal : RKStatusEnumFault,
                 pllLock ? "true" : "false", pllLock ? RKStatusEnumNormal : RKStatusEnumFault,
                 MOD->sysMonValues.internTemp, healthToEnumWithCritical( MOD->sysMonValues.internTemp, -40.0, -20.0, 0.0, 80.0, P716x_SYS_MON_TEMP_ALARM_LO_THRESHOLD, P716x_SYS_MON_TEMP_ALARM_HI_THRESHOLD ),
                 MOD->sysMonValues.coreVolts, healthToEnum ( MOD->sysMonValues.coreVolts, P716x_SYS_MON_CORE_VOLTS_LO_THRESHOLD, 1.025 , P716x_SYS_MON_CORE_VOLTS_HI_THRESHOLD ),
                 MOD->sysMonValues.auxVolts, healthToEnum ( MOD->sysMonValues.auxVolts, P716x_SYS_MON_AUX_VOLTS_LO_THRESHOLD, 2.55, P716x_SYS_MON_AUX_VOLTS_HI_THRESHOLD ),
                 MOD->sysMonValues.xmcVolts, healthToEnumWithCritical ( MOD->sysMonValues.xmcVolts, 9.5, 10.0, 10.5, 13.2, 13.8, 14.4 ),
                 MOD->sysMonValues.xmcV3p3, healthToEnum ( MOD->sysMonValues.xmcV3p3, P716x_SYS_MON_XMC_3p3V_LO_THRESHOLD, 3.35, P716x_SYS_MON_XMC_3p3V_HI_THRESHOLD ),
                 powerPretty ( powAvg [ 0 ], expectedTXPowerdBm [ 0 ] ), powerToEnum ( powAvg [ 0 ], expectedTXPowerdBm [ 0 ] ), powMax [ 0 ], powMin [ 0 ], powAvg [ 0 ],
                 powerPretty ( powAvg [ 1 ], expectedTXPowerdBm [ 1 ] ), powerToEnum ( powAvg [ 1 ], expectedTXPowerdBm [ 1 ] ), powMax [ 1 ], powMin [ 1 ], powAvg [ 1 ],
                 rhoMax, rhoMax > 0.6f ? RKStatusEnumNormal : RKStatusEnumOutOfRange,
                 MOD->radar->waveform->name,
                 MOD->rxUnderrunCount, MOD->rxOverrunCount,
                 lag [ 0 ], lag [ 1 ], lag [ 2 ],
                 probeCount++ );
        RKSetHealthReady ( radar, health );

        if ( probeCount % 300 == 0 )
        {
            RKLog ( "%s %s", MOD->name, RKVariableInString ( "DAC QI", &rhoMax, RKValueTypeFloat ) );
        }

        if ( MOD->systemPreferences->verbose > 1 && MOD->triggerCounter > 10000 && powMin [ 0 ] < -30.0 )
        {
            RKLog ( "%s Lost power to %.2f dBm   count = %d  (probeCount = %d).\n", MOD->name,  powMin[ 1 ], lowPowerCount++, probeCount );
        }
        else
        {
            lowPowerCount = 0;
        }

        // Sleep for a second, do it this way allows a responsive exit
        t = t0;
        while ( RKTimevalDiff( t, t0 ) < dt && MOD->state & ModuleStateBoardMonitorActive )
        {
            usleep ( 50000 );
            gettimeofday( &t, NULL );
        }
    }

    // Unset the flag
    pthread_mutex_lock ( &MOD->mutex );
    MOD->state &= ~ModuleStateBoardMonitorReady;
    pthread_mutex_unlock ( &MOD->mutex );

    return ( void * ) NULL;
}

#define RX_BURST_EVAL_DEPTH  10

void *pulseMonitor ( void *input )
{
    MODULE_RESRC *MOD = ( MODULE_RESRC * ) input;

    RKLog( "%s <PulseMonitor> Started.\n", MOD->name );

    int k;
    int lostReceiveCount = 0;

    int j = 0;
    int rxBurstCounts = 0;
    int rxGoodCount = 0;

    struct timeval times [ RX_BURST_EVAL_DEPTH ];

    while ( MOD->state & ModuleStatePulseMonitorActive )
    {
        if ( MOD->measuredPRF < 1.0 && MOD->expectPulses )
        {
            if ( ++lostReceiveCount > 5 )
            {
                RKLog( "%s RX interrupts lost. Restarting module ...\n", MOD->name );
                stopModule ( MOD );
                rxInit ( MOD );
                startModule ( MOD );
                lostReceiveCount = 0;
            }
        }
        else
        {
            lostReceiveCount = 0;
        }

        if ( rxBurstCounts != MOD->rxBurstCount && MOD->expectPulses )
        {
            rxGoodCount = 0;
            rxBurstCounts = MOD->rxBurstCount;
            gettimeofday( &times [ j++ ], NULL );
            if ( j == RX_BURST_EVAL_DEPTH )
            {
                if ( RKTimevalDiff ( times [ j - 1 ], times [ 0 ] ) < 10.0 )
                {
                    RKLog( "%s RX burst too frequent. Restarting module ...\n", MOD->name );
                    stopModule( MOD );
                    rxInit ( MOD );
                    startModule ( MOD );
                    MOD->rxBurstCount = 0;
                }
                j = 0;
            }
        }
        else
        {
            rxGoodCount++;
            if ( rxGoodCount == RX_BURST_EVAL_DEPTH && MOD->rxBurstCount > 0 )
            {
                MOD->rxBurstCount = 0;
                rxGoodCount = 0;
                j = 0;
            }
        }

        k = 0;
        while (++k < 20 && MOD->state & ModuleStatePulseMonitorActive )
        {
            usleep ( 50000 );
        }
    }
    return ( void * ) NULL;
}

// -------------------------------------------------------------------------------------------------

#pragma mark - Transceiver Module

int abortDMAs ( MODULE_RESRC *MOD )
{
    int i;
    DWORD status;

    // Abort Tx DMA
    status = PTK716X_intDisable ( MOD->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1, P716x_DAC_INTR_REG_MASK );
    if ( status != PTK716X_STATUS_OK )
    {
        RKLog ( "%s Error disabling interrupt of DAC.", MOD->name );
    }
    else if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( "%s DAC interrupt aborted.", MOD->name );
    }
    P716xClearAdcInterruptFlag ( MOD->p716xRegs.dacRegs [ P716x_DAC1 ].interruptFlag, P716x_DAC_INTR_REG_MASK );

    P716xDacDmaAbort ( &MOD->p716xRegs, P716x_DAC1 );

    for ( i = 0; i < NUM_RX; i++ )
    {
        // Clear Trigger
        P716xSetAdcGateTrigCtrlTriggerClearState ( MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RESET );

        P716xAdcDmaAbort ( &MOD->p716xRegs, P716x_ADC1 + i );

        // Abort Rx DMA
        status = PTK716X_intDisable ( MOD->hDev, PTK716X_PCIE_INTR_ADC_ACQ_MOD1 << i, P716x_ADC_INTR_REG_MASK );
        if ( status != PTK716X_STATUS_OK )
        {
            RKLog ( "%s Error disabling interrupt of ADC [%d].", MOD->name, i );
        }
        else if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog ( ">%s ADC [%d] interrupt aborted.", MOD->name, i );
        }
        P716xClearAdcInterruptFlag ( MOD->p716xRegs.adcRegs [ i ].interruptFlag, P716x_ADC_INTR_REG_MASK );
    }
    return 0;
}

int startDMAs ( MODULE_RESRC *MOD )
{
    int i;
    DWORD status;

    const unsigned int dacChan = P716x_DAC1;

#ifdef WANT_FIFO_EMPTY_INT

    P716xSetDacInterruptEnable ( MOD->p716xRegs.dacRegs [ dacChan ].interruptEnable, 716x_DAC_INTR_DMA_OUT_FIFO_EMPTY);
    RKLog ( "%s Trigger Complete Interrupt is enabled", MOD->name );

    status = PTK716X_intEnable ( MOD->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY, MOD, dacFiFoEmptyHandler );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
        RKLog ( "%s DAC [%d] interrupt enabling error", dacChan, MOD->name );
        return exitHandler ( MOD );
    }
    P716xSetDacInterruptEnable ( MOD->p716xRegs.dacRegs [ dacChan ].interruptEnable, P716x_DAC_INTR_DMA_OUT_FIFO_EMPTY );

#endif

    P716xSetDacRamCtrlRamResetState ( MOD->p716xRegs.dacRegs [ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_RESET );

#ifdef WANT_DAC_LINK_END_INT

    // Connect and Enable Interrupt: P716x_DAC_INTR_LINK_END
    status = PTK716X_intEnable ( MOD->hDev, PTK716X_PCIE_INTR_DAC_ACQ_MOD1 << dacChan, P716x_DAC_INTR_TRIG_CMPLT, MOD, dacDmaIntHandler );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
        RKLog ( "%s DAC [%d] interrupt enabling error.", MOD->name, dacChan );
        return moduleFree ( MOD );
    }

#endif

    P716xDacFifoFlush ( &MOD->p716xRegs, dacChan );

    // Release Output DMA
    P716xSetDacRamCtrlRamResetState ( MOD->p716xRegs.dacRegs [ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_RUN );

    // Start the very first DAC DMAs
    P716xDacDmaStart ( &MOD->p716xRegs, dacChan );

    for ( i = 0; i < NUM_RX; i++ )
    {
        // Flush the CPU caches, ADC input FIFOs
        P716xAdcFifoFlush ( &MOD->p716xRegs, P716x_ADC1 + i );

        // Put Input DMA FIFO in reset
        P716xSetAdcDmaCtrlDmaInFifoResetState ( MOD->p716xRegs.adcRegs [ i ].dmaControl, P716x_ADC_DMA_CTRL_DMA_INPUT_FIFO_RESET );

        time_t seconds = time ( NULL);
        P716xTimestampStart ( &MOD->p716xRegs, ( unsigned int )seconds );

        // Return the trigger clear bit to 0, release trigger linked list state machine from reset
        P716xSetAdcGateTrigCtrlPpsLatchState (     MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_PPS_LATCH_ENABLE );
        P716xSetAdcGateTrigCtrlTrigLinkListState ( MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_LLIST_RUN );
        P716xSetAdcGateTrigCtrlTriggerClearState ( MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RUN );

        // Reset the DMA linked list engine and FIFO
        P716xAdcDmaReset ( &MOD->p716xRegs, P716x_ADC1 + i );

        // Enable the DMA interrupt
        status = PTK716X_intEnable ( MOD->hDev, PTK716X_PCIE_INTR_ADC_ACQ_MOD1 << i, P716x_ADC_INTR_LINK_END, ( PVOID ) MOD, adcDmaIntHandler );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT;
            RKLog ( "%s Error. Unable to enable RX interrupt for ADC [%d.", MOD->name, i );
            return moduleFree ( MOD );
        }
        else if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog ( ">%s ADC [%d] interrupt enabled.", MOD->name, i );
        }

        // Clear all interrupt flags
        P716xClearAdcInterruptFlag ( MOD->p716xRegs.adcRegs [ i ].interruptFlag, P716x_ADC_INTR_REG_MASK );

        // Release Input DMA FIFO Reset
        P716xSetAdcDmaCtrlDmaInFifoResetState ( MOD->p716xRegs.adcRegs [ i ].dmaControl, P716x_ADC_DMA_CTRL_DMA_INPUT_FIFO_RUN );
    }

    // Start the very first ADC DMAs
    for ( i = 0; i < NUM_RX; i++ )
    {
        P716xAdcDmaStart ( &MOD->p716xRegs, P716x_ADC1 + i );
    }
    return 0;
}

// -------------------------------------------------------------------------------------------------

int verifyModule ( MODULE_RESRC *MOD, const int verb )
{
    DWORD FPGAType;
    DWORD codeRev;
    char str[32];
    struct tm t;
    double delta;

    // Minimum date: Aug 6 2016
    memset(&t, 0, sizeof(struct tm));
    t.tm_mon = 8 - 1;
    t.tm_mday = 6 - 1;
    t.tm_year = 16 + 100;
    const time_t requiredTime = mktime ( &t );

    if ( MOD->family == PTK_MOD_TYPE_ONYX )
    {
        RKLog( "%s Error. Onyx boards are not supported yet.\n", MOD->name );
        return TRXD_EXIT_CODE_BOARD_NOT_SUPPORTED;
    }
    FPGAType = P716xGetDaughterBoardFPGAType ( MOD->p716xRegs.daughterBoardId );
    if ( FPGAType != P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_LX240T )
    {
        RKLog( "%s Error. FPGAs other than the LX240T are not supported yet (%lx).\n", MOD->name, FPGAType );
        return TRXD_EXIT_CODE_FPGA_NOT_SUPPORTED;
    }
    RKLog ( ">%s FPGA Type: %s\n", MOD->name,
          FPGAType == P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_LX240T ? "LX240T" : "Unknown" );
    codeRev = P716xGetFPGACodeRevision ( MOD->p716xRegs.FPGACodeRevision );
    if ( FPGAType != P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_LX240T && codeRev < 5 )
    {
        RKLog ( "%s Error. Code revision %d needs update.\n", MOD->name, codeRev );
        return TRXD_EXIT_CODE_CODE_REVISION_TOO_OLD;
    }
    RKLog ( ">%s FPGA Code: Rev %d.\n", MOD->name, codeRev );
    memset(&t, 0, sizeof(struct tm));
    sprintf ( str, "%x", P716xGetFPGADateCode ( MOD->p716xRegs.FPGACodeDate, P716x_FPGA_DATE_CODE_MONTH ) );
    t.tm_mon = atoi ( str ) - 1;
    sprintf ( str, "%x", P716xGetFPGADateCode ( MOD->p716xRegs.FPGACodeDate, P716x_FPGA_DATE_CODE_DAY ) );
    t.tm_mday = atoi ( str );
    sprintf ( str, "%x", P716xGetFPGADateCode ( MOD->p716xRegs.FPGACodeDate, P716x_FPGA_DATE_CODE_YEAR ) );
    t.tm_year = atoi ( str ) + 100;

    time_t boardTime = mktime ( &t );

    delta = difftime ( boardTime, requiredTime );

    if ( delta < 0 ) {
        RKLog ( "%s Error. FPGA Code Needs Update.\n", MOD->name );
        return TRXD_EXIT_CODE_CODE_REVISION_TOO_OLD;
    }

    strftime ( str, 32, "%Y-%m-%d", &t );
    RKLog ( ">%s Code Date: %s (%+.1f)", MOD->name, str, delta / 86400 );

    return TRXD_EXIT_CODE_NO_ERROR;
}

//
// NOTE: This function will be called by PTKHLL_DeviceFindAndOpen()
//

int PTKHLL_DeviceInit ( MODULE_RESRC *moduleResrc )
{
    int i, k;

    // Get actual module ID
    moduleResrc->moduleId = P716xGetFPGACodeTypeFPGAModuleId ( ( volatile unsigned int * )( moduleResrc->BAR0Base + P716x_FPGA_CODE_TYPE ) );

    // Set BAR4 to NULL, for 78110 or Onyx modules
    if ( ( moduleResrc->moduleId == P78110_MODULE_ID ) || ( ( moduleResrc->moduleId & 0x000FFF00 ) == 0x71700 ) )
    {
        moduleResrc->BAR4Base = ( BAR_ADDR ) NULL;
    }

    // Initialize register address and board resource tables
    P716xInitRegAddr ( moduleResrc->BAR0Base, &moduleResrc->p716xRegs, &moduleResrc->p716xBrdResrc, ( unsigned int )moduleResrc->moduleId );

    P716xInitDdcRegAddr ( moduleResrc->BAR2Base, &moduleResrc->p716xDdcRegs );

    //P716xInitBFormRegAddr ( moduleResrc->BAR2Base, &moduleResrc->p716xBFormRegs );

    // Reset all registers to default values
    P716xResetRegs ( &moduleResrc->p716xRegs );

    // Load global parameter table with default values
    P716xSetGlobalDefaults ( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xGlobalParams );

    // Load DAC parameter tables with default values
    P716xSetDacDefaults ( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xDacParams );

    // Load DAC5688 parameter tables with default values;
    DAC5688SetParamsDefaults ( &moduleResrc->dac5688Params );

    // Set all buffers to NULL
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++ )
    {
        moduleResrc->txDmaBuf [ k ].usrBuf = NULL;
    }

    // Load ADC & DDC parameter rables with default values
    for ( i = 0; i < NUM_RX; i++ )
    {
        P716xSetAdcDefaults ( &moduleResrc->p716xBrdResrc, &moduleResrc->p716xAdcParams [ i ] );
        P716xSetDdcDefaults ( &moduleResrc->p716xDdcParams [ i ] );
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            moduleResrc->rxDmaBuf [ i ][ k ].usrBuf = NULL;
            moduleResrc->mdDmaBuf [ i ][ k ].usrBuf = NULL;
        }
    }

    BaseboardDelayuS ( 100 );

    return 0;
}

#pragma mark -

int moduleAlloc ( MODULE_RESRC **modRes, const int verb )
{
    int                  i, k;
    DWORD                status;

    int                 *IDTable = ( int * )&P716xValidIdTable;

    char                name [64];

    // A name with color for RadarKit logging
    sprintf ( name, "%s<DigiTransceiver>%s",
            rkGlobalParameters.showColor ? RKGetBackgroundColorOfIndex(RKEngineColorTransceiver) : "", rkGlobalParameters.showColor ? RKNoColor : "");

    // Initialize the PTK716X library
    status = PTK716X_LibInit ();
    if ( status != PTK716X_STATUS_OK )
    {
        RKLog ( "%s Error initializing the library.", name );
        return EXIT_FAILURE;
    }

    // Find and open a Pentek device
    RKLog ( "%s Scanning for modules ...", name );
    MODULE_RESRC *MOD = PTKHLL_DeviceFindAndOpen ( IDTable, &status );
    if ( status == 0 )
    {
        // No module found
        RKLog ( "%s Error. Could not find any transceiver modules.", name );
        PTK716X_LibUninit ();
        return EXIT_FAILURE;
    }
    else if ( status > 1 )
    {
        // More than one module found, select the very first one or modify next time.
        PTKHLL_DeviceSelect ( MOD );
    }

    if ( MOD->moduleId == P71641_MODULE_ID || MOD->moduleId == P71741_MODULE_ID )
    {
        RKLog ( "%s Error: I should have incorporated some codes for 641 or 741\n", name );
        PTKHLL_DeviceClose ( MOD );
        PTK716X_LibUninit ();
        return EXIT_FAILURE;
    }

    // Copy over the ifc, etc.
    MOD->exitCode = TRXD_EXIT_CODE_NO_ERROR;

    // Copy the name first
    strncpy ( MOD->name, name, 63 );

    k = verifyModule ( MOD, 1 );
    if ( k != TRXD_EXIT_CODE_NO_ERROR )
    {
        PTKHLL_DeviceClose ( MOD );
        PTK716X_LibUninit ();
        return EXIT_FAILURE;
    }

    // Other parameters to default. They all get can be modified before moduleInit()
    MOD->showSemaphoreTic = false;
    MOD->txBufSize = TRXD_MAX_TX_SAMPLES * sizeof ( RKInt16C );
    MOD->rxBufSize = TRXD_MAX_RX_SAMPLES * sizeof ( RKInt16C );
    MOD->maxRxGateCount = TRXD_MAX_RX_SAMPLES;
    MOD->fid = NULL;
    MOD->triggerCounter = 0;
    MOD->triggerCounterOffset = 0;
    if ( pthread_mutex_init ( &MOD->mutex, NULL ) )
    {
        RKLog ( "%s Error. Failed to initialize a mutex.\n", MOD->name );
    }

    // Display some information
    if ( verb > 1 )
    {
        printf ( "\n" );

        // Report BAR addresses
        PTKHLL_DisplayBarAddresses ( PROGRAM_ID, MOD );

        // Display PCIe information
        displayPcieLinkStatus ( MOD );

        // Display board information
        displayBoardInfo ( MOD );

        // Display some other information of the board
        if ( verb > 2 )
        {
            // check for available channels
            displayChannels ( MOD );

            // display EEPROM values
            displayEEPromValues ( MOD );
        }

        printf ( "\n" );

        RKLog ( ">%s p716xRegs @ %p   p716xBrdResrc @ %p   moduleId = %lu",
              MOD->name, &MOD->p716xRegs, &MOD->p716xBrdResrc, MOD->moduleId );

        RKLog ( ">%s DAC Default @ %s Hz    ADC Default @ %s Hz",
              MOD->name, RKIntegerToCommaStyleString ( MOD->p716xBrdResrc.dacDefaultFreq ), RKIntegerToCommaStyleString ( MOD->p716xBrdResrc.adcDefaultFreq ) );

        RKLog ( ">%s numDAC = %d   numDDC = %d (DecMin = %d)",
              MOD->name, MOD->p716xBrdResrc.numDAC, MOD->p716xBrdResrc.numDDC, MOD->p716xBrdResrc.DDCDecMin );
    }

    if ( verb )
    {
        RKLog ( "%s Allocating DMA data buffers ...", MOD->name );
        RKLog ( ">%s txBufSize = %s B   rxBufSize = %s B\n",
               MOD->name,
               RKIntegerToCommaStyleString(MOD->txBufSize),
               RKIntegerToCommaStyleString(MOD->rxBufSize));

    }

    // Open a DMA channel for each receive channel (ADC input)
    for ( i = 0; i < NUM_RX; i++ )
    {
        // Use a different channel than the previous
        status = PTK716X_DMAOpen ( MOD->hDev, P716x_ADC1 + i, &MOD->rxDmaHandle [ i ] );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
            RKLog ( "%s ERROR. Unable to open ADC DMA [%d].", MOD->name, i );
            return moduleFree ( MOD );
        }
        RKLog ( ">%s RX DMA [%d] opened.", MOD->name, i );

        // Use NUM_RX_DMA_BUFS buffers per DMA
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            // DDC data for input [ i ]
            //status = PTK716X_DMAAllocMem ( MOD->rxDmaHandle [ i ], MOD->rxBufSize, &MOD->rxDmaBuf [ i ][ k ], P716x_FALSE );
            status = PTK716X_DMAAllocMem ( MOD->rxDmaHandle [ i ], MOD->rxBufSize, &MOD->rxDmaBuf [ i ][ k ], P716x_TRUE );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_ADC0_DMA_ALLOCATION + i;
                RKLog ( "%s Error. Failed to allocate receive ADC DMA buf [%d][%d]", MOD->name, i, k );
                return moduleFree ( MOD );
            }
            if ( verb > 2 )
            {
                RKLog ( ">%s - buf [%d][%d] @ %p", MOD->name, i, k, &MOD->rxDmaBuf [ i ][ k ] );
            }
            memset ( MOD->rxDmaBuf [ i ][ k ].usrBuf, 0x0F, MOD->rxBufSize );

            // Metadata for input [ i ]
            status = PTK716X_DMAAllocMem ( MOD->rxDmaHandle [ i ], P716x_META_DATA_BUF_SIZE, &MOD->mdDmaBuf [ i ][ k ], P716x_FALSE );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_ADC0_META_DATA_ALLOCATION + i;
                RKLog ( "%s Error. Failed to allocate metadata ADC DMA buf [%d][%d].", MOD->name, i, k );
                return moduleFree ( MOD );
            }
            if ( verb > 2 )
            {
                RKLog ( ">%s -  md [%d] @ %p", MOD->name, i, &MOD->mdDmaBuf [ i ] );
            }
        }
    }

    // Open a DMA channel for transmit (DAC)
    status = PTK716X_DMAOpen ( MOD->hDev, 4, &MOD->txDmaHandle );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL;
        RKLog ( "%s Error opening TX DMA.", MOD->name );
        return moduleFree ( MOD );
    }
    RKLog ( ">%s TX DMA opened.", MOD->name );

    // Allocate the DMA data buffer
    for ( k = 0; k < NUM_TX_DMA_BUFS; k++ )
    {
        //status = PTK716X_DMAAllocMem ( MOD->txDmaHandle, MOD->txBufSize, &MOD->txDmaBuf [ k ], P716x_FALSE );
        status = PTK716X_DMAAllocMem ( MOD->txDmaHandle, MOD->txBufSize, &MOD->txDmaBuf [ k ], P716x_TRUE );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_DMA_DATA_ALLOCATION;
            RKLog ( "Error allocating TX DMA buf [%d].", k );
            return moduleFree ( MOD );
        }
        if ( verb > 1 )
        {
            RKLog ( ">%s - buf [%d] @ %p", MOD->name, k, &MOD->txDmaBuf [ k ] );
        }
    }

    MOD->state |= ModuleStateDMAAllocated;
    RKLog ( "%s DMA buffers allocated.\n", MOD->name );

    // Trigger module
    MOD->trig = trigModuleAlloc ( MOD->BAR2Base );
    MOD->state |= ModuleStateTriggerInitialized;

    // Set the User LED to something we connected in user-app-container
    P716xSetLedCtrlUserLedSource ( MOD->p716xRegs.LEDControl, P716x_LED_CTRL_USER_LED_SRC_USER_DRIVE );

    // Assign the output pointer for return
    *modRes = MOD;

    // From now on, exit should be handled by moduleFree ()
    return 0;
}

int moduleFree ( MODULE_RESRC *MOD )
{
    int i, k;

    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( "%s Freeing ...", MOD->name );
    }

    stopPulseMonitor ( MOD );

    stopBoardMonitor ( MOD );

    // Free the DAC DMA buffer
    if ( MOD->state & ModuleStateDMAAllocated )
    {
        if ( MOD->systemPreferences->verbose )
        {
            RKLog ( "%s Freeing DMA memory ...", MOD->name );
        }
        for ( k = 0; k < NUM_TX_DMA_BUFS; k++ )
        {
            if ( MOD->txDmaBuf [ k ].usrBuf != NULL )
            {
                //PTK716X_DMAFreeMem ( MOD->txDmaHandle, &MOD->txDmaBuf [ k ] );
                printf("k = %d  <-\n", k);
            }
        }
        if ( MOD->systemPreferences->verbose )
        {
            RKLog ( "%s Closing DAC DMA ...", MOD->name );
        }
        PTK716X_DMAClose ( MOD->hDev, MOD->txDmaHandle );

        // Free the ADC DMA buffers
        for ( i = 0; i < NUM_RX; i++ )
        {
            for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
            {
                if ( MOD->rxDmaBuf [ i ][ k ].usrBuf != NULL )
                {
                    if ( MOD->systemPreferences->verbose > 2 )
                    {
                        RKLog ( ">%s - buf [%d][%d] @ %p", MOD->name, i, k, &MOD->rxDmaBuf [ i ][ k ] );
                    }
                    PTK716X_DMAFreeMem ( MOD->rxDmaHandle [ i ], &MOD->rxDmaBuf [ i ][ k ] );
                }
                if ( MOD->mdDmaBuf [ i ][ k ].usrBuf != NULL ) {
                    if ( MOD->systemPreferences->verbose > 2 )
                    {
                        RKLog ( ">%s -  md [%d][%d] @ %p", MOD->name, i, k, &MOD->mdDmaBuf [ i ][ k ] );
                    }
                    PTK716X_DMAFreeMem ( MOD->rxDmaHandle [ i ], &MOD->mdDmaBuf [ i ][ k ] );
                }
            }
            if ( MOD->systemPreferences->verbose > 1 )
            {
                RKLog ( ">%s Closing ADC [%d] DMA ...", MOD->name, i );
            }
            PTK716X_DMAClose ( MOD->hDev, MOD->rxDmaHandle [ i ] );
        }
    }

    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( "%s Closing device ...", MOD->name );
    }

    // Release my creations
    pthread_mutex_destroy( &MOD->mutex );
    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( "%s All done.", MOD->name );
        if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog("%p / %p\n", MOD, MOD->nextDev );
        }
    }
    // Close the devices
    PTKHLL_DeviceClose ( MOD );

    // Library was initialized, uninit now
    PTK716X_LibUninit();

    return TRXD_EXIT_CODE_NO_ERROR;
}

// -------------------------------------------------------------------------------------------------
//
// 716xInitXXXXRegs() − applies parameter table to registers
//
static void *moduleInitInBackground ( void *in )
{
    MODULE_RESRC *MOD = ( MODULE_RESRC * )in;

    int i, k;
    DWORD status;
    unsigned int ret;

    if ( NUM_RX_DMA_BUFS == 1 )
    {
        MOD->exitCode = TRXD_EXIT_CODE_INVALID_PREPROCESSOR;
        RKLog ( "I am not programmed to execute single-descriptor operations." );
        moduleFree ( MOD );
        return NULL;
    }

    MOD->state = ModuleStateWantInitialization | ModuleStateInitializing;

    // -------------------------------------------------- clock / sync --------------------------------------------------
    //    P716x_SBUS_CTRL1_CLK_SEL_VCXO_EXT_CLK_REF            input = VCXO            ref. - external clock
    //    P716x_SBUS_CTRL1_CLK_SEL_VCXO_SBUS_CLKA_REF          input = VCXO            ref. - front panel, clock A
    //    P716x_SBUS_CTRL1_CLK_SEL_VCXO_NO_REF                 input = VCXO            ref. - none
    //    P716x_SBUS_CTRL1_CLK_SEL_EXT_CLK                     input = extern. clock   ref. - extern. clock
    //    P716x_SBUS_CTRL1_CLK_SEL_SBUS_CLKA                   input = SBus clock A    ref. - SBus Clock A
    //    P716x_SBUS_CTRL1_CLK_SEL_NONE                        input = none            ref. - none

    MOD->p716xGlobalParams.brdClkFreq                  = MOD->systemPreferences->FPGAFrequencyMHz * 1.0e6;
    MOD->p716xGlobalParams.clockAFreq                  = MOD->p716xGlobalParams.brdClkFreq;                // ADC's maximum input rate is 200 MHz
    MOD->p716xGlobalParams.clockBFreq                  = MOD->p716xGlobalParams.brdClkFreq;                // DAC's maximum input rate is 250 MHz
    MOD->p716xGlobalParams.sbusParams.vcxoOutput       = P716x_SBUS_CTRL1_VCXO_OUT_ENABLE;                 // Always enable to VCXO
    if ( MOD->systemPreferences->useInternalClock )                                                         // Internal clock
    {
        MOD->p716xGlobalParams.extRefClkFreq               = 0.0;
        MOD->p716xGlobalParams.sbusParams.clockMaster      = P716x_SBUS_CTRL1_CLK_MASTER_ENABLE;
        MOD->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_VCXO_NO_REF;
        RKLog ( "%s Using internal clock\n", MOD->name );
    }
    else
    {
        MOD->p716xGlobalParams.extRefClkFreq               = TRXD_REF_CLK_FREQ;
        MOD->p716xGlobalParams.sbusParams.clockMaster      = P716x_SBUS_CTRL1_CLK_MASTER_DISABLE;
        MOD->p716xGlobalParams.sbusParams.clockSelect      = P716x_SBUS_CTRL1_CLK_SEL_VCXO_EXT_CLK_REF;    // use external 10-MHz (or 5-MHz) clock as reference
        status = P716xCdcCalcDividers ( &MOD->p716xRegs,
                                      &MOD->p716xGlobalParams.cdcParams,
                                      MOD->p716xGlobalParams.brdClkFreq,
                                      MOD->p716xGlobalParams.extRefClkFreq );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_BAD_CDC_PARAMS_FOR_REF_CLK;
            RKLog ( "%s Unable to derive CDC parameters for the reference clock.  status = 0x%x", MOD->name, status );
            moduleFree ( MOD );
            return NULL;
        }
    }
    if ( MOD->systemPreferences->verbose )
    {
        if ( MOD->p716xGlobalParams.extRefClkFreq > 0.0 )
        {
            RKLog ( ">%s Ref @ %7s MHz", MOD->name, RKFloatToCommaStyleString ( 1.0e-6 * ( double ) MOD->p716xGlobalParams.extRefClkFreq ) );
        }
        RKLog ( ">%s Brd @ %7s MHz", MOD->name, RKFloatToCommaStyleString ( 1.0e-6 * ( double ) MOD->p716xGlobalParams.brdClkFreq ) );
        RKLog ( ">%s ADC @ %7s MHz", MOD->name, RKFloatToCommaStyleString ( 1.0e-6 * ( double ) MOD->p716xGlobalParams.clockAFreq ) );
        RKLog ( ">%s DAC @ %7s MHz", MOD->name, RKFloatToCommaStyleString ( 1.0e-6 * ( double ) MOD->p716xGlobalParams.clockBFreq ) );
    }
    MOD->p716xGlobalParams.sbusParams.clockASource     = P716x_CLK_CTRL_STAT_FPGA_CLKA_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock A
    MOD->p716xGlobalParams.sbusParams.clockBSource     = P716x_CLK_CTRL_STAT_FPGA_CLKB_SRC_SEL_CDC;        // select CDC Clock as source for Sync Bus Clock B

    // Apply the global register parameters table: CDC, SBUS, ADC, DDC, DAC, etc.
    P716xInitGlobalRegs ( &MOD->p716xGlobalParams, &MOD->p716xRegs );

    ret = P716xValidateBrdClkFreq ( &MOD->p716xGlobalParams, &MOD->p716xRegs );
    if ( ret & 0xFF )
    {
        RKLog ( "%s ERROR. Unable to program clock as specified.  Return = 0x%04x", MOD->name, ret );
    }
    else if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( ">%s Info. P716xValidateBrdClkFreq() returned 0x%02x.\n", MOD->name, ret & 0xFF );
    }

    ret = P716xCDC7005GetWord1ClockDivideSelect ( ( CDC7005_PARAMS * ) &MOD->p716xGlobalParams.cdcParams, CDC7005_MUX0 );
    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( ">%s MUX0 divide = 0x%02x\n", MOD->name, ret );
    }

    P716xDacSampFreqValidate ( &MOD->p716xRegs, MOD->p716xGlobalParams.brdClkFreq, MOD->p716xGlobalParams.clockBFreq, 0, &ret );
    if ( ret != 0 )
    {
        RKLog ( "%s ERROR. Sampling frequency invalid.   %d\n", MOD->name, ret );
    }

    // Wait for clocks to lock
    if ( ! MOD->systemPreferences->useInternalClock )
    {
        RKLog ( "%s Waiting for reference clock to lock ...\n", MOD->name );
        k = 0;
        do
        {
            P716x_REG_READ ( MOD->p716xRegs.clockControlStatus, status );
            usleep ( 100000 );
            if ( ++k % 10 == 0 && MOD->systemPreferences->verbose )
            {
                RKLog ( ">%s Info: %4.1fs   CLK A %s   CLK B %s\n", MOD->name, k * 0.1f,
                       status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ? "Locked" : "Not Locked",
                       status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ? "Locked" : "Not Locked");
            }
        } while ( ( k < 590 ) && ( MOD->state & ModuleStateWantInitialization ) &&
                  ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) == 0 || ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) == 0 ) );
        if ( ! ( MOD->state & ModuleStateWantInitialization ) )
        {
            RKLog ( "%s Clocks have not locked but terminating ...\n", MOD->name );
            MOD->exitCode = TRXD_EXIT_CODE_NO_CLOCKS;
            return NULL;
        }
        // Bit 7 (MSG) of the first register STATUS0 of DAC5688 is PLL_lock (pg 15 of DAC5688 manual)
        if ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) && ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) )
        {
            RKLog ( "%s Clocks locked.  status = %x\n", MOD->name, status );
        }
        else if ( k >= 10000 )
        {
            RKLog ( "%s Error. No Clocks after a while.  status = 0x%x\n", MOD->name, status );
            MOD->exitCode = TRXD_EXIT_CODE_NO_CLOCKS;
            return NULL;
        }
        else
        {
            RKLog ( "%s Error. Unknown state. (k = %d   CLK = %d / %d   ST = %04x)\n", MOD->name, k,
                   status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED, status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED, MOD->state );
        }
    }

    MOD->fs_dac = MOD->p716xGlobalParams.clockBFreq;

    MOD->state |= ModuleStateRefClockLocked;

    // -------------------------------------------------- DAC --------------------------------------------------

    const unsigned int dacChan = P716x_DAC1;
    const double pllFreqquency = 4.0 * MOD->p716xGlobalParams.clockBFreq;

    // DAC data control register
    MOD->p716xDacParams.dataSource      = P716x_DAC_DATA_CTRL_DATA_SRC_DMA_RAM;
    MOD->p716xDacParams.syncOutEnable   = P716x_DAC_DATA_CTRL_SYNC_OUT_ENABLE;
    MOD->p716xDacParams.rateDivide      = 1;
    MOD->p716xDacParams.triggerMode     = P716x_DAC_GATE_TRIG_CTRL_TRIG_MODE_TRIG;
    MOD->p716xDacParams.gateTrigEnable  = P716x_DAC_GATE_TRIG_CTRL_GATE_TRIG_ENABLE;
    MOD->p716xDacParams.llistStartIndex = 0;

    // Apply the DAC parameters
    status = P716xInitDacRegs ( &MOD->p716xDacParams, &MOD->p716xRegs, dacChan );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC;
        MOD->state ^= ModuleStateDeactivating;
        return NULL;
    }

    // Detect clock B
    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( "%s Verifying DAC CLK from FPGA is present ...", MOD->name );
    }
    k = 0;
    do
    {
        status = P716xGetDacInterruptFlag ( MOD->p716xRegs.dacRegs [ dacChan ].interruptStatus, P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT );
        usleep ( 10000 );
        if ( ++k % 100 == 0 )
        {
            RKLog( "%s Still waiting for DAC CLK from FPGA.\n", MOD->name );
        }
        if ( k > 10000 )
        {
            RKLog( "%s Give up waiting  k = %d  (%.2f s)\n", MOD->name, k, k * 0.01f );
            break;
        }
    } while ( MOD->state & ModuleStateWantInitialization && status & P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT );
    if ( ! ( MOD->state & ModuleStateWantInitialization ) )
    {
        RKLog ( "%s Early return while waiting for DAC CLK.\n" );
        return NULL;
    }
    if ( status & P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT )
    {
        RKLog( "%s Error. FPGA Clock B not detected.\n", MOD->name );
    }
    else if ( MOD->systemPreferences->verbose )
    {
        RKLog ( "%s FPGA clock detected.", MOD->name );
    }

    // Set DAC5688 parameters
    // Note: CLK2 of DAC5688 is always connected to CLKB
    // Note: CLK1 of DAC5688 is irrelevant for radar applications
    // When PLL is disabled, CLK2 directly provides clock for DAC
    // PLL_gain = '11' (3) and PLL_range = '1000' (8) for frequency in [750, 830] MHz (pg. 8 of DAC5688)
    //
    MOD->dac5688Params.synchrClkin     = DAC5688_CONFIG1_SYNCHR_CLKIN_CLEAR;                 // No dual-clock mode
    MOD->dac5688Params.interpValue     = DAC5688_CONFIG1_INTERP_VALUE_4X;                    // Interpolation: 200 Mbps x 4 --> 800 Msps DAC output
    MOD->dac5688Params.diffClkEna      = DAC5688_CONFIG2_DIFFCLK_DISABLE;
    MOD->dac5688Params.clk1InEna       = DAC5688_CONFIG2_CLK1_IN_DISABLE;                    // CLKO_CLK1 pin as input, which is used for the clock multiplier
    MOD->dac5688Params.clk1cInEna      = DAC5688_CONFIG2_CLK1C_IN_DISABLE;                   // Disable to be in single ended mode and output lock status of the PLL
    MOD->dac5688Params.fir4Ena         = DAC5688_CONFIG2_FIR4_DISABLE;                       // FIR4 Inverse SINC filter
    if ( MOD->systemPreferences->useDigitalUpConverter )
    {
        MOD->dac5688Params.mixerEna        = DAC5688_CONFIG2_MIXER_ENABLE;                   // Enable the DUC mixing
        MOD->dac5688Params.outputDelay     = DAC5688_CONFIG4_OUTPUT_DELAY_1NS_DELAY;
        MOD->dac5688Params.mixerGain       = DAC5688_CONFIG5_MIXER_GAIN_SET;
        MOD->dac5688Params.ncoPhase        = 0.0;
        MOD->dac5688Params.ncoFrequency    = 1.0e6 * MOD->systemPreferences->intermediateFrequencyMHz;
        MOD->dac5688Params.ncoSel          = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
        MOD->dac5688Params.ncoRegSel       = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
        MOD->dac5688Params.qmCorrRegSel    = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
        MOD->dac5688Params.qmOffsetRegSel  = DAC5688_CONFIG22_SYNC_FROM_FIFO_OUTPUT;
        RKLog ( "%s Digital Up-Converter @ IF = %.2f MHz\n", MOD->name, MOD->systemPreferences->intermediateFrequencyMHz );
    }
    else
    {
        MOD->dac5688Params.mixerEna        = DAC5688_CONFIG2_MIXER_DISABLE;                  // Disable the DUC mixing otherwise
        RKLog ( "%s DAC Directly @ IF = %.2f MHz\n", MOD->name, MOD->systemPreferences->intermediateFrequencyMHz );
    }
    MOD->dac5688Params.fifoSel         = DAC5688_CONFIG23_SYNC_FROM_PIN;
    MOD->dac5688Params.io1p83p3        = DAC5688_CONFIG26_IO_1P8_3P3_SET;
    MOD->dac5688Params.pllEna          = DAC5688_CONFIG26_PLL_ENABLE;                        // Enable the PLL
    MOD->dac5688Params.dacACoarseGain  = 0x0D << 4 & DAC5688_CONFIG27_COARSE_DACA_MASK;      // CONFIG27 - coarse_daca - (D07, D06, D05, D04)
    MOD->dac5688Params.dacBCoarseGain  = 0x0D      & DAC5688_CONFIG27_COARSE_DACB_MASK;      // CONFIG27 - coarse_daca - (D03, D02, D01, D00)
    MOD->dac5688Params.pllMvalue       = DAC5688_CONFIG29_PLL_M_VALUE_16;                    // M / N = 4 --> 800 Msps output
    MOD->dac5688Params.pllNvalue       = DAC5688_CONFIG29_PLL_N_VALUE_4;                     // M / N = 4 --> 800 Msps output
    if ( 600.0e6 < pllFreqquency && pllFreqquency <= 680.0e6 )
    {
        MOD->dac5688Params.pllRange        = 0x05      & DAC5688_CONFIG30_PLL_RANGE_MASK;    // CONFIG30 - PLL_range - (D03, D02, D01, D00)
        MOD->dac5688Params.pllGain         = 0x02 << 4 & DAC5688_CONFIG30_PLL_GAIN_MASK;     // CONFIG30 - PLL_gain  - (D05, D04)
    }
    else if ( 750.0e6 < pllFreqquency && pllFreqquency <= 830.0e6 )
    {
        MOD->dac5688Params.pllRange        = 0x08      & DAC5688_CONFIG30_PLL_RANGE_MASK;    // CONFIG30 - PLL_range - (D03, D02, D01, D00)
        MOD->dac5688Params.pllGain         = 0x03 << 4 & DAC5688_CONFIG30_PLL_GAIN_MASK;     // CONFIG30 - PLL_gain  - (D05, D04)
    }
    else
    {
        RKLog( "%s Error. This PLL setup has not been programmed.\n", MOD->name );
    }

    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( ">%s DAC PLL : [ M = %s  N = %s ]\n",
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

    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( ">%s DAC coarse gain : [ A = 0x%02X  B = 0x%02X ]",
               MOD->name, MOD->dac5688Params.dacACoarseGain >> 4, MOD->dac5688Params.dacBCoarseGain & 0x0F );
    }

    // Apply the DAC5688 parameters
    ret = DAC5688InitDac5688Regs ( ( unsigned int * ) MOD->p716xRegs.dacRegs [ dacChan ].serialAddr, &MOD->dac5688Params, 4.0 * MOD->p716xGlobalParams.clockBFreq );
    if ( ret )
    {
        unsigned int ncoRegVal;
        DAC5688CalcDacNcoFreqValue ( MOD->systemPreferences->FPGAFrequencyMHz * 1.0e6, 4.0 * MOD->p716xGlobalParams.clockBFreq, &MOD->dac5688Params, &ncoRegVal );

        if ( MOD->systemPreferences->verbose > 1 || ( ret == 2 && ncoRegVal > ( 1 << 31 ) ) || ret > 3 )
        {
            RKLog ( ">%s ncoRegVal = %s", RKIntegerToCommaStyleString ( ncoRegVal ), MOD->name );

            RKLog ( ">%s DAC5688InitDac5688Regs() returned %d (Calculated frequency register value %s)\n",
                   MOD->name, ret,
                   ret == 1 ? "> 32-bits" :
                   ( ret == 2 ? "violates the Nyquist limit" :
                    ( ret == 3 ? "> 32-bits and violates the Nyquist limit" : "is unexplainable" ) ) );
        }
    }
    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( ">%s DAC5688 DUC enabled: %s", MOD->name, MOD->dac5688Params.mixerEna == DAC5688_CONFIG2_MIXER_ENABLE ? "True" : "False" );
        RKLog ( ">%s DAC5688 initialized.  (DAC fs = %s MHz)", MOD->name, RKFloatToCommaStyleString ( 1.0e-6 * 4.0 * MOD->p716xGlobalParams.clockBFreq ) );
    }

    // Wait until the PLL is locked if it is used
    if ( ( MOD->dac5688Params.pllEna & DAC5688_CONFIG26_PLL_ENA_MASK ) == DAC5688_CONFIG26_PLL_ENABLE )
    {
        k = 1;
        do
        {
            ret = DAC5688_REG_READ ( ( unsigned int * )MOD->p716xRegs.dacRegs [ dacChan ].serialAddr, 0 ) & 0x80;
            usleep ( 10000 );
            if ( k++ % 100 == 0 )
            {
                RKLog( "%s Still waiting for DAC5688 PLL to lock during initialization.\n", MOD->name );
            }
            if ( k > 10000 )
            {
                RKLog( "%s Give up waiting  k = %d  (%.2f s)\n", MOD->name, k, k * 0.01f );
                break;
            }
        } while ( MOD->state & ModuleStateWantInitialization && ! ret );
        if ( ! ( MOD->state & ModuleStateWantInitialization ) )
        {
            return NULL;
        }
        if ( ret )
        {
            RKLog ( "%s PLL locked.", MOD->name );
        }
    }

    MOD->state |= ModuleStatePhaseLockLoopLocked;

    // Derive the down-convert frequency
    k = 0;
    double downConvertFrequency = 1.0e6 * MOD->systemPreferences->intermediateFrequencyMHz;
    while ( downConvertFrequency >= 0.5 * MOD->p716xGlobalParams.clockAFreq )
    {
        downConvertFrequency -= MOD->p716xGlobalParams.clockAFreq;
        k++;
        if ( downConvertFrequency >= 0.5e6 * MOD->systemPreferences->intermediateFrequencyMHz )
        {
            downConvertFrequency -= MOD->p716xGlobalParams.clockAFreq;
        }
    }
    RKLog ( "%s IF = %s MHz   DDC fc = %s MHz (%s)\n",
           MOD->name,
           RKFloatToCommaStyleString ( MOD->systemPreferences->intermediateFrequencyMHz ),
           RKFloatToCommaStyleString ( 1.0e-6 * downConvertFrequency ),
           k == 0 ? "Within Nyquist" :
           ( k == 1 ? "1-st Nyquist Zone" :
            ( k == 2 ? "2-nd Nyquist Zone" :
             ( k == 3 ? "3-rd Nyquist Zone" : "> 3-rd Nyquist Zone" ) ) ) );

    // -------------------------------------------------- ADC / DDC parameters --------------------------------------------------

    if ( MOD->systemPreferences->verbose && MOD->systemPreferences->useLoopback )
    {
        RKLog( "%s Use loopback = %s\n", MOD->name, MOD->systemPreferences->useLoopback ? "True" : "False" );
    }

    for ( i = 0; i < NUM_RX; i++ )
    {
        MOD->p716xAdcParams [ i ].dataSelect          = P716x_ADC_DATA_CTRL_USR_DATA_SEL_USER;
        MOD->p716xAdcParams [ i ].dataSource          = P716x_ADC_DATA_CTRL_DATA_SRC_DEFAULT_ADC;
        MOD->p716xAdcParams [ i ].dataPackMode        = P716x_ADC_DATA_CTRL_PACK_MODE_IQ_DATA_PACK;
        MOD->p716xAdcParams [ i ].rateDivide          = 1;
        MOD->p716xAdcParams [ i ].userDataValidEnable = P716x_ADC_GATE_TRIG_CTRL_USER_DVAL_ENABLE;
        MOD->p716xAdcParams [ i ].timestamp           = P716x_ADC_DATA_CTRL_TIMESTAMP_ENABLE;
        MOD->p716xAdcParams [ i ].gateTrigEnable      = P716x_ADC_GATE_TRIG_CTRL_GATE_TRIG_IN_ENABLE;

        MOD->p716xDdcParams [ i ].tuningFreq          = downConvertFrequency;
        MOD->p716xDdcParams [ i ].iDataInputSel       = MOD->systemPreferences->useLoopback ? P716x_DDC_INP_MUX_CTRL_DDC_IDATA_SEL_ADC3 : P716x_DDC_INP_MUX_CTRL_DDC_IDATA_SEL_ADC1 + i;
        MOD->p716xDdcParams [ i ].qDataInputSel       = P716x_DDC_INP_MUX_CTRL_DDC_QDATA_SEL_ZERO;
        MOD->p716xDdcParams [ i ].cmplxInput          = P716x_DDC_INP_MUX_CTRL_CMPLX_INP_DISABLE;
        MOD->p716xDdcParams [ i ].freqLdMode          = P716x_DDC_CH_CTRL1_FREQ_LOAD_ON_SYNC;
        MOD->p716xDdcParams [ i ].freqSync            = P716x_DDC_CH_CTRL1_FREQ_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].phaseLdMode         = P716x_DDC_CH_CTRL1_PHS_LOAD_ON_SYNC;
        MOD->p716xDdcParams [ i ].phaseSync           = P716x_DDC_CH_CTRL1_PHS_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].accSync             = P716x_DDC_CH_CTRL1_ACC_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].firStage2           = P716x_DDC_CH_CTRL1_ST2_FIR_DISABLE;
        MOD->p716xDdcParams [ i ].offsetSpectrum      = P716x_DDC_CH_CTRL2_OFST_SPEC_DISABLE;
        MOD->p716xDdcParams [ i ].inverseSpectrum     = P716x_DDC_CH_CTRL2_INVRS_SPEC_DISABLE;
        MOD->p716xDdcParams [ i ].ddcOut              = P716x_DDC_CH_CTRL2_DDC_OUT_ENABLE;
        MOD->p716xDdcParams [ i ].fmtrSync            = P716x_DDC_CH_CTRL2_FMTR_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].coreSync            = P716x_DDC_CORE_CTRL_CORE_SYNC_ENABLE;

        // Set DDC parameters to be synchronized
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].gainLdMode    = P716x_DDC_CH_CTRL1_ST1_GAIN_LOAD_ON_SYNC;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].gainSync      = P716x_DDC_CH_CTRL1_ST1_GAIN_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].decLdMode     = P716x_DDC_CH_CTRL2_ST1_DEC_LOAD_ON_SYNC;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].decSync       = P716x_DDC_CH_CTRL2_ST1_DEC_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].coefSelLdMode = P716x_DDC_CH_CTRL2_ST1_COEF_SEL_LOAD_ON_SYNC;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].coefSelSync   = P716x_DDC_CH_CTRL2_ST1_COEF_SEL_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].firSync       = P716x_DDC_CH_CTRL2_ST1_FIR_SYNC_ENABLE;

        // The following parameters are irrelevant for x2 decimation.
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].gainLdMode    = P716x_DDC_CH_CTRL1_ST2_GAIN_LOAD_ON_SYNC;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].gainSync      = P716x_DDC_CH_CTRL1_ST2_GAIN_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].decLdMode     = P716x_DDC_CH_CTRL2_ST2_DEC_LOAD_ON_SYNC;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].decSync       = P716x_DDC_CH_CTRL2_ST2_DEC_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].coefSelLdMode = P716x_DDC_CH_CTRL2_ST2_COEF_SEL_LOAD_ON_SYNC;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].coefSelSync   = P716x_DDC_CH_CTRL2_ST2_COEF_SEL_SYNC_ENABLE;
        MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].firSync       = P716x_DDC_CH_CTRL2_ST2_FIR_SYNC_ENABLE;

        status = PTKHLL_VerifyRamPath ( P716x_ADC1 + i, &MOD->p716xRegs, &MOD->p716xAdcParams [ i ] );
        if ( status == 0 )
        {
            RKLog ( "%s INFO : No onboard RAM available for ADC channel %d.\n", MOD->name, i );
        }
        else if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog ( ">%s ADC [%d] RAM path activated.\n", MOD->name, i );
        }

        unsigned int actualDecimation = 1;

        // Somehow no returns from this function: Stage 2 FIR gets disabled after this funciton call if the decimation factor can be achieved with one stage
        k = P716xCalcDdcStageDecimation ( MOD->systemPreferences->ddcDecimation,
                                         &MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].decimation,
                                         &MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].decimation,
                                         &actualDecimation,
                                         &MOD->p716xDdcParams [ i ].firStage2,
                                         &MOD->p716xBrdResrc );

        // If there was an error setting the decimation ratio
        if ( k )
        {
            RKLog ( ">%s Info. ADC [%d] decimation [%d] reset to %d   fs = %s MHz",
                   MOD->name, i, actualDecimation,
                   RKFloatToCommaStyleString ( 1.0e-6 * MOD->p716xGlobalParams.clockAFreq / actualDecimation ) );
        }
        else if ( MOD->systemPreferences->verbose )
        {
            RKLog ( ">%s ADC [%d] decimation x%s   fs = %s MHz   (x%s, x%s)\n",
                   MOD->name, i, RKIntegerToCommaStyleString ( MOD->systemPreferences->ddcDecimation ), RKFloatToCommaStyleString ( 1.0e-6 * MOD->p716xGlobalParams.clockAFreq / actualDecimation ),
                   MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].decimation ? RKIntegerToCommaStyleString ( MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].decimation ) : "-",
                   MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].decimation ? RKIntegerToCommaStyleString ( MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE2 ].decimation ) : "-");
        }
        MOD->fs_adc = MOD->p716xGlobalParams.clockAFreq / actualDecimation;
    }

    // Initialize address table of all the receive channels
    for ( i = 0; i < NUM_RX; i++ )
    {
        status = P716xInitAdcRegs ( &MOD->p716xAdcParams [ i ], &MOD->p716xRegs, i );
        if ( status )
        {
            MOD->exitCode = TRXD_EXIT_CODE_ADC_PARAMS;
            RKLog ( "%s ERROR. Unable to apply ADC parameters for cahnnel %d.", MOD->name, i );
            moduleFree ( MOD );
            return NULL;
        }

        if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog(">%s gainLdMode    = 0x%04x / 0x%04x\n", MOD->name, MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].gainLdMode    , P716x_DDC_CH_CTRL1_ST1_GAIN_LOAD_ON_SYNC );
            RKLog(">%s gainSync      = 0x%04x / 0x%04x\n", MOD->name, MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].gainSync      , P716x_DDC_CH_CTRL1_ST1_GAIN_SYNC_ENABLE );
            RKLog(">%s decLdMode     = 0x%04x / 0x%04x\n", MOD->name, MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].decLdMode     , P716x_DDC_CH_CTRL2_ST1_DEC_LOAD_ON_SYNC );
            RKLog(">%s decSync       = 0x%04x / 0x%04x\n", MOD->name, MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].decSync       , P716x_DDC_CH_CTRL2_ST1_DEC_SYNC_ENABLE );
            RKLog(">%s coefSelLdMode = 0x%04x / 0x%04x\n", MOD->name, MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].coefSelLdMode , P716x_DDC_CH_CTRL2_ST1_COEF_SEL_LOAD_ON_SYNC );
            RKLog(">%s coefSelSync   = 0x%04x / 0x%04x\n", MOD->name, MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].coefSelSync   , P716x_DDC_CH_CTRL2_ST1_COEF_SEL_SYNC_ENABLE );
            RKLog(">%s firSync       = 0x%04x / 0x%04x\n", MOD->name, MOD->p716xDdcParams [ i ].stage [ P716x_DDC_STAGE1 ].firSync       , P716x_DDC_CH_CTRL2_ST1_FIR_SYNC_ENABLE );
        }

        #if defined(READYFLOW_43)

        P716xInitDdcRegs ( &MOD->p716xDdcParams [ i ], &MOD->p716xDdcRegs, i, MOD->p716xGlobalParams.brdClkFreq, &MOD->p716xBrdResrc );

        #else

        P716xInitDdcRegs ( &MOD->p716xDdcParams [ i ], &MOD->p716xDdcRegs, i, MOD->p716xGlobalParams.brdClkFreq );

        #endif

        status = PTKHLL_DdcLoadFilter ( MOD->moduleId, P716x_ADC1 + i, P716x_DDC_STAGE1, &MOD->p716xDdcRegs, &MOD->p716xDdcParams [ i ] );
        if ( status != PTK716X_STATUS_OK )
        {
            MOD->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE1;
            RKLog ( "%s Error setting stage 1 DDC filter.", MOD->name );
            MOD->state ^= ModuleStateDeactivating;
            return (void *)1;
        }
        else if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog ( ">%s Stage 1 DDC [%d] filter set.", MOD->name, i );
        }

        if ( MOD->p716xDdcParams [ i ].firStage2 == P716x_DDC_CH_CTRL1_ST2_FIR_ENABLE )
        {
            status = PTKHLL_DdcLoadFilter ( MOD->moduleId, P716x_ADC1 + i, P716x_DDC_STAGE2, &MOD->p716xDdcRegs, &MOD->p716xDdcParams [ i ] );
            if ( status != PTK716X_STATUS_OK )
            {
                MOD->exitCode = TRXD_EXIT_CODE_DDC_FILTER_STAGE2;
                RKLog ( "Error setting stage 2 DDC filter." );
                MOD->state ^= ModuleStateDeactivating;
                return (void *)2;
            }
            else if ( MOD->systemPreferences->verbose > 1 )
            {
                RKLog ( ">%s Stage 2 DDC [%d] filter set.", MOD->name, i );
            }
        }
    }

    if ( MOD->systemPreferences->defaultPRF > 0 )
    {
        if ( MOD->radar->desc.initFlags & RKInitFlagVeryVeryVerbose )
        {
            RKLog ( ">%s prf = %s Hz", MOD->name, RKIntegerToCommaStyleString ( MOD->systemPreferences->defaultPRF ) );
        }
        setPRT ( MOD, 1.0 / MOD->systemPreferences->defaultPRF );
    }
    else
    {
        setPRT ( MOD, 0.01 );
    }

    MOD->state |= ModuleStateSeasoned;

    startBoardMonitor ( MOD );

    startPulseMonitor ( MOD );

    if ( transmitWaveform ( MOD, MOD->systemPreferences->defaultWaveform ) )
    {
        RKLog ( "Info. Fall back to s01 ...\n" );
        transmitWaveform ( MOD, "s01" );
    }

    disableTransmitTriggers ( MOD );

    waitForReceiveSamples ( MOD, 250 );

    return (void *)0;
}

int moduleInit ( MODULE_RESRC *MOD )
{
    // Initialize the board module in back so we can immediately return
    if  ( pthread_create (&MOD->tidInit, NULL, moduleInitInBackground, MOD ) )
    {
        RKLog ( "%s Error. Unbable to initialize transceiver.\n", MOD->name );
        exit ( EXIT_FAILURE );
    }

    // Wait a little until the thread is created
    while ( ! ( MOD->state & ModuleStateWantInitialization ) )
    {
        usleep ( 10000 );
    }

    // Wait just a little if the clock can lock quickly
    int s = 0;
    do
    {
        usleep ( 100000 );
    }
    while ( ++s < 10 && ! ( MOD->state & ModuleStateSeasoned ) );

    return 0;
}

#pragma mark - Interactions

int rxInit ( MODULE_RESRC *MOD )
{
    int i, k;

    for ( i = 0; i < NUM_RX; i++ )
    {
        P716xAdcDmaAbort ( &MOD->p716xRegs, P716x_ADC1 + i );
    }

    // Flushes the data in FIFO buffers between PCI and RAM
    for ( i = 0; i < NUM_RX; i++ )
    {
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            PTK716X_DMASyncIo ( &MOD->rxDmaBuf [ i ][ k ] );
            PTK716X_DMASyncIo ( &MOD->mdDmaBuf [ i ][ k ] );
            BaseboardDelayuS ( 100 );
            PTK716X_DMASyncCpu ( &MOD->rxDmaBuf [ i ][ k ] );
            PTK716X_DMASyncCpu ( &MOD->mdDmaBuf [ i ][ k ] );
            BaseboardDelayuS ( 100 );
        }
    }

    // Mark the state to be un-initialized
    pthread_mutex_lock( &MOD->mutex );
    MOD->state &= ~ModuleStateReceiverInitialized;
    pthread_mutex_unlock( &MOD->mutex );

    // Receive link list & descriptors
    P716x_ADC_TRIG_CTRL_LLIST_DEFINITION  rxLListDef;
    P716x_ADC_DMA_LLIST_DESCRIPTOR        rxDmaDesc;

    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( "%s ADC length = " UNDERLINE ( "%s" ) "\n", MOD->name, RKIntegerToCommaStyleString ( MOD->rxGateCount ) );
    }

    // Setting up the channel triggering
    for ( i = 0; i < NUM_RX; i++ )
    {
        // Trigger setup for the channel
        P716xSetAdcGateTrigCtrlTriggerClearState ( MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RESET );
        P716xSetAdcGateTrigCtrlTriggerMode (       MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_MODE_TRIG );
        P716xSetAdcGateTrigCtrlTrigLinkListState ( MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_LLIST_RESET );

        // NOTE: .length is in number of 32−bit words.
        rxLListDef.delay = 1;
        rxLListDef.repeat = 1;                                                         // Repetitions per trigger
        rxLListDef.length = MOD->rxGateCount - 1;                                      // The last index
        rxLListDef.linkCtrl = P716x_ADC_ICTRL_LLIST_NEXT_LINK_CTRL_TRIG;

        // Apply the link list definition, set the link list start index to 0
        P716xInitAdcTrigCtrlLListLink ( &rxLListDef, &MOD->p716xRegs, P716x_ADC1 + i, 0 );
        P716xSetAdcTrigLinkedListStart ( MOD->p716xRegs.adcRegs [ i ].trigCtrlLListStart, 0 );

        // Return the trigger clear bit to 0, release trigger linked list state machine from reset
        P716xSetAdcGateTrigCtrlPpsLatchState (     MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_PPS_LATCH_ENABLE );
        P716xSetAdcGateTrigCtrlTrigLinkListState ( MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_LLIST_RUN );
        P716xSetAdcGateTrigCtrlTriggerClearState ( MOD->p716xRegs.adcRegs [ i ].gateTriggerControl, P716x_ADC_GATE_TRIG_CTRL_TRIG_CLR_RUN );

        // Reset the DMA linked list engine and FIFO
        P716xAdcDmaReset ( &MOD->p716xRegs, P716x_ADC1 + i );

        // Setup and apply the descriptor
        int dnum = 0;
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            // Descriptors for data
            rxDmaDesc.linkCtrlWord
            = ( ( dnum + 1 ) << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
            | P716x_ADC_DMA_CWORD_PAYLOAD_SIZE_MODE_MANUAL
            | P716x_ADC_DMA_CWORD_PAYLOAD_SIZE_256                                     // Depends on motherboard, most only support up to 256
            | P716x_ADC_DMA_CWORD_META_DATA_MODE_STORE
            | P716x_ADC_DMA_CWORD_END_OF_CHAIN_DISABLE;
            if ( k % INTR_GROUP == 0 )
            {
                rxDmaDesc.linkCtrlWord |= P716x_ADC_DMA_CWORD_START_MODE_MANUAL;
            }
            else
            {
                rxDmaDesc.linkCtrlWord |= P716x_ADC_DMA_CWORD_START_MODE_AUTO;
            }

            rxDmaDesc.xferLength = MOD->rxGateCount * sizeof ( RKInt16C );
            P716xSetAdcDmaLListDescriptorAddress ( MOD->rxDmaBuf [ i ][ k ].kernBuf, &rxDmaDesc.mswAddress, &rxDmaDesc.lswAddress );
            if ( MOD->systemPreferences->verbose > 2 )
            {
                RKLog ( ">%s DMA[%d][%2d] = 0x%08x -> %2d   %s %s %s\n",
                       MOD->name,
                       i, k,
                       rxDmaDesc.linkCtrlWord, dnum,
                       rxDmaDesc.linkCtrlWord & P716x_ADC_DMA_CWORD_META_DATA_LINK_META_DATA ? "meta" : "rx",
                       rxDmaDesc.linkCtrlWord & P716x_ADC_DMA_CWORD_START_MODE_AUTO ? "auto" : "manual",
                       rxDmaDesc.linkCtrlWord & P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE ? "intr" : "---" );
            }
            // Apply the descriptor parameters
            P716xInitAdcDmaLListDescriptor ( &rxDmaDesc, &MOD->p716xRegs, P716x_ADC1 + i, dnum++ );

            // Descriptors for corresponding metadata
            if ( k < ( NUM_RX_DMA_BUFS - 1 ) )
            {
                // Not the last descriptor
                rxDmaDesc.linkCtrlWord
                = ( ( dnum + 1 ) << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                | P716x_ADC_DMA_CWORD_META_DATA_LINK_META_DATA
                | P716x_ADC_DMA_CWORD_PAYLOAD_SIZE_MODE_MANUAL
                | P716x_ADC_DMA_CWORD_PAYLOAD_SIZE_128                                 // P716x_META_DATA is only 64 bytes
                | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                | P716x_ADC_DMA_CWORD_END_OF_CHAIN_DISABLE;
            }
            else
            {
                // The last descriptors
                rxDmaDesc.linkCtrlWord
                = ( 0 << P716x_ADC_DMA_CWORD_NEXT_LINK_ADDR_OFFSET )
                | P716x_ADC_DMA_CWORD_META_DATA_LINK_META_DATA
                | P716x_ADC_DMA_CWORD_PAYLOAD_SIZE_MODE_MANUAL
                | P716x_ADC_DMA_CWORD_PAYLOAD_SIZE_128
                | P716x_ADC_DMA_CWORD_START_MODE_AUTO
                | P716x_ADC_DMA_CWORD_END_OF_CHAIN_DISABLE;
            }
            if ( k % INTR_GROUP == INTR_GROUP - 1 )
            {
                rxDmaDesc.linkCtrlWord |= P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE;
            }
            rxDmaDesc.xferLength = P716x_META_DATA_BUF_SIZE;
            P716xSetAdcDmaLListDescriptorAddress ( MOD->mdDmaBuf [ i ][ k ].kernBuf, &rxDmaDesc.mswAddress, &rxDmaDesc.lswAddress );
            if ( MOD->systemPreferences->verbose > 2 )
            {
                RKLog ( ">%s DMA[%d][%2d] = 0x%08x -> %2d   %s %s %s\n",
                       MOD->name,
                       i, k,
                       rxDmaDesc.linkCtrlWord, dnum,
                       rxDmaDesc.linkCtrlWord & P716x_ADC_DMA_CWORD_META_DATA_LINK_META_DATA ? "meta" : "rx",
                       rxDmaDesc.linkCtrlWord & P716x_ADC_DMA_CWORD_START_MODE_AUTO ? "auto" : "manual",
                       rxDmaDesc.linkCtrlWord & P716x_ADC_DMA_CWORD_LINK_END_INTR_ENABLE ? "intr" : "---" );
            }
            // Apply the descriptor parameters
            P716xInitAdcDmaLListDescriptor ( &rxDmaDesc, &MOD->p716xRegs, P716x_ADC1 + i, dnum++ );
        }
    }

    // Reset the indices
    for ( i = 0; i < NUM_RX; i++ )
    {
        MOD->dmaIndices [ i ] = 0;
        MOD->rxLost [ i ] = 0;
        for ( k = 0; k < NUM_RX_DMA_BUFS; k++ )
        {
            MOD->rxTic [ i ][ k ] = 0;
        }
    }

    BaseboardDelayuS ( 100 );

    MOD->state |= ModuleStateReceiverInitialized;

    return 0;
}

int txInitWithRetry ( MODULE_RESRC *MOD )
{
    int k = 0;
    int r = txInit ( MOD );
    while ( r && k++ < 3 )
    {
        usleep ( 100000 );
        RKLog ( "%s Info. Retry setting up TX.\n", MOD->name );
        r = txInit ( MOD );
    }
    if ( r > 0 && k == 3 )
    {
        RKLog( "%s Error. failed to setup transmit.\n", MOD->name );
        return 1;
    }
    return 0;
}

int txInit ( MODULE_RESRC *MOD )
{
    int                  k;
    DWORD                status;
    struct timeval       t0, t1;

    // There is one DAC on this board
    const unsigned int dacChan = P716x_DAC1;

    // Re-aapply the DAC parameters so that the link list index restarts from 0
    status = P716xInitDacRegs ( &MOD->p716xDacParams, &MOD->p716xRegs, dacChan );
    if ( status != PTK716X_STATUS_OK )
    {
        MOD->exitCode = TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC;
        return moduleFree ( MOD );
    }

    // Abort any existing DMA
    P716xDacDmaAbort ( &MOD->p716xRegs, dacChan );

    // Flush the CPU caches
    for (k = 0; k < NUM_TX_DMA_BUFS; k++ )
    {
        PTK716X_DMASyncIo ( &MOD->txDmaBuf [ k ] );
        PTK716X_DMASyncCpu ( &MOD->txDmaBuf [ k ] );
    }
    BaseboardDelayuS ( 100 );

    // Mark the state to be un-initialized
    MOD->state &= ~ModuleStateTransmitterInitialized;

    // Clear & arm the trigger;
    P716xSetDacGateTrigCtrlTrigClearState ( MOD->p716xRegs.dacRegs [ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_ASSERT );  // ASSERT = RESET
    P716xSetDacGateTrigCtrlTrigClearState ( MOD->p716xRegs.dacRegs [ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_TRIG_CLR_DEASSERT );

    // Reset & release DAC link list state machine
    P716xSetDacGateTrigCtrlOutLListResetState ( MOD->p716xRegs.dacRegs [ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_OUT_CTRL_LLIST_RESET );
    P716xSetDacGateTrigCtrlOutLListResetState ( MOD->p716xRegs.dacRegs [ dacChan ].gateTrigControl, P716x_DAC_GATE_TRIG_CTRL_OUT_CTRL_LLIST_RUN );

    // Reset & release DMA controller & the DMA FIFO
    P716xSetDacDmaCtrlDmaResetState ( MOD->p716xRegs.dacRegs [ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RESET );
    P716xSetDacDmaCtrlDmaResetState ( MOD->p716xRegs.dacRegs [ dacChan ].dmaControl, P716x_DAC_DMA_CTRL_DMA_RUN );

    // Transmit link list & descriptors
    P716x_DAC_OCTRL_LLIST_DEFINITION     txLListDef;
    P716x_DAC_DMA_LLIST_DESCRIPTOR       txDmaDesc;

    // Set up DMA descriptor
    for ( k = 0; k < MOD->txDmaCount; k++ )
    {
        txLListDef.delay = 1;
        txLListDef.repeat = 1;
        txLListDef.length = TRXD_MAX_TX_SAMPLES - 1;                                  // Length in sample count minus one
        txLListDef.ramLength = TRXD_MAX_TX_SAMPLES;                                   // NOTE: Different for QDR memory
        txLListDef.ramOffset = k * TRXD_MAX_TX_SAMPLES;                               // Read data from the corresponding RAM offset
        txLListDef.continueImmed = P716x_DAC_OCTRL_LLIST_CONTINUE_WAIT_FOR_TRIG;      // Wait for trigger
        txLListDef.reserved = 0;

        if ( k == ( MOD->txDmaCount - 1 ) )
        {
            // The last link list continues to the first
            txLListDef.nextLinkDef = 0;
        }
        else
        {
            // Every link list continues to the next
            txLListDef.nextLinkDef = k + 1;
        }

        // Initialize the definition
        P716xInitDacOCtrlLList(&txLListDef, &MOD->p716xRegs, dacChan, k );
    }

    // Set up DMA descriptor
    for ( k = 0; k < MOD->txDmaCount; k++ )
    {
        if ( k < ( MOD->txDmaCount - 1 ) )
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
        //txDmaDesc.xferLength =  MOD->txBufSize;
        txDmaDesc.xferLength = TRXD_MAX_TX_SAMPLES * sizeof( RKInt16C );
        P716xSetDacDmaLListDescriptorAddress ( MOD->txDmaBuf [ k ].kernBuf, &txDmaDesc.mswAddress, &txDmaDesc.lswAddress );
        if ( MOD->systemPreferences->verbose > 2 )
        {
            RKLog ( ">%s - txDmaDesc.linkCtrlWord = 0x%08x", MOD->name, txDmaDesc.linkCtrlWord );
        }
        // Apply the descriptor parameters
        P716xInitDacDmaLListDescriptor ( &txDmaDesc, &MOD->p716xRegs, dacChan, k );
    }

    // Enable RAM Path
    P716xSetDacRamCtrlRamPathEnable ( MOD->p716xRegs.dacRegs [ dacChan ].ramControl, P716x_DAC_RAM_CTRL_RAM_PATH_ENABLE );
    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( ">%s DAC [%d] RAM path activated.", MOD->name, dacChan );
    }

    if ( ( status = P716xGetDacChanStatPwrMgmntAcquireType ( MOD->p716xRegs.dacRegs [ dacChan ].chanStatPowerMgmnt ) ) == P716x_DAC_CHAN_STAT_PWR_MGMNT_ACQ_TYPE_DDR )
    {
        P716xSetDacRamCtrlDDRDataDirection ( MOD->p716xRegs.dacRegs [dacChan].ramControl, P716x_DAC_RAM_CTRL_DDR_DATA_DIR_WRITE );
        // This is the delay following a trigger issued by the user.
        // By default, the Dac Output Gate delay is set to 0x30, which
        // works fine with QDR memory.  But for DDR memory, this value
        // needs to be higher
        //
        const unsigned int gate_delay = 0xFF;
        P716xSetDacOutGateDelayValue ( MOD->p716xRegs.dacRegs [ dacChan ].outGateDelay, gate_delay );
    }

    // Flush the CPU caches, DAC input FIFOs
    P716xDacFifoFlush ( &MOD->p716xRegs, dacChan );

    //  Clear all DAC interrupt flags
    P716xClearDacInterruptFlag ( MOD->p716xRegs.dacRegs [ dacChan ].interruptFlag, P716x_DAC_INTR_ALL );

    // Before DMA starts, confirm that the status is not set
    status = P716xGetDacInterruptFlag ( MOD->p716xRegs.dacRegs [ dacChan ].interruptFlag, P716x_DAC_INTR_CHAIN_END );
    if ( status != 0 )
    {
        MOD->exitCode = TRXD_EXIT_CODE_DAC_SET_TOO_EARLY;
        RKLog ( "%s ERROR. Premature DAC interrupt flag.", MOD->name );
        return moduleFree ( MOD );
    }

    gettimeofday ( &t0, NULL );

    // Start the DAC DMA
    P716xDacDmaStart ( &MOD->p716xRegs, dacChan );

    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( "%s Waiting for Chain-End flag %d", MOD->name, status );
    }
    k = 0;
    do
    {
        status = P716xGetDacInterruptFlag ( MOD->p716xRegs.dacRegs [ dacChan ].interruptFlag, P716x_DAC_INTR_CHAIN_END );
        BaseboardDelayuS ( 1000 );
        if ( k++ > 1000 )
        {
            RKLog( "%s I was stuck in the infinite loop #1.  %08x\n", MOD->name, *MOD->p716xRegs.dacRegs [ dacChan ].interruptFlag );
            break;
        }
    } while ( status != P716x_DAC_INTR_CHAIN_END );

    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( "%s Waiting for data transfer ...", MOD->name );
    }
    k = 0;
    do
    {
        status = P716xGetDacDmaStatus ( MOD->p716xRegs.dacRegs [ dacChan ].dmaStatus, P716x_DAC_DMA_STAT_ALL_DATA_RCV );
        BaseboardDelayuS ( 1000 );
        if ( k++ > 1000 )
        {
            RKLog( "%s I was stuck in the infinite loop #2.  %08x.\n", MOD->name, *MOD->p716xRegs.dacRegs [ dacChan ].dmaStatus );
            break;
        }
    } while ( status != P716x_DAC_DMA_STAT_ALL_DATA_RCV );

    gettimeofday ( &t1, NULL );

    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( ">%s DAC buffering: %.3f ms\n", MOD->name, timeval_delta ( t0, t1) * 1000.0 );
    }

    P716xDacDmaAbort( &MOD->p716xRegs, dacChan );

    // Derived expected returns for sanity checks
    MOD->expectedTxCaptureCount = TRXD_MAX_TX_SAMPLES * MOD->txDmaCount;

    status = P716xGetDacCaptCount ( MOD->p716xRegs.dacRegs [ dacChan ].ramCaptureCount );

    if ( status != MOD->expectedTxCaptureCount )
    {
        RKLog ( ">%s Warning. Capture count = %s / %s\n", MOD->name, RKIntegerToCommaStyleString ( status ), RKIntegerToCommaStyleString ( MOD->expectedTxCaptureCount ) );
        return 1;
    }
    else if ( MOD->systemPreferences->verbose )
    {
        RKLog ( ">%s Capture count = %s / %s\n", MOD->name, RKIntegerToCommaStyleString ( status ), RKIntegerToCommaStyleString ( MOD->expectedTxCaptureCount ) );
    }

    // Restore back to 'READ' direction
    if ( ( status = P716xGetDacChanStatPwrMgmntAcquireType ( MOD->p716xRegs.dacRegs [ dacChan ].chanStatPowerMgmnt ) ) == P716x_DAC_CHAN_STAT_PWR_MGMNT_ACQ_TYPE_DDR )
    {
        P716xSetDacRamCtrlDDRDataDirection ( MOD->p716xRegs.dacRegs [ dacChan ].ramControl, P716x_DAC_RAM_CTRL_DDR_DATA_DIR_READ );
    }

    // Set the tx counter to 0
    MOD->txTic = 0;

    // -------------------------------------------------- Clear and Sync --------------------------------------------------

    //P716xRegDump ( &MOD->p716xRegs, stderr );

    MOD->state |= ModuleStateTransmitterInitialized;

    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog ( "%s MOD->state = %08x\n", MOD->name, MOD->state );
    }

    return 0;
}

void startModule ( MODULE_RESRC *MOD )
{
    int i, k;

    if ( MOD->state & ModuleStateActive )
    {
        RKLog( "%s Warning. Module already active.\n", MOD->name );
        return;
    }

    if ( MOD->state & ModuleStateStayDeactivated )
    {
        RKLog( "%s Warning. Module has been marked to stay deactivated.\n", MOD->name );
        return;
    }

    for ( k = 0; k < NUM_RX; k++ )
    {
        pthread_mutex_init ( &MOD->rxMutex [ k ], NULL );
    }

    startDMAs ( MOD );

    sem_t *sem = sem_open ( SEMAPHORE_NAME, O_CREAT | O_EXCL, 0600, 0 );
    if ( sem == SEM_FAILED )
    {
        if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog ( ">%s Info. Semaphore %s exists. Try to remove and recreate.\n", MOD->name, SEMAPHORE_NAME );
        }
        if ( sem_unlink( SEMAPHORE_NAME ) )
        {
            RKLog ( ">%s Error. Unable to unlink semaphore %s.\n", MOD->name, SEMAPHORE_NAME );
        }
        // 2nd trial
        sem = sem_open ( SEMAPHORE_NAME, O_CREAT | O_EXCL, 0600, 0 );
        if ( sem == SEM_FAILED )
        {
            RKLog ( ">%s Error. Unable to remove then create semaphore %s\n", MOD->name, SEMAPHORE_NAME );
        }
        else if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog ( ">%s Info. Semaphore %s removed and recreated.\n", MOD->name, SEMAPHORE_NAME );
        }
    }
    MOD->semRx = sem;
    MOD->state |= ModuleStateActive;

    if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog( "%s MOD->state = 0x08%x\n", MOD->name, MOD->state );
    }

    if ( pthread_create ( &MOD->tidDataCollector, NULL, dataCollector, ( void * ) MOD ) > 0 )
    {
        RKLog ( "%s Error. Failed setting up <DataCollector>.\n", MOD->name );
    }

    int wait = 0;
    while ( wait++ < 50 && ( MOD->state & ModuleStateDataCollectorReady ) == 0 )
    {
        usleep ( 100000 );
    }
    if ( wait >= 50 )
    {
        RKLog( "%s Timeout during startup.\n", MOD->name );
    }

    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( "%s Start pulsing ...\n", MOD->name );
    }

    // Flush the data in the FIFOs between PCI and memory
    for ( k = 0; k < NUM_RX; k++ )
    {
        for ( i = 0; i < NUM_RX_DMA_BUFS; i++ )
        {
            PTK716X_DMASyncIo ( &MOD->rxDmaBuf[ k ] [ i ] );
            PTK716X_DMASyncIo ( &MOD->mdDmaBuf[ k ] [ i ] );
        }
    }
    BaseboardDelayuS ( 500 );

    startPulsing ( MOD );
}

void stopModule ( MODULE_RESRC *MOD )
{
    int i, k;

#ifdef DEBUG_HEAVY

    FILE *fid = fopen ( "dac5866-reg.txt", "w" );
    DAC5688RegDump ( ( unsigned int * ) MOD->p716xRegs.dacRegs [ dacChan ].serialAddr, fid );
    fclose ( fid );

#endif

    pthread_mutex_lock ( &MOD->mutex );

    if ( MOD->state & ModuleStateActive )
    {
        MOD->state |= ModuleStateDeactivating;
        pthread_mutex_unlock ( &MOD->mutex );
    }
    else if ( MOD->state & ModuleStateInitializing && MOD->state & ModuleStateWantInitialization )
    {
        MOD->state ^= ModuleStateWantInitialization;
        pthread_mutex_unlock ( &MOD->mutex );
        return;
    }
    else if ( MOD->state & ModuleStateDeactivating )
    {
        RKLog ( "%s Module is being deactivated ...\n", MOD->name );
        MOD->state |= ModuleStateStayDeactivated;
        pthread_mutex_unlock ( &MOD->mutex );
        return;
    }

    if ( MOD->state & ModuleStateActive )
    {
        RKLog ( "%s Stopping module ...\n", MOD->name );

        MOD->state ^= ModuleStateActive;

        // Post semaphore for dataCollector() to get out of sem_wait()
        sem_post( MOD->semRx );

        if ( pthread_join ( MOD->tidDataCollector, NULL ) )
        {
            RKLog( "%s Error. pthread_join() <DataCollector> error.  errno = %d.\n", MOD->name, errno );
        }
        else
        {
            memset( &MOD->tidDataCollector, 0, sizeof( pthread_t ) );
            RKLog( "%s <DataCollector> Stopped.\n", MOD->name );
        }

        if ( sem_unlink( SEMAPHORE_NAME ) )
        {
            RKLog( ">%s Error. Unable to unlink semaphore %s.\n", MOD->name, SEMAPHORE_NAME );
        }

        abortDMAs( MOD );

        for ( k = 0; k < NUM_RX; k++ )
        {
            pthread_mutex_destroy ( &MOD->rxMutex [ k ] );
        }

        RKLog("%s Stopped.\n", MOD->name);
    }
    else if ( MOD->systemPreferences->verbose > 1 )
    {
        RKLog( "%s Module is not running.\n", MOD->name );
    }

//    k = 0;
//    do {
//        usleep(50000);
//    }
//    while (MOD->state & ModuleStateDeactivating && k < 20);

    // Flush the data in the FIFOs between PCI and memory
    for ( k = 0; k < NUM_RX; k++ )
    {
        for ( i = 0; i < NUM_RX_DMA_BUFS; i++ )
        {
            PTK716X_DMASyncIo ( &MOD->rxDmaBuf[ k ] [ i ] );
            PTK716X_DMASyncIo ( &MOD->mdDmaBuf[ k ] [ i ] );
        }
    }
    BaseboardDelayuS ( 100 );

    stopPulsing ( MOD );
}

void startPulseMonitor ( MODULE_RESRC *MOD )
{
    MOD->state |= ModuleStatePulseMonitorActive;

    if ( pthread_create ( &MOD->tidPulseMonitor, NULL, pulseMonitor, ( void * ) MOD ) > 0 )
    {
        RKLog ( "%s Error. Failed starting <PulseMonitor>.\n", MOD->name );
    }
}

void stopPulseMonitor ( MODULE_RESRC *MOD )
{
    if ( MOD->state & ModuleStatePulseMonitorActive )
    {
        MOD->state ^= ModuleStatePulseMonitorActive;
        if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog ( ">%s Stopping pulse monitor ...\n", MOD->name );
        }
        if ( pthread_join ( MOD->tidPulseMonitor, NULL ) )
        {
            RKLog( "%s Error. pthread_join() <PulseMonitor> error.  errno = %d.\n", MOD->name, errno );
        }
        else
        {
            memset( &MOD->tidPulseMonitor, 0, sizeof( pthread_t ) );
            RKLog( ">%s <PulseMonitor> Stopped.\n", MOD->name );
        }
    }
    else
    {
        RKLog( ">%s Pulse monitor is not running.\n", MOD->name );
    }
}

void startBoardMonitor ( MODULE_RESRC *MOD )
{
    MOD->state |= ModuleStateBoardMonitorActive;

    if ( pthread_create ( &MOD->tidBoardMonitor, NULL, boardMonitor, ( void * ) MOD ) > 0 )
    {
        RKLog ( "%s Error. Failed starting <BoardMonitor>.\n", MOD->name );
    }
    while ( ( MOD->state & ModuleStateBoardMonitorReady ) == 0 )
    {
        usleep(10000);
    }
}

void stopBoardMonitor ( MODULE_RESRC *MOD )
{
    if ( MOD->state & ModuleStateBoardMonitorActive )
    {
        MOD->state ^= ModuleStateBoardMonitorActive;
        if ( MOD->systemPreferences->verbose > 1 )
        {
            RKLog ( ">%s Stopping board monitor ...\n", MOD->name );
        }
        if ( pthread_join ( MOD->tidBoardMonitor, NULL ) )
        {
            RKLog( "%s Error. pthread_join() <BoardMonitor> error.  errno = %d.\n", MOD->name, errno );
        }
        else
        {
            memset( &MOD->tidBoardMonitor, 0, sizeof( pthread_t ) );
            RKLog( ">%s <BoardMonitor> Stopped.\n", MOD->name );
        }
    }
    else
    {
        RKLog( ">%s Board monitor is not running.\n", MOD->name );
    }
}

#pragma mark - Debugging

void regDump ( MODULE_RESRC *MOD )
{
    int k;
    struct timeval currentTime;
    time_t time;
    char filename[256];

    gettimeofday ( &currentTime, NULL );
    time = ( time_t ) currentTime.tv_sec;
    k = sprintf ( filename, "reg-" );
    k += strftime ( filename + k, 16, "%Y%m%d-%H%M%S", gmtime ( &time ) );
    k += sprintf ( filename + k, ".txt" );
    FILE *fid = fopen ( filename, "w" );
    P716xRegDump( &MOD->p716xRegs, fid );
    fclose ( fid );
}

#pragma mark - Trigger Module

// ----------------------------------------------------------------------------------------------------

void setPRT ( MODULE_RESRC *MOD, const double period )
{
    return setDualPRT ( MOD, period, period );
}

void setDualPRT ( MODULE_RESRC *MOD, const double period1, const double period2 )
{
    // Set the FPGA registers, which seem to prefer multiples of bla (still figureing this out).
    const uint32_t count1 = ( uint32_t ) round ( MOD->p716xGlobalParams.brdClkFreq * period1 / 16.0 ) * 16;
    const uint32_t count2 = ( uint32_t ) round ( MOD->p716xGlobalParams.brdClkFreq * period2 / 16.0 ) * 16;
    MOD->trig->prt_1 = count1;
    MOD->trig->prt_2 = count2;
    // Keep a local copy
    MOD->prt_1 = (double) count1 / MOD->p716xGlobalParams.brdClkFreq;
    MOD->prt_2 = (double) count2 / MOD->p716xGlobalParams.brdClkFreq;
    if ( MOD->systemPreferences->verbose )
    {
        if ( count1 != count2 )
        {
            RKLog( "%s PRF_1 = " UNDERLINE ( "%s Hz) " ) " (%s)   PRF_2 = " UNDERLINE ( "%s Hz" ) " (%s)\n",
                  MOD->name,
                  RKFloatToCommaStyleString ( 1.0 / MOD->prt_1 ), RKIntegerToCommaStyleString ( count1 ),
                  RKFloatToCommaStyleString ( 1.0 / MOD->prt_2 ), RKIntegerToCommaStyleString ( count2 ) );
        }
        else
        {
            RKLog( "%s PRF = " UNDERLINE ( "%s Hz" ) " (FPGA count = %s)\n",
                  MOD->name,
                  RKFloatToCommaStyleString ( 1.0 / MOD->prt_1 ), RKIntegerToCommaStyleString ( count1 ) );
        }
    }
    MOD->rxGateCount = MIN ( MOD->prt_1, MOD->prt_2 ) * MOD->p716xGlobalParams.clockAFreq / MOD->systemPreferences->ddcDecimation - 8 * MOD->systemPreferences->ddcDecimation;
    MOD->rxGateCount = MIN ( MOD->rxGateCount, MOD->maxRxGateCount );
    RKLog( "%s Maximum sample count = " UNDERLINE ( "%s" ) "\n", MOD->name, RKIntegerToCommaStyleString ( MOD->rxGateCount ) );
    trigModuleUpdate ( MOD->trig );
    // Update RadarKit if the radar is live
    if ( MOD->radar->active )
    {
        RKAddConfig( MOD->radar, RKConfigKeyPRF, ( RKFloat ) ( 1.0 / MOD->prt_1 ), RKConfigKeyNull );
    }
}

void setPRTByCount ( MODULE_RESRC *MOD, const uint32_t count )
{
    return setDualPRTByCount ( MOD, count, count );
}

void setDualPRTByCount ( MODULE_RESRC *MOD, const uint32_t count1, const uint32_t count2 )
{
    MOD->trig->prt_1 = count1;
    MOD->trig->prt_2 = count2;
    MOD->prt_1 = (double) count1 / MOD->p716xGlobalParams.brdClkFreq;
    MOD->prt_2 = (double) count2 / MOD->p716xGlobalParams.brdClkFreq;
    if ( MOD->systemPreferences->verbose )
    {
        if ( count1 != count2 )
        {
            RKLog ( "%s PRC_1 = %s (" UNDERLINE ( "%s Hz" ) ")   PRC_2 = %s " UNDERLINE ( "%s Hz" ) "\n",
                   MOD->name,
                   RKFloatToCommaStyleString ( count1 ), RKFloatToCommaStyleString ( 1.0 / MOD->prt_1 ),
                   RKFloatToCommaStyleString ( count2 ), RKFloatToCommaStyleString ( 1.0 / MOD->prt_2 ) );
        }
        else
        {
            RKLog ( "%s PRC = %s (" UNDERLINE ( "%s Hz" ) ")\n",
                   MOD->name,
                   RKFloatToCommaStyleString ( count1 ), RKFloatToCommaStyleString ( 1.0 / MOD->prt_1 ) );
        }

    }
    MOD->rxGateCount = MIN ( MOD->prt_1, MOD->prt_2 ) * MOD->p716xGlobalParams.clockAFreq / MOD->systemPreferences->ddcDecimation - 8 * MOD->systemPreferences->ddcDecimation;
    MOD->rxGateCount = MIN ( MOD->rxGateCount, MOD->maxRxGateCount );
    RKLog( "%s Maximum sample count = " UNDERLINE ( "%s" ) "\n", MOD->name, RKIntegerToCommaStyleString ( MOD->rxGateCount ) );
    trigModuleUpdate ( MOD->trig );
    // Update RadarKit if the radar is live
    if ( MOD->radar->active )
    {
        RKAddConfig( MOD->radar, RKConfigKeyPRF, ( RKFloat ) ( 1.0 / MOD->prt_1 ), RKConfigKeyNull );
    }
}

void startPulsing ( MODULE_RESRC *MOD )
{
    if ( ! ( MOD->state & ModuleStatePulsing ) )
    {
        MOD->state |= ModuleStatePulsing;
    }
    else
    {
        RKLog( "%s Module is already pulsing.\n", MOD->name );
    }
    trigModuleStart ( MOD->trig );
    MOD->expectPulses = true;
}

void stopPulsing ( MODULE_RESRC *MOD )
{
    if ( MOD->state & ModuleStatePulsing )
    {
        MOD->state &= ~ModuleStatePulsing;
    }
    else
    {
        RKLog( "%s Module does not seem to be pulsing.\n", MOD->name );
    }
    trigModuleStop ( MOD->trig );
    MOD->expectPulses = false;
}

void disableTransmitTriggers ( MODULE_RESRC *MOD )
{
    unsigned int mask = ( 1 << TRIG_PORT_TX )
    | MOD->systemPreferences->triggerLNASwitchMask
    | MOD->systemPreferences->triggerHPASwitchMask
    | MOD->systemPreferences->triggerRXSwitchMask;
    trigModuleMaskedDisable ( MOD->trig, mask );
}

void enableTransmitTriggers ( MODULE_RESRC *MOD )
{
    unsigned int mask = TRIG_ENABLE_ALL;
    trigModuleMaskedEnable ( MOD->trig, mask );
}

void toggleTransmitTriggers ( MODULE_RESRC *MOD )
{
    unsigned int mask = ( 1 << TRIG_PORT_TX )
    | MOD->systemPreferences->triggerLNASwitchMask
    | MOD->systemPreferences->triggerHPASwitchMask
    | MOD->systemPreferences->triggerRXSwitchMask;
    trigModuleMaskedToggle ( MOD->trig, mask );
}

void disableTransmitTriggersExceptHPA ( MODULE_RESRC *MOD )
{
    unsigned int mask = ( 1 << TRIG_PORT_TX )
    | MOD->systemPreferences->triggerLNASwitchMask
    | MOD->systemPreferences->triggerRXSwitchMask;
    trigModuleMaskedToggle ( MOD->trig, mask );
}

void updateTriggerInversionFlags ( MODULE_RESRC *MOD )
{
    int i;
    uint32_t mask = 0;
    for (i = 0; i < TRIG_COUNT; i++) {
        mask |=  ( ( 1 && MOD->systemPreferences->triggerInverse [ i ] ) << i );
    }
    RKLog ( "%s %s\n", MOD->name, RKVariableInString ( "InverseMask", &mask, RKValueTypeUInt32InHex ) );
    //trigModuleMaskedInvert ( MOD->trig, mask );
}

void enableDAC ( MODULE_RESRC *MOD )
{
    trigModuleEnablePort ( MOD->trig, TRIG_PORT_TX );
}

void disableDAC ( MODULE_RESRC *MOD )
{
    trigModuleDisablePort ( MOD->trig, TRIG_PORT_TX );
}

bool isTransmitTriggerEnabled ( MODULE_RESRC *MOD )
{
    return trigModuleIsTxEnabled ( MOD->trig );
}

#pragma mark - Waveform

// This function should follow by txInit()
int loadWaveform ( MODULE_RESRC *MOD, RKWaveform *waveform )
{
    int j, k;

    // Remember: Number of hops is limited by NUM_TX_DMA_BUFS
    if ( waveform->count > NUM_TX_DMA_BUFS )
    {
        RKLog ( "%s Error. Cannot fit %d waveforms in TX buffer.\n", MOD->name );
        //MOD->exitCode = TRXD_EXIT_CODE_TOO_MANY_WAVEFORMS;
        //return moduleFree ( MOD );
        return 1;
    }

    // (2 x int16_t) = (RKInt16C) = (4 bytes) per I/Q samples
    MOD->txGateCount = min ( waveform->depth, MOD->maxRxGateCount * MOD->systemPreferences->ddcDecimation );
    RKLog ( "%s Waveform depth = %s samples.  Setting txGateCount = %s samples.\n",
        MOD->name, RKIntegerToCommaStyleString ( waveform->depth ), RKIntegerToCommaStyleString ( MOD->txGateCount ) );

    MOD->txBufSize = MOD->txGateCount * sizeof( RKInt16C );
    MOD->rxTxGateCount = MOD->txGateCount * MOD->p716xGlobalParams.clockAFreq / MOD->p716xGlobalParams.clockBFreq / MOD->systemPreferences->ddcDecimation;

    float pulseWidthInSeconds = ( float ) MOD->txGateCount / MOD->p716xGlobalParams.clockBFreq;
    float pulseWidthInKilometers = ( float ) MOD->txGateCount * 1.5e5f / MOD->p716xGlobalParams.clockBFreq;
    float dutyCycle = pulseWidthInSeconds / MIN(MOD->prt_1, MOD->prt_2 );
    if ( MOD->systemPreferences->verbose )
    {
        RKLog ( "%s Expected pulsewidth = " UNDERLINE ( "%.2f us" ) " / " UNDERLINE ( "%.2f km" ) "\n",
              MOD->name, 1.0e6f * pulseWidthInSeconds, pulseWidthInKilometers );
        RKLog ( ">%s Buffer usage = " UNDERLINE ( "%.2f %" ) " (pwn = %s / %s)\n",
              MOD->name, ( float ) MOD->txGateCount / TRXD_MAX_TX_SAMPLES * 100.0f, RKIntegerToCommaStyleString ( MOD->txGateCount ), RKIntegerToCommaStyleString ( TRXD_MAX_TX_SAMPLES ) );
        RKLog ( ">%s Loop-back TX sample count = %s\n", MOD->name, RKIntegerToCommaStyleString ( MOD->rxTxGateCount ) );
    }

    if ( pulseWidthInSeconds > MOD->systemPreferences->maximumPulsewidth )
    {
        RKLog ( "%s Error. Waveform pulsewidth exceeds the limit.  %.2f us > %.2f us limit.\n", MOD->name, 1.0e6 * pulseWidthInSeconds, 1.0e6f * MOD->systemPreferences->maximumPulsewidth );
        RKLog ( "%s Error. Waveform not loaded.\n", MOD->name );
        return 2;
    }

    // Convert samples to the required format
    for ( j = 0; j < waveform->count; j++ )
    {
        #ifdef _DEBUG_RECORDED_SAMPLES_
        for ( int m = 0; m < 10; m++ ) {
            printf("TRANSCEIVER: iSamples[%d] = %d / %d\n", j, waveform->iSamples [ j ][ m ].i, waveform->iSamples [ j ][ m ].q);
        }
        #endif
        waveform->iSamples [ j ][ 0 ].i = 0;
        waveform->iSamples [ j ][ 0 ].q = 0;
        memset ( MOD->txDmaBuf [ j ].usrBuf, 0, TRXD_MAX_TX_SAMPLES * sizeof ( RKInt16C ) );
        memcpy ( MOD->txDmaBuf [ j ].usrBuf, waveform->iSamples [ j ], waveform->depth * sizeof ( RKInt16C ) );
    }
    MOD->txDmaCount = waveform->count;

    // Set the external triggers to match the pulse width
    for ( j = 0; j < 8; j++ )
    {
        MOD->trig->port [ j ].width = MOD->txGateCount + MOD->triggerPadding [ j ];
    }

    if ( dutyCycle > MOD->systemPreferences->maximumDutyCycle  )
    {
        double newPRT = pulseWidthInSeconds / MOD->systemPreferences->maximumDutyCycle;
        double newPRF = round ( 0.01 / newPRT ) * 100.0;
        newPRT = 1.0 / newPRF;
        RKLog( "%s Warning. PRF lowered to %s Hz", MOD->name, RKIntegerToCommaStyleString ( ( long ) round ( 1.0 / newPRT ) ) );
        setPRT( MOD, newPRT );
    }
    else
    {
        trigModuleUpdate ( MOD->trig );
    }

    return 0;
}

// This function should follow by setPRT(), txInit() and rxInit()
int makeHops ( MODULE_RESRC *MOD, const double bandwidth, const double pulsewidth, const int count )
{
    int j, k;
    RKInt16C v;

    const int pwn = ceil ( pulsewidth * MOD->fs_dac );

    RKWaveform *waveform = RKWaveformInitWithCountAndDepth ( count <= 1 ? 1 : 2 * count, pwn );

    // Make a waveform for DAC
    if ( MOD->systemPreferences->useDigitalUpConverter )
    {
        RKWaveformFrequencyHops ( waveform, MOD->p716xGlobalParams.clockAFreq, 0.0, bandwidth );

        for ( j = 0; j < waveform->count; j++ )
        {
            RKComplex *s = waveform->samples [ j ];
            for ( k = 0; k < waveform->depth; k++ )
            {
                s->q = -s->q;
                s++;
            }
        }
    }
    else
    {
        RKWaveformFrequencyHops ( waveform, MOD->p716xGlobalParams.clockAFreq, 1.0e6 * MOD->systemPreferences->intermediateFrequencyMHz, bandwidth );
    }

    // Override the names generated by RadarKit
    if ( bandwidth == 0.0 )
    {
        if ( pulsewidth < 1.0e-6 )
        {
            sprintf ( waveform->name, "s%.1f", 0.1 * round ( 10.0e6 * pulsewidth ) );
        }
        else if ( fmod ( 1.0e6 * pulsewidth, 1.0 ) < 0.1 )
        {
            sprintf ( waveform->name, "s%02.0f", 1.0e6 * pulsewidth );
        }
        else
        {
            sprintf ( waveform->name, "s%04.1f", 1.0e6 * pulsewidth );
        }
    }

    // Load to Pentek board
    int r = loadWaveform ( MOD, waveform );
    if ( r != 0 )
    {
        return 1;
    }

    // Derive match filter: The rate of DAC to ADC is MOD->systemPreferences->ddcDecimation; we must decimate the transmit waveform to get the match filter waveform
    if ( !MOD->systemPreferences->useDigitalUpConverter )
    {
        RKWaveformDownConvert ( waveform );
    }
    RKWaveformDecimate ( waveform, MOD->systemPreferences->ddcDecimation );
    applyWaveformProcessingMode ( MOD->radar, MOD->systemPreferences, waveform, waveform->name );
    RKSetWaveform ( MOD->radar, waveform );

    RKWaveformFree ( waveform );
    return 0;
}

int makeLFM ( MODULE_RESRC *MOD, const double bandwidth, const double pulsewidth, const int flag )
{
    int j, k;
    RKInt16C v;

    const int pwn = ceil ( pulsewidth * MOD->fs_dac );

    RKWaveform *waveform = RKWaveformInitWithCountAndDepth ( 1, pwn );

    // Q: Is there different convention when using digital up converter?

    if ( MOD->systemPreferences->useDigitalUpConverter )
    {
        RKLog( "%s LFM   fs = %.2f MHz   fc %.2f MHz   bw %.2f MHz   pw = %d -> %d\n", MOD->name,
            1.0e-6 * (float)MOD->p716xGlobalParams.clockAFreq, -0.5e-6 * (float)bandwidth, 1.0e-6 * (float)bandwidth, pwn, pwn / MOD->systemPreferences->ddcDecimation );
        // RKWaveformLinearFrequencyModulation ( waveform, MOD->p716xGlobalParams.clockAFreq, -0.5 * bandwidth, bandwidth );
        RKWaveformLinearFrequencyModulation ( waveform, MOD->p716xGlobalParams.clockAFreq, 0.5 * bandwidth, -bandwidth );

        for ( j = 0; j < waveform->count; j++ )
        {
            RKComplex *s = waveform->samples [ j ];
            for ( k = 0; k < waveform->depth; k++ )
            {
                s->q = -s->q;
                s++;
            }
        }
    }
    else
    {
        RKWaveformLinearFrequencyModulation ( waveform, MOD->p716xGlobalParams.clockAFreq, 1.0e6 * MOD->systemPreferences->intermediateFrequencyMHz - 0.5 * bandwidth, bandwidth );
    }
    RKWaveformApplyWindow ( waveform, RKWindowTypeTukey, 0.05f );

    // Load to Pentek board
    int r = loadWaveform ( MOD, waveform );
    if ( r != 0 )
    {
        return 1;
    }

   RKWaveformApplyWindow ( waveform, RKWindowTypeHamming );
   RKWaveformNormalizeNoiseGain ( waveform );

    // Derive match filter: The rate of DAC to ADC is MOD->systemPreferences->ddcDecimation; we must decimate the transmit waveform to get the match filter waveform
    if ( !MOD->systemPreferences->useDigitalUpConverter )
    {
        RKWaveformDownConvert ( waveform );
    }
    RKWaveformDecimate ( waveform, MOD->systemPreferences->ddcDecimation );
    applyWaveformProcessingMode ( MOD->radar, MOD->systemPreferences, waveform, waveform->name );
    RKSetWaveform ( MOD->radar, waveform );

    RKWaveformFree ( waveform );
    return 0;
}

int makeWaveformX ( MODULE_RESRC *MOD )
{
    RKWaveform *waveform = NULL;
    if ( MOD->systemPreferences->useDigitalUpConverter )
    {
        // Something that generates TFM around baseband, fc = 0.0
         waveform = RKWaveformInitAsTimeFrequencyMultiplexing ( MOD->p716xGlobalParams.clockAFreq, 0.0, 4.0e6, 50.0e-6f );
    }
    else
    {
        // Somethign that generates TFM around IF
         waveform = RKWaveformInitAsTimeFrequencyMultiplexing ( MOD->p716xGlobalParams.clockAFreq, 1.0e6 * MOD->systemPreferences->intermediateFrequencyMHz, 4.0e6, 50.0e-6f );
    }
    // Load to Pentek board
    if (waveform)
    {
        int r = loadWaveform ( MOD, waveform );
        if ( r != 0 )
        {
            return 1;
        }
    }
    else
    {
        RKLog ( "%s Unable to generate waveform.\n", MOD->name );
        return 1;
    }

    // Derive match filter: The rate of DAC to ADC is MOD->systemPreferences->ddcDecimation; we must decimate the transmit waveform to get the match filter waveform
    if ( !MOD->systemPreferences->useDigitalUpConverter )
    {
        RKWaveformDownConvert ( waveform );
    }
    RKWaveformDecimate ( waveform, MOD->systemPreferences->ddcDecimation );
    applyWaveformProcessingMode ( MOD->radar, MOD->systemPreferences, waveform, waveform->name );
    RKSetWaveform ( MOD->radar, waveform );
    RKWaveformFree ( waveform );
    return 0;
}

//
// Set the transceiver to transmit waveforms using a naming conventions of:
// TBBHHWWW, where T = type, BB = bandwidth, HH = hop count, WWW = pulsewidth
//
// Type:
// H - hops
// S - single-tone rectangular
// e.g.,
//       h4011 - 40-MHz bandwidth over 11 hops using 1-us pulses
//
int transmitWaveform ( MODULE_RESRC *MOD, const char *name )
{
    char bb [ 3 ], hh [ 3 ];
    int r, hops;
    double bandwidth, pulsewidth;

    // strncpy does not insert '\0'
    bb [ 2 ] = '\0';
    hh [ 2 ] = '\0';

    if ( name [ 0 ] != 'h' &&
         name [ 0 ] != 'w' &&
         name [ 0 ] != 's' &&
         name [ 0 ] != 'q' &&
         name [ 0 ] != 'x')
    {
        return transmitWaveformFromFile ( MOD, name );
    }
    if ( ( name [0] == 'h' && ( name [ 1 ] < '0' || name [ 1 ] > '9' ) ) ||
         ( name [0] == 'w' && ( name [ 1 ] < '0' || name [ 1 ] > '9' ) ) ||
         ( name [0] == 's' && ( name [ 1 ] < '0' || name [ 1 ] > '9' ) ) ||
         ( name [0] == 'q' && ( name [ 1 ] < '0' || name [ 1 ] > '9' ) ) ||
         ( name [0] == 'x' && strlen(name) > 1 ) )  {
        return transmitWaveformFromFile ( MOD, name );
    }

    if ( MOD->state & ModuleStateActive )
    {
        stopModule ( MOD );
    }

    if (name [ 0 ] == 'h')
    {
        // Hop type
        strncpy( bb, name + 1, 2 );          // [BB]
        strncpy( hh, name + 3, 2 );          // [HH]
        bandwidth = atof ( bb );             // bandwidth
        hops = atoi ( hh );                  // number of hops
        if ( name [ 5 ] != '\0' )
        {
            pulsewidth = atof ( name + 5 );  // pulsewidth
        }
        else
        {
            pulsewidth = 0.5;
        }
        r = makeHops ( MOD, 1.0e6 * bandwidth, 1.0e-6 * pulsewidth, hops );
        if (r)
        {
            RKLog ( "%s Waveform unchanged.\n", MOD->name );
            sprintf ( MOD->response, "NAK. Waveform unchanged." RKEOL );
        }
        else
        {
            RKLog ( "%s Waveform '%s' --> Frequency Hopping %.0f MHz in %d hops %.1f us\n", MOD->name, name, bandwidth, hops, pulsewidth );
            sprintf ( MOD->response, "ACK. Waveform '%s' --> %.0f MHz / %d hops %.1f us." RKEOL, name, bandwidth, hops, pulsewidth );
        }
    }
    else if ( name [ 0 ] == 'w' )
    {
        // Windowed LFM
    }
    else if ( name [ 0 ] == 's' )
    {
        // Rectangular Single Tone
        if ( name [ 1 ] != '\0' )
        {
            pulsewidth = atof ( name + 1 );  // pulsewidth
        }
        else
        {
            pulsewidth = 0.5;
        }
        r = makeHops ( MOD, 0.0f, 1.0e-6 * pulsewidth, 1 );
        if (r)
        {
            RKLog ( "%s Waveform unchanged.\n", MOD->name );
            sprintf ( MOD->response, "NAK. Waveform unchanged." RKEOL );
        }
        else
        {
            RKLog ( "%s Waveform '%s' --> Single Tone %.1f us\n", MOD->name, name, pulsewidth );
            sprintf ( MOD->response, "ACK. Waveform '%s' --> %.1f us." RKEOL, name, pulsewidth );
        }
    }
    else if ( name [ 0 ] == 'q' )
    {
        // Linear frequency modulation
        strncpy( bb, name + 1, 2 );            // [BB]
        bandwidth = atof ( bb );               // bandwidth
        if ( name [ 3 ] != '\0' )
        {
            pulsewidth = atof ( name + 3 );    // pulsewidth
        }
        else
        {
            pulsewidth = 1.0;
        }
        r = makeLFM ( MOD, 1.0e6 * bandwidth, 1.0e-6 * pulsewidth, 0 );
        if (r)
        {
            RKLog ( "%s Waveform unchanged.\n", MOD->name );
            sprintf ( MOD->response, "NAK. Waveform unchanged." RKEOL );
        }
        else
        {
            RKLog ( "%s Waveform '%s' --> Linear Frequency Modulation  %.1f MHz %.1f us\n", MOD->name, name, bandwidth, pulsewidth );
            sprintf ( MOD->response, "ACK. Waveform '%s' --> %.1f MHz %.1f us." RKEOL, name, bandwidth, pulsewidth );
        }
    }
    else if ( name [ 0 ] == 'x' )
    {
        // TFM
        r = makeWaveformX ( MOD );
        if (r)
        {
            RKLog ( "%s Waveform unchanged.\n", MOD->name );
            sprintf ( MOD->response, "NAK. Waveform unchanged." RKEOL );
        }
        else
        {
            RKLog ( "%s Waveform X - TFM\n", MOD->name );
            sprintf ( MOD->response, "ACK. Waveform X." RKEOL );
        }
    }
    else
    {
        RKLog ( "%s I don't know how did you get here." RKEOL );
    }
    txInitWithRetry ( MOD );
    rxInit ( MOD );
    startModule ( MOD );
    return 0;
}

//
// Set the transceiver to transmit waveforms from a file
// Leading "owm*" names (e.g. "owm95ecob") automatically activate OWM-PPC + RKPulsePairOWM
// via applyWaveformProcessingMode(), while other file waveforms (e.g. "o95", "ofm") use
// the standard configured compressor and moment processor.
//
int transmitWaveformFromFile ( MODULE_RESRC *MOD, const char *name )
{
    int r;
    char file [ 256 ];
    double pulsewidth;
    sprintf( file, "data/waveform/%s.rkwav", name );

    RKWaveform *fileWaveform = RKWaveformInitFromFile ( file );
    if ( !fileWaveform )
    {
        RKLog ( "%s Waveform '%s' not found.\n", MOD->name, name );
        sprintf ( MOD->response, "NAK. Waveform '%s' not found." RKEOL, name );
        return 1;
    }

    if ( MOD->state & ModuleStateActive )
    {
        stopModule ( MOD );
    }

    r = loadWaveform ( MOD, fileWaveform );
    if ( r != 0 )
    {
        RKLog ( "%s Waveform unchanged.\n", MOD->name );
        sprintf ( MOD->response, "NAK. Waveform unchanged." RKEOL );
        RKWaveformFree ( fileWaveform );
        return 1;
    }
    if ( !MOD->systemPreferences->useDigitalUpConverter )
    {
        RKWaveformDownConvert ( fileWaveform );
    }
    RKWaveformDecimate ( fileWaveform, MOD->systemPreferences->ddcDecimation );
    r = applyWaveformProcessingMode ( MOD->radar, MOD->systemPreferences, fileWaveform, name );
    if ( r != RKResultSuccess )
    {
        RKLog ( "%s Waveform '%s' processing mode setup failed (r = %d).\n", MOD->name, name, r );
        sprintf ( MOD->response, "NAK. Waveform '%s' processing mode failed." RKEOL, name );
        RKWaveformFree ( fileWaveform );
        return 1;
    }
    RKSetWaveform ( MOD->radar, fileWaveform );
    pulsewidth = fileWaveform->depth / MOD->p716xGlobalParams.clockBFreq * MOD->systemPreferences->ddcDecimation * 1.0e6;
    RKLog ( "%s Waveform '%s' --> %.1f us (%d)\n", MOD->name, name, pulsewidth, fileWaveform->depth );
    sprintf ( MOD->response, "ACK. Waveform '%s' --> %.1f us." RKEOL, name, pulsewidth );
    RKWaveformFree ( fileWaveform );

    txInitWithRetry ( MOD );
    rxInit ( MOD );
    startModule ( MOD );
    return 0;
}
