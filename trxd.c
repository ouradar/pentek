#include "trxd.h"

// include some outside functions
#include "trxd_fn.c"
#include "trxd_trig.c"

int loadWaveform( MODULE_RESRC *MOD )
{
    // Convert samples to the required format
    
    // generate channel-packed IQ data
    int ii = 0;
    float m, t;
    //int16_t *sample = ( int16_t * )MOD->txDmaBuf[ 0 ].usrBuf;
    
    const int txBufLength = MOD->txBufSize >> 2; // 2 x int16_t per I/Q samples
    const int pwn = min( 41000, txBufLength );
    
    if ( MOD->verb )
    {
        RKLog( "Expected pulsewidth = %.2f us   (pwn = %d / %d)\n", ( float )pwn * 0.5e6f / MOD->p716xGlobalParams.brdClkFreq, pwn, txBufLength );
    }
    
    
    int16_t *localBuff = ( int16_t *)malloc( MOD->txBufSize );
    int16_t *sample = localBuff;
    
    // emulate < 100% duty cycle
    const float chirpRate = 0.001f;
    for ( ii = 0; ii < pwn; ii++ )
    {
        t = ( float )ii * 0.0001f;
        m = ( float )( ii + 5000 ) * chirpRate * M_PI;

        // I / Q
        *sample++ = ( int16_t )( roundf( 32000.0f * cosf( m * t ) ) );
        *sample++ = ( int16_t )( roundf( 32000.0f * sinf( m * t ) ) );
    }
    
    for ( ; ii < txBufLength; ii++ )
    {
        *sample++ = 0;
        *sample++ = 0;
    }

    for ( ii = 0; ii < NUM_TX_DMA_BUFS; ii += 2 ) {
        memcpy( MOD->txDmaBuf[ ii ].usrBuf, localBuff, MOD->txBufSize );
        PTK716X_DMASyncCpu( &MOD->txDmaBuf[ ii ] );
    }
    
    // Now we scale the samples
    sample = localBuff;
    for ( ii = 0; ii < pwn; ii++ )
    {
        *sample++ >>= 1;
        *sample++ >>= 1;
    }
    for ( ii = 1; ii < NUM_TX_DMA_BUFS; ii += 2 )
    {
        memcpy( MOD->txDmaBuf[ ii ].usrBuf, localBuff, MOD->txBufSize );
        PTK716X_DMASyncCpu( &MOD->txDmaBuf[ ii ] );
    }

    free(localBuff);
    
//    // 2nd buffer
//    sample = ( int16_t * )MOD->txDmaBuf[ 1 ].usrBuf;
//    for ( ii = 0; ii < pwn; ii++ ) {
//        //t = ( float )(pwn - ii) * 0.0001f;
//        t = ( float )ii * 0.0001f;
//        m = ( float )ii * chirpRate * M_PI;
//        // I / Q
//        *sample++ = ( int16_t )( roundf( 15000.0f * cosf( m * t ) ) );
//        *sample++ = ( int16_t )( roundf( 15000.0f * sinf( m * t ) ) );
//    }
//    for ( ; ii < txBufLength; ii++ )
//    {
//        *sample++ = 0;
//        *sample++ = 0;
//    }
//    
//    memcpy( MOD->txDmaBuf[ 2 ].usrBuf, MOD->txDmaBuf[ 0 ].usrBuf, MOD->txBufSize );
//    memcpy( MOD->txDmaBuf[ 3 ].usrBuf, MOD->txDmaBuf[ 1 ].usrBuf, MOD->txBufSize );
    
    if ( MOD->verb )
    {
        RKLog( "Total buffer width = %.2f us\n", ( float )MOD->txBufSize * 0.5e6f / MOD->p716xGlobalParams.brdClkFreq );
        RKLog( "Duty cycle = %.2f %\n", ( float )pwn / txBufLength * 100.0f );
    }

    return 0;
}



/**************************************************************************/

