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

#define TRX_TRIG_COUNT                 9               // Number of output channels

#define TRX_TRIG_REG_ORIGIN            0x001C0000      // 0000 0000 000(1 10)00 , 0000 0000 0000 0000
#define TRX_TRIG_REG_PARAMETERS        10

#define TRX_TRIG_CONTROL_STANDBY       0
#define TRX_TRIG_CONTROL_RESET         1
#define TRX_TRIG_CONTROL_UPDATE        1 << 1
#define TRX_TRIG_CONTROL_START         1 << 2

#define TRX_TRIG_ENABLE_0              0x001
#define TRX_TRIG_ENABLE_1              0x002
#define TRX_TRIG_ENABLE_2              0x004
#define TRX_TRIG_ENABLE_3              0x008
#define TRX_TRIG_ENABLE_4              0x010
#define TRX_TRIG_ENABLE_5              0x020
#define TRX_TRIG_ENABLE_6              0x040
#define TRX_TRIG_ENABLE_7              0x080
#define TRX_TRIG_ENABLE_8              0x100
#define TRX_TRIG_ENABLE_ALL            0x1FF

typedef struct TRXD_TRIG_PORT {
    volatile unsigned int   delay;
    volatile unsigned int   width;
} TRXD_TRIG_PORT;


typedef struct TRXD_TRIG_REG_PTR {
    union {
        uint32_t h[TRX_TRIG_REG_PARAMETERS];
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
    TRXD_TRIG_PORT          port[TRX_TRIG_COUNT];
} TRXD_TRIG_REG_PTR;

typedef TRXD_TRIG_REG_PTR*  TRXD_TRIG_REG_ADDR;

TRXD_TRIG_REG_ADDR trigModuleAlloc(BAR_ADDR BAR2Base);
void trigModuleInit(TRXD_TRIG_REG_ADDR trig);

void trigModuleStart(TRXD_TRIG_REG_ADDR trig);

#endif /* trxd_trig_h */

