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

void *boardBusMonitor( void *input );

int exitHandler( MODULE_RESRC *moduleResrc );
int PTKHLL_DeviceInit( MODULE_RESRC *moduleResrc );
int moduleAllocVerbose( MODULE_RESRC **modRes, const int verb );
int moduleAlloc( MODULE_RESRC **MOD );
int moduleInit( MODULE_RESRC *MOD );

// Delegate functions for interrupt handling
void dacDmaIntHandler( PVOID hDev, LONG intSource, PVOID userData, PTK716X_INT_RESULT *intResult );
void adcDmaIntHandler( PVOID hDev, LONG dmaChannel, PVOID userData, PTK716X_INT_RESULT *intResult );

#endif // trxd_fn_h
