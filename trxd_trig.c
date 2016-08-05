//
//  trxd_trig.c
//
//  Created by Boon Leng Cheong on 8/2/16.
//
//

#include "trxd_trig.h"

TRXD_TRIG_REG_ADDR trigModuleAlloc(BAR_ADDR BAR2Base) {
    TRXD_TRIG_REG_ADDR trig;
    trig = (TRXD_TRIG_REG_ADDR)(BAR2Base + TRX_TRIG_REG_ORIGIN);
    return trig;
}

void trigModuleInit(TRXD_TRIG_REG_ADDR trig) {
    trig->control = TRX_TRIG_CONTROL_RESET;
    trig->control = 0;
    trig->config = 0;
    trig->prt_1 = 100000;
    trig->prt_2 = 200000;
    trig->invert = 0;
    trig->port[0].delay = 0;
    trig->port[0].width = 2000;
    trig->port[1].delay = 0;
    trig->port[1].width = 2500;
    trig->port[2].delay = 100;
    trig->port[2].width = 4000;
    trig->port[3].delay = 200;
    trig->port[3].width = 3500;
    trig->port[4].delay = 0;
    trig->port[4].width = 100;
    trig->trig_en = 0x1F;
    trig->control = TRX_TRIG_CONTROL_UPDATE;
}
