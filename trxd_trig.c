//
//  trxd_trig.c
//
//  Created by Boon Leng Cheong on 8/2/16.
//
//

#include "trxd_trig.h"

TRIG_REG_ADDR trigModuleAlloc(BAR_ADDR BAR2Base) {
    TRIG_REG_ADDR trig;
    trig = (TRIG_REG_ADDR)(BAR2Base + TRIG_REG_ORIGIN);
    return trig;
}

void trigModuleInit(TRIG_REG_ADDR trig) {
    trig->control = TRIG_CONTROL_RESET;
    trig->control = 0;
    trig->config = 0;
    trig->prt_1 = 100000;
    trig->prt_2 = 100000;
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
    trig->port[TRIG_PORT_TX].width = 2;
    trig->port[TRIG_PORT_TX].delay = 400000;
    trig->port[TRIG_PORT_RX].width = 2;
    trig->port[TRIG_PORT_RX].delay = 0;
    trig->trig_en = TRIG_ENABLE_ALL;
    trig->control = TRIG_CONTROL_UPDATE;
    usleep(1);
    trig->control = TRIG_CONTROL_STANDBY;
    printf("RX[%d] DELAY = %d\n", TRIG_PORT_RX, trig->port[TRIG_PORT_RX].delay);
}

void trigModuleStart(TRIG_REG_ADDR trig) {
    trig->control |= TRIG_CONTROL_RUN;
}

void trigModuleStop(TRIG_REG_ADDR trig) {
    trig->control &= ~TRIG_CONTROL_RUN;
}

void trigModuleUpdate(TRIG_REG_ADDR trig) {
    trig->control |= TRIG_CONTROL_UPDATE;
    usleep(1);
    trig->control &= ~TRIG_CONTROL_UPDATE;
    usleep(1);
}

//RKLog( "MOD->trig               @ %p\n", MOD->trig );
//RKLog( "MOD->trig.info          = %x\n", MOD->trig->info );
//RKLog( "MOD->trig.port[0].delay @ %p\n", &MOD->trig->port[ 0 ].delay );
//RKLog( "MOD->trig.port[0].width @ %p\n", &MOD->trig->port[ 0 ].width );
//RKLog( "MOD->trig.port[1].delay @ %p\n", &MOD->trig->port[ 1 ].delay );
//RKLog( "MOD->trig.port[1].width @ %p\n", &MOD->trig->port[ 1 ].width );
