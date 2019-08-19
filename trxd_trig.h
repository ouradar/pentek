//
//  trxd_trig.h
//
//  Created by Boon Leng Cheong on 8/2/16.
//

#ifndef trxd_trig_h
#define trxd_trig_h

#include <stdio.h>
#include <stdbool.h>
#include <716x.h>                                  // 716x-family general header

#define TRIG_COUNT                 12              // Number of output channels, must match TRIGGER_COUNT in trig.vhd

#define TRIG_REG_ORIGIN            0x001C0000      // BAR2 address: 0000 0000 000(1 11)00 , 0000 0000 0000 0000.
#define TRIG_REG_PARAMETERS        10              // First 10 registers are for info, control, masing, etc.

#define TRIG_CONTROL_STANDBY       0x00000000
#define TRIG_CONTROL_RESET         0x00000001
#define TRIG_CONTROL_UPDATE        0x00000002
#define TRIG_CONTROL_RUN           0x00000004

#define TRIG_ENABLE_0              0x001           //  0000 0000 0001
#define TRIG_ENABLE_1              0x002           //  0000 0000 0010
#define TRIG_ENABLE_2              0x004           //  0000 0000 0100
#define TRIG_ENABLE_3              0x008           //  0000 0000 1000
#define TRIG_ENABLE_4              0x010           //  0000 0001 0000
#define TRIG_ENABLE_5              0x020           //  0000 0010 0000
#define TRIG_ENABLE_6              0x040           //  0000 0100 0000
#define TRIG_ENABLE_7              0x080           //  0000 1000 0000
#define TRIG_ENABLE_8              0x100           //
#define TRIG_ENABLE_SYNC           0x200           //  0010 0000 0000
#define TRIG_ENABLE_TX             0x400           //  0100 0000 0000
#define TRIG_ENABLE_RX             0x800           //  1000 0000 0000
#define TRIG_ENABLE_ALL            0xFFF

#define TRIG_DEFAULT_WIDTH         200             // Clock at 200 MHz, Default with = 200 / 200e6 = 1 us
#define TRIG_DEFAULT_DELAY         10
#define TRIG_DEFAULT_PADDING       0

enum TRIG_PORT {
    TRIG_PORT_0    = 0,
    TRIG_PORT_1    = 1,
    TRIG_PORT_2    = 2,
    TRIG_PORT_3    = 3,
    TRIG_PORT_4    = 4,
    TRIG_PORT_5    = 5,
    TRIG_PORT_6    = 6,
    TRIG_PORT_7    = 7,
    TRIG_PORT_8    = 8,
    TRIG_PORT_SYNC = 9,
    TRIG_PORT_TX   = 10,
    TRIG_PORT_RX   = 11
};

// Structure definitions
typedef struct TRX_TRIG_PORT {
    volatile unsigned int   delay;
    volatile unsigned int   width;
} TRIG_PORT;

typedef struct TRIG_REG_PTR {
    union {
        uint32_t h[TRIG_REG_PARAMETERS];
        struct {
            uint32_t info;                // Info: revision number, etc.
            uint32_t control;             // Reset, update and start bits.
            uint32_t config;              // Configuration.
            uint32_t prt_1;               // PRT counter 1
            uint32_t prt_2;               // PRT counter 2
            uint32_t word_5_reseved;      // Not use
            uint32_t word_6_reseved;      // Not use
            uint32_t word_7_reseved;      // Not use
            uint32_t trig_en;             // Trigger mask, check TRIG_ENABLE_ALL
            uint32_t inverse;             // Active low option
        };
    };
    TRIG_PORT port[TRIG_COUNT];
} TRIG_REG_PTR;

typedef TRIG_REG_PTR* TRIG_REG_ADDR;


// Allocations & initializations
TRIG_REG_ADDR trigModuleAlloc(BAR_ADDR BAR2Base);
void trigModuleInit(TRIG_REG_ADDR trig);

// Common functions
void trigModuleStart(TRIG_REG_ADDR trig);
void trigModuleStop(TRIG_REG_ADDR trig);
void trigModuleUpdate(TRIG_REG_ADDR trig);
void trigModuleRegDump(const TRIG_REG_ADDR trig);

void trigModuleDisablePort(TRIG_REG_ADDR trig, const uint8_t port);
void trigModuleEnablePort(TRIG_REG_ADDR trig, const uint8_t port);
void trigModuleInvertPort(TRIG_REG_ADDR trig, const uint8_t port);

void trigModuleMaskedEnable(TRIG_REG_ADDR trig, const uint32_t mask);
void trigModuleMaskedDisable(TRIG_REG_ADDR trig, const uint32_t mask);
void trigModuleMaskedToggle(TRIG_REG_ADDR trig, const uint32_t mask);
void trigModuleMaskedInvert(TRIG_REG_ADDR trig, const uint32_t mask);

bool trigModuleIsTxEnabled(TRIG_REG_ADDR trig);

#endif /* trxd_trig_h */
