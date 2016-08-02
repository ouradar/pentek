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

void trigModuleInit(TRXD_TRIG_REG_ADDR trig) {
    trig->control = TRX_TRIG_CONTROL_RESET;
    trig->config = 0;
    trig->prt_1 = 3;
    trig->prt_2 = 0;
    trig->trig_en = TRX_TRIG_ENABLE_ALL;
    trig->invert = 0;
    trig->port[0].delay = 0;
    trig->port[0].width = 2;
    trig->port[1].delay = 1;
    trig->port[1].width = 3;
    trig->port[2].delay = 2;
    trig->port[2].width = 4;
    trig->port[3].delay = 3;
    trig->port[3].width = 4;
    trig->control = TRX_TRIG_CONTROL_UPDATE;
    usleep(100);
    trig->control = TRX_TRIG_CONTROL_START;
}
