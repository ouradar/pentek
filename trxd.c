#include "trxd.h"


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
    
    // Copy out some parameters for convenient coding
    const int dacChan = MOD->dacChan;
    const unsigned int intrFlagPoll = P716x_PCIE_INTR_DAC_ACQ_MOD1 << dacChan;
    
    // Start the DAC DMA - the DMA engine is armed, wait for trigger
    RKLog( "Starting DAC DMA ..." );
    P716xDacDmaStart( &MOD->p716xRegs, P716x_DAC1 + dacChan );
    


    
    
    
    // fire the gate --------------------------------------------------------------------
    
    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_ACTIVE );

    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_ACTIVE );

    BaseboardDelayuS( 200000 );

    
    #ifdef DEBUG_HEAVY
    
    FILE *fid = fopen( "dac5866-reg.txt", "w" );
    DAC5688RegDump( ( unsigned int * )MOD->p716xRegs.dacRegs[ dacChan ].serialAddr, fid );
    fclose( fid );
    
    #endif
    
 
    // -------------------------------------------------- spin a thread for health monitoring --------------------------------------------------
    
    pthread_t tid;
    
    ret = pthread_create( &tid, NULL, boardBusMonitor, ( void * )MOD );
    if ( ret ) {
        RKLog( "Error setting up sync bus monitor.\n" );
    }
    

    
    // --------------------------------------------------   --------------------------------------------------
    
    if ( INTERRUPT_ENABLED )
    {
        while ( ! PTKIFC_Kbhit() && MOD->loopCount > 0 )
        {
            // When all the interrupts are handled, the semphore will be posted in the ISR
            status = PTKIFC_SemaphoreWait( MOD->ifcArgs, dacChan, IFC_WAIT_STATE_MILSEC( 10000 ) );
            if ( status != PTK716X_STATUS_OK )
            {
                // semaphore timeout
                MOD->exitCode = TRXD_EXIT_CODE_SEMAPHORE_TIMEOUT;
                return exitHandler( MOD );
            }
        }
        
    }
    else                           // polling; not interrupt driven
    {
        while( ! PTKIFC_Kbhit() )
        {
            BaseboardDelayuS( 10 );
            
            // flag should be set after data is released
            do
            {
                status = P716xReadPcieInterruptFlag( MOD->p716xRegs.pcieInterruptFlag, intrFlagPoll );
                BaseboardDelayuS( 5000 );
            } while ( status != intrFlagPoll );
            
            // Mask the interrupt
            P716xMaskDacInterrupt( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_LINK_END );
            
            // Clear upper level Flag
            P716xClearPcieInterruptFlag( MOD->p716xRegs.pcieInterruptFlag, intrFlagPoll );
            
            // Clear End of Link Flag
            P716xClearDacInterruptFlag( MOD->p716xRegs.dacRegs[ dacChan ].interruptFlag, P716x_DAC_INTR_LINK_END );
            
            // Unmask the interrupt so the flags can be set again
            P716xUnmaskDacInterrupt( MOD->p716xRegs.dacRegs[ dacChan ].interruptEnable, P716x_DAC_INTR_LINK_END );
        }
    }
    
    
    P716xSetGateGenState( MOD->p716xRegs.gateBGenerate, P716x_GATE_INACTIVE );

    P716xSetGateGenState( MOD->p716xRegs.gateAGenerate, P716x_GATE_INACTIVE );

    // done
    RKLog( "All done." );
    return exitHandler( MOD );
    
}
