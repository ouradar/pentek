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

static int exitHandler( MODULE_RESRC *moduleResrc );
static int PTKHLL_DeviceInit( MODULE_RESRC *moduleResrc );
static int moduleAllocVerbose( MODULE_RESRC **modRes, const int verb );
static int moduleAlloc( MODULE_RESRC **MOD );
static int moduleInit( MODULE_RESRC *MOD );

void dacDmaIntHandler( PVOID hDev, LONG intSource, PVOID userData, PTK716X_INT_RESULT *intResult );
void adcDmaIntHandler( PVOID hDev, LONG dmaChannel, PVOID userData, PTK716X_INT_RESULT *intResult );

#endif /* trxd_fn_h */
