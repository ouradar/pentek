#include "trxd.h"

// include some outside functions
#include "trxd_fn.c"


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
    
    if ( MOD->verb )
    {
        RKLog( "Expected pulsewidth = %.2f us\n", ( float )ii * 0.5e6f / MOD->p716xGlobalParams.brdClkFreq );
    }
    
    for ( ; ii < MOD->txBufSize; ii++ )
    {
        *sample++ = 0;
    }
    
    if ( MOD->verb )
    {
        RKLog( "Total buffer width = %.2f ms\n", ( float )MOD->txBufSize * 0.5e3f / MOD->p716xGlobalParams.brdClkFreq );
    }

    return 0;
}



/**************************************************************************/

int main( int argc, char **argv )
{
    DWORD                status           = PTK716X_STATUS_OK;
    MODULE_RESRC        *MOD              = NULL;

    int                  ret;

    
    // -------------------------------------------------- alloc --------------------------------------------------

    ret = moduleAlloc( &MOD );
    
    if ( ret ) {
        return ret;
    }

    // -------------------------------------------------- init  --------------------------------------------------
    
    ret = moduleInit( MOD );
    
    if ( ret ) {
        return ret;
    }

    // -------------------------------------------------- body ---------------------------------------------------
    
    int i;

//    for ( i = 0; i < NUM_RX; i++ ) {
//        RKLog( "Starting ADC DMA[%d] ...", i );
//        P716xAdcDmaStart( &MOD->p716xRegs, P716x_ADC1 + i );
//    }

//    i = 0;
//    RKLog( "Starting DAC DMA ..." );
//    P716xDacDmaStart( &MOD->p716xRegs, P716x_DAC1 + i );

    BaseboardDelayuS( 1000 );

    // -------------------------------------------- other threads ------------------------------------------------
    
    pthread_t tid;
    
    ret = pthread_create( &tid, NULL, boardBusMonitor, ( void * )MOD );
    if ( ret ) {
        RKLog( "Error setting up sync bus monitor.\n" );
    }
    
    ret = pthread_create( &tid, NULL, dataCollector, ( void * )MOD );
    if ( ret ) {
        RKLog( "Error setting up data collector.\n" );
    }
    
    RKLog( "Wait until dataCollector() is ready to fire ..." );
    sem_wait( &MOD->semHead );
    
    // fire the gate --------------------------------------------------------------------
    
//    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE );
//    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_ACTIVE );

    
    usleep(1000);
    
//    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
//    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_INACTIVE );
//
//    usleep(1000);
//
//    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE );
//    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_ACTIVE );

    RKLog( "Pulse A" );
    P716xPulseGenerate( MOD->p716xRegs.gateAGenerate );
//    P716xPulseGenerate( MOD->p716xRegs.gateBGenerate );

#ifdef DEBUG_HEAVY
    
//    FILE *fid = fopen( "dac5866-reg.txt", "w" );
//    DAC5688RegDump( ( unsigned int * )MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, fid );
//    fclose( fid );
    
#endif
    
 
    // --------------------------------------------------   --------------------------------------------------
    
    struct timespec ts = {1, 0};
    
    i = 0;
    while ( ! PTKIFC_Kbhit() && MOD->loopCount > 0 )
    {
        if ( clock_gettime( CLOCK_REALTIME, &ts ) == -1 ) {
            fprintf( stderr, "Error in clock_gettime().\n" );
        }
        ts.tv_sec += 1;

        i = sem_timedwait( &MOD->semHead, &ts );
        
        if ( i < 0 && errno != ETIMEDOUT ) {
            fprintf( stderr, "Error in sem_timedwait().  i = %d / %d\n", i, errno );
            sleep( 1 );
        }
    }
    
    MOD->active = 0;
    
    // stop the gate --------------------------------------------------------------------

    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );
    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_INACTIVE );

    // done
    return exitHandler( MOD );
    
}
