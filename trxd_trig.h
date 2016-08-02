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
#define TRX_TRIG_REG_GENERICS          0x00000000
#define TRX_TRIG_REG_PARAMETERS        0x0000000A

#define TRX_TRIG_REG_INFO_MASK         0x0000000F
#define TRX_TRIG_REG_CONFIG_MASK       0x000000F0

typedef struct TRXD_TRIG_PORT {
    volatile unsigned int   delay;
    volatile unsigned int   width;
} TRXD_TRIG_PORT;


typedef struct TRXD_TRIG_REG_PTR {
    union {
        uint32_t h[TRX_TRIG_REG_PARAMETERS];
        struct {
            uint32_t info;
            uint32_t config;
            uint32_t prt_1;
            uint32_t prt_2;
            uint32_t reserved[4];
            uint32_t trig_en;
            uint32_t invert;
        };
    };
    TRXD_TRIG_PORT          port[TRX_TRIG_COUNT];
} TRXD_TRIG_REG_PTR;

typedef TRXD_TRIG_REG_PTR*  TRXD_TRIG_REG_ADDR;

TRXD_TRIG_REG_ADDR trigModuleAlloc(BAR_ADDR BAR2Base);

#endif /* trxd_trig_h */
