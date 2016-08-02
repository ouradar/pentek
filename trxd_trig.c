//
//  trxd_trig.c
//
//  Created by Boon Leng Cheong on 8/2/16.
//
//

#include "trxd_trig.h"

TRXD_TRIG_REG_ADDR trigModuleAlloc(BAR_ADDR BAR2Base) {
    TRXD_TRIG_REG_ADDR trig;
    trig = (TRXD_TRIG_REG_ADDR)(BAR2Base + TRX_TRIG_REG_ORIGIN + TRX_TRIG_REG_GENERICS);
    return trig;
}
