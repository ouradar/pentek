//
//  trxd_num.h
//
//  Created by Boon Leng Cheong on 12/2/15.
//
//

#ifndef trxd_num_h
#define trxd_num_h

#define TRXD_REF_CLK_FREQ           10.0e6         // This can only be 10.0 MHz or 5.0 MHz for 7x621
#define TRXD_BRD_CLK_FREQ          200.0e6         // Clock for the FPGA in Hz
#define TRXD_IF_FREQ                64.0e6         // IF of the DAC output in Hz
#define TRXD_MAX_TX_SAMPLES      20000             // 20k samples = 100 us   (200 Msps). Must be a multiple of 8 (pg 483)
#define TRXD_MAX_RX_SAMPLES      80000             // 100k samples = 1000 us (100 Msps)
#define TRXD_DAC_FREQ              200.0e6         // DAC frequency = feed rate to DAC = board clk
#define TRXD_ADC_FREQ              100.0e6         // ADC frequency = board clk / min dec = 100

#define NUM_RX                       3
#define NUM_RX_DMA_BUFS             64             // Maximum of 256 (256 data + 256 metadata)
#define NUM_TX_DMA_BUFS             16             // Maximum of 512

typedef struct cint16_t {
    int16_t i;
    int16_t q;
} cint16_t;

#endif

