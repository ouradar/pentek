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
            RKLog( "Ref clock not detected." );
        }
        
        status = P716xGetDacInterruptStatus( moduleResrc->p716xRegs.dacRegs[ 0 ].interruptStatus, P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT );
        if ( status == P716x_DAC_INTR_FPGA_CLKB_NOT_DETECT )
        {
            RKLog( "DAC clock not detected." );
        }
        
        P716x_REG_READ( moduleResrc->p716xRegs.clockControlStatus, status );
        if ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) == 0 ) {
            RKLog( "CDC Clock A not locked." );
        }
        if ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) == 0 ) {
            RKLog( "CDC Clock B not locked." );
        }

        // Bit 7 (MSG) of the first register STATUS0 of DAC5688 is PLL_lock (pg 15 of DAC5688 manual)
        unsigned char pllLock = DAC5688_REG_READ( ( unsigned int * )moduleResrc->p716xRegs.dacRegs[ 0 ].serialAddr, 0 ) & 0x80;
        if ( ! pllLock ) {
            RKLog( "PLL on DAC5688 is not locked." );
        }

        sleep( 1 );
    }
    
    return ( void * )NULL;
}

#endif /* trxd_fn_h */
