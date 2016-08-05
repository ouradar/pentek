//
//  trxd_trig.h
//
//  Created by Boon Leng Cheong on 8/2/16.
//
//

#ifndef trxd_trig_h
#define trxd_trig_h

#include <stdio.h>
#include <716x.h>                                      // 716x-family general header

#define TRIG_COUNT                 9               // Number of output channels

#define TRIG_REG_ORIGIN            0x001C0000      // 0000 0000 000(1 10)00 , 0000 0000 0000 0000
#define TRIG_REG_PARAMETERS        10

#define TRIG_CONTROL_STANDBY       0x00000000
#define TRIG_CONTROL_RESET         0x00000001
#define TRIG_CONTROL_UPDATE        0x00000002
#define TRIG_CONTROL_RUN           0x00000004

#define TRIG_ENABLE_0              0x001
#define TRIG_ENABLE_1              0x002
#define TRIG_ENABLE_2              0x004
#define TRIG_ENABLE_3              0x008
#define TRIG_ENABLE_4              0x010
#define TRIG_ENABLE_5              0x020
#define TRIG_ENABLE_6              0x040
#define TRIG_ENABLE_7              0x080
#define TRIG_ENABLE_8              0x100
#define TRIG_ENABLE_ALL            0x1FF

#define TRIG_CLK_FREQ              200.0e6

// Structure definitions
typedef struct TRX_TRIG_PORT {
    volatile unsigned int   delay;
    volatile unsigned int   width;
} TRIG_PORT;

typedef struct TRIG_REG_PTR {
    union {
        uint32_t h[TRIG_REG_PARAMETERS];
        struct {
            uint32_t info;
            uint32_t control;
            uint32_t config;
            uint32_t prt_1;
            uint32_t prt_2;
            uint32_t word_5_reseved;
            uint32_t word_6_reseved;
            uint32_t word_7_reseved;
            uint32_t trig_en;
            uint32_t invert;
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

#endif /* trxd_trig_h */
