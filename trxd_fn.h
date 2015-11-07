//
//  trxd_fn.h
//
//  Created by Boon Leng Cheong on 11/4/15.
//
//

#ifndef trxd_fn_h
#define trxd_fn_h

#include "trxd.h"  // for definition of MODULE_RESC

#include "rk_misc.h"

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
            RKLog( "Ref clock not detected.\n" );
        }
        
        status = P716xGetDacInterruptStatus( moduleResrc->p716xRegs.dacRegs[ 0 ].interruptStatus, P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT );
        if ( status == P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT )
        {
            RKLog( "DAC clock not detected.\n" );
        }
        
        status = P716xCdcGetCtrlStatCdcLock( moduleResrc->p716xRegs.CDCControlStatus );
        if ( status != P716x_CDC_CTRL_STAT_CDC_LOCK_LOCKED )
        {
            RKLog( "CDC is not locked.\n" );
        }

        sleep( 1 );
    }
    
    return ( void * )NULL;
}

#endif /* trxd_fn_h */
