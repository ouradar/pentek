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
    trig->control = TRIG_CONTROL_RESET;
    BaseboardDelayuS(10);
    trig->control = 0;
    trig->config = 0;
    trig->prt_1 = 100000;
    trig->prt_2 = 100000;
    trig->inverse = 0;
    for (int i = 0; i < 9; i++) {
        trig->port[i].width = TRIG_DEFAULT_WIDTH + TRIG_DEFAULT_PADDING;
        trig->port[i].delay = TRIG_DEFAULT_DELAY;
    }
    // SYNC first, hard-coded to be no delay.
    trig->port[TRIG_PORT_SYNC].width = TRIG_DEFAULT_WIDTH + TRIG_DEFAULT_PADDING;
    trig->port[TRIG_PORT_SYNC].delay = 0;
    // Everything else follow by SYNC
    trig->port[TRIG_PORT_TX].width = TRIG_DEFAULT_WIDTH + TRIG_DEFAULT_PADDING;
    trig->port[TRIG_PORT_TX].delay = TRIG_DEFAULT_DELAY;
    trig->port[TRIG_PORT_RX].width = TRIG_DEFAULT_WIDTH + TRIG_DEFAULT_PADDING;
    trig->port[TRIG_PORT_RX].delay = TRIG_DEFAULT_DELAY;
    trig->trig_en = TRIG_ENABLE_ALL;
    BaseboardDelayuS(10);
    trig->control = TRIG_CONTROL_UPDATE;
    BaseboardDelayuS(10);
    trig->control = TRIG_CONTROL_STANDBY;
    BaseboardDelayuS(10);
    return trig;
}

void trigModuleInit(TRIG_REG_ADDR trig) {
}

void trigModuleStart(TRIG_REG_ADDR trig) {
    trig->control |= TRIG_CONTROL_RUN;
}

void trigModuleStop(TRIG_REG_ADDR trig) {
    trig->control &= ~TRIG_CONTROL_RUN;
}

void trigModuleUpdate(TRIG_REG_ADDR trig) {
    trig->control |= TRIG_CONTROL_UPDATE;
    BaseboardDelayuS(10);
    trig->control &= ~TRIG_CONTROL_UPDATE;
}

void trigModuleRegDump(const TRIG_REG_ADDR trig) {
    printf("    trig                @ %p\n", trig);
    printf("    trig->info          = %x\n", trig->info);
    printf("    trig->control       = %x\n", trig->control);
    printf("    trig->prt_1         = %d\n", trig->prt_1);
    printf("    trig->prt_2         = %d\n", trig->prt_2);
    printf("    trig->trig_en       = %x\n", trig->trig_en);
    printf("    trig->inverse       = %x\n", trig->inverse);
    for (int i = 0; i < TRIG_COUNT; i++) {
        printf("    trig->port[%x].delay = %u\n", i, trig->port[i].delay);
        printf("    trig->port[%x].width = %u\n", i, trig->port[i].width);
    }
}

void trigModuleDisablePort(TRIG_REG_ADDR trig, const uint8_t port) {
	trig->trig_en &= ~(1 << port);
	trig->control |= TRIG_CONTROL_UPDATE;
	BaseboardDelayuS(10);
	trig->control &= ~TRIG_CONTROL_UPDATE;
}

void trigModuleEnablePort(TRIG_REG_ADDR trig, const uint8_t port) {
    trig->trig_en |= (1 << port);
    trig->control |= TRIG_CONTROL_UPDATE;
    BaseboardDelayuS(10);
    trig->control &= ~TRIG_CONTROL_UPDATE;
}

void trigModuleInvertPort(TRIG_REG_ADDR trig, const uint8_t port) {
    trig->inverse |= (1 << port);
    trig->control |= TRIG_CONTROL_UPDATE;
    BaseboardDelayuS(10);
    trig->control &= ~TRIG_CONTROL_UPDATE;
}

void trigModuleMaskedEnable(TRIG_REG_ADDR trig, const uint32_t mask) {
	uint32_t set_mask = (TRIG_ENABLE_ALL & mask) | (1 << TRIG_PORT_SYNC) | (1 << TRIG_PORT_RX);
	trig->trig_en = set_mask;
	trig->control |= TRIG_CONTROL_UPDATE;
	BaseboardDelayuS(10);
	trig->control &= ~TRIG_CONTROL_UPDATE;
}

void trigModuleMaskedDisable(TRIG_REG_ADDR trig, const uint32_t mask) {
	uint32_t set_mask = (TRIG_ENABLE_ALL & ~mask) | (1 << TRIG_PORT_SYNC) | (1 << TRIG_PORT_RX);
	trig->trig_en = set_mask;
	trig->control |= TRIG_CONTROL_UPDATE;
	BaseboardDelayuS(10);
	trig->control &= ~TRIG_CONTROL_UPDATE;
}

void trigModuleMaskedInvert(TRIG_REG_ADDR trig, const uint32_t mask) {
    uint32_t set_mask = (TRIG_ENABLE_ALL & ~mask) | (1 << TRIG_PORT_SYNC) | (1 << TRIG_PORT_RX);
    trig->inverse = set_mask;
    trig->control |= TRIG_CONTROL_UPDATE;
    BaseboardDelayuS(10);
    trig->control &= ~TRIG_CONTROL_UPDATE;
}

void trigModuleMaskedToggle(TRIG_REG_ADDR trig, const uint32_t mask) {
	uint32_t set_mask = TRIG_ENABLE_ALL & mask;
	trig->trig_en = (trig->trig_en & ~set_mask) | (~trig->trig_en & set_mask);
	trig->control |= TRIG_CONTROL_UPDATE;
	BaseboardDelayuS(10);
	trig->control &= ~TRIG_CONTROL_UPDATE;
}

bool trigModuleIsTxEnabled(TRIG_REG_ADDR trig) {
	return trig->trig_en & (1 << TRIG_PORT_TX);
}