int main( int argc, char **argv )
{
    int i;
    
    DWORD                status           = PTK716X_STATUS_OK;
    MODULE_RESRC        *MOD              = NULL;

    int                  ret;

    // -------------------------------------------------- alloc --------------------------------------------------

    if ( ret = moduleAlloc( &MOD ) )
    {
        return ret;
    }

    // -------------------------------------------------- init  --------------------------------------------------
    
    if ( ret = moduleInit( MOD ) )
    {
        return ret;
    }

    // -------------------------------------------------- body ---------------------------------------------------

    //P716x_REG_WRITE( MOD->p716xRegs., <#_Value_#>)
    

    //MOD->loopCount = NUM_PULSES - 2;
    MOD->loopCount = 2000;
    
    RKLog( "Loop count = %d\n", MOD->loopCount );
    
    // -------------------------------------------- other threads ------------------------------------------------
    
    pthread_t tid;
    
    ret = pthread_create( &tid, NULL, boardBusMonitor, ( void * )MOD );
    if ( ret )
    {
        RKLog( "Error setting up sync bus monitor.\n" );
    }
    
    ret = pthread_create( &tid, NULL, dataCollector, ( void * )MOD );
    if ( ret )
    {
        RKLog( "Error setting up data collector.\n" );
    }
    
    RKLog( "Wait until dataCollector() is ready to fire ..." );
    sem_wait( &MOD->semHead );
    
    // fire the gate --------------------------------------------------------------------
    
//    P716xPulseGenerate( MOD->p716xRegs.gateAGenerate );
//    P716xPulseGenerate( MOD->p716xRegs.gateBGenerate );

    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_INACTIVE );
    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );

    //unsigned int *trig_reg = ( unsigned int * )(MOD->BAR2Base + TRX_TRIG_REG_ORIGIN);

    unsigned int m = 1;

    P716xSetLedCtrlUserLedSource( MOD->p716xRegs.LEDControl, P716x_LED_CTRL_USER_LED_SRC_USER_DRIVE );

    for ( i = 0; i < 32; i++ )
    {
        //P716xSetUserLedState( MOD->p716xRegs.userLED, m % 2);
        RKLog( "m = %d\n", m );
        //*trig_reg = m++;
        MOD->trig->port[ 0 ].delay = m++;
        P716xPulseGenerate( MOD->p716xRegs.gateAGenerate );
        P716xPulseGenerate( MOD->p716xRegs.gateBGenerate );
        sleep( 1 );
    }
    
//    RKLog( "Pulse B" );
//    RKLog( "Pulse A" );

//    RKLog( "Gate B" );
//    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE );
//    
//    RKLog( "Gate A" );
//    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_ACTIVE );

#ifdef DEBUG_HEAVY
    
    FILE *fid = fopen( "dac5866-reg.txt", "w" );
    DAC5688RegDump( ( unsigned int * )MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, fid );
    fclose( fid );
    
#endif
    
 
    // --------------------------------------------------   --------------------------------------------------
    
    struct timespec ts = {1, 0};
//
//    i = 0;
//    while ( ! PTKIFC_Kbhit() && MOD->loopCount > 0 )
//    {
//        if ( clock_gettime( CLOCK_REALTIME, &ts ) == -1 ) {
//            fprintf( stderr, "Error in clock_gettime().\n" );
//        }
//        ts.tv_sec += 1;
//
//        i = sem_timedwait( &MOD->semHead, &ts );
//        
//        if ( i < 0 && errno != ETIMEDOUT ) {
//            fprintf( stderr, "Error in sem_timedwait().  i = %d / %d\n", i, errno );
//            sleep( 1 );
//        }
//    }
//    
    MOD->active = 0;
    
    // stop the gate --------------------------------------------------------------------

    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_INACTIVE );
    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );

    for ( i = 0; i < MOD->loopCount; i++ )
    {
        PTKIFC_SemaphorePost( MOD->ifcArgs, 0 );
    }
    
    if ( clock_gettime( CLOCK_REALTIME, &ts ) == -1 )
    {
        fprintf( stderr, "Error in clock_gettime().\n" );
    }
    ts.tv_sec += 1;
    sem_timedwait( &MOD->semHead, &ts );
    
    // done
    return exitHandler( MOD );
    
}
