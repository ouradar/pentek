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
    for (int i = 0; i < 9; i++) {
        trig->port[i].width = TRIG_DEFAULT_WIDTH;
        trig->port[i].delay = 1130;
    }
    trig->port[TRIG_PORT_SYNC].width = TRIG_DEFAULT_WIDTH;
    trig->port[TRIG_PORT_SYNC].delay = 0;
    trig->port[TRIG_PORT_TX].width = TRIG_DEFAULT_WIDTH;
    trig->port[TRIG_PORT_TX].delay = 1000;
    trig->port[TRIG_PORT_RX].width = TRIG_DEFAULT_WIDTH;
    trig->port[TRIG_PORT_RX].delay = 1000;
    trig->trig_en = TRIG_ENABLE_ALL;
    trig->control = TRIG_CONTROL_UPDATE;
    usleep(1000);
    trig->control = TRIG_CONTROL_STANDBY;
}

void trigModuleStart(TRIG_REG_ADDR trig) {
    trig->control |= TRIG_CONTROL_RUN;
}

void trigModuleStop(TRIG_REG_ADDR trig) {
    trig->control &= ~TRIG_CONTROL_RUN;
}

void trigModuleUpdate(TRIG_REG_ADDR trig) {
    trig->control |= TRIG_CONTROL_UPDATE;
<<<<<<< HEAD
    usleep(1);
=======
    usleep(1000);
>>>>>>> e0e87cde7e32b88fe26038aafb198228ef059150
    trig->control &= ~TRIG_CONTROL_UPDATE;
}

void trigModuleRegDump(const TRIG_REG_ADDR trig) {
    printf("    trig                @ %p\n", trig);
    printf("    trig->info          = %x\n", trig->info);
    printf("    trig->control       = %x\n", trig->control);
    printf("    trig->prt_1         = %d\n", trig->prt_1);
    printf("    trig->prt_2         = %d\n", trig->prt_2);
    printf("    trig->trig_en       = %x\n", trig->trig_en);
    printf("    trig->invert        = %x\n", trig->invert);
    for (int i = 0; i < TRIG_COUNT; i++) {
        printf("    trig->port[%x].delay = %u\n", i, trig->port[i].delay);
        printf("    trig->port[%x].width = %u\n", i, trig->port[i].width);
    }
}

