//
//  trxd_num.h
//
//  Created by Boon Leng Cheong on 12/2/15.
//
//
// 1.1.8 - Warn when no 10-MHz clock is present
//
// 1.1.7 - Incorporated RadarKit 1.2.1
//       - Demultiplexing I/Q through multiple filters
//       - Along with many general bug fixes
//
// 1.1.6 - Incorporated RadarKit 1.1.2
//       - Relayed communication for remote operations
//       - Currently, display and control streams
//
// 1.1.5 - Resolved the crash that happens ~24 hrs
//       - First 80-hour burn-in test
//
// 1.1.4 - RX burst to restart module
//       - Mutual exclusive access in adcDmaIntHandler()
//       - Command line option -r for raw data recording
//
// 1.1.3 - Heading correction in RadarKit 1.1.1 updated
//       - File removal in health engine corrected
//
// 1.1.2 - Multiple interrupt grouping
//
// 1.1.1 - I/Q recording is off by default
//
// 1.1 - Incoportated RadarKit 1.1
//     - I/Q recording
//     - Health recording
//     - File cleanup
//
// 1.0 - Minimum working
//

#ifndef trxd_num_h
#define trxd_num_h

#define TRXD_VERSION                "1.1.8"

#define TRXD_REF_CLK_FREQ           10.0e6         // This can only be 10.0 MHz or 5.0 MHz for 7x621
//#define TRXD_BRD_CLK_FREQ          200.0e6         // Clock for the FPGA in Hz
#define TRXD_BRD_CLK_FREQ          160.0e6         // Clock for the FPGA in Hz
#define TRXD_IF_FREQ               250.0e6         // IF of the DAC output in Hz
#define TRXD_MAX_TX_SAMPLES      20000             // 20k samples = 100 us   (200 Msps). Multiple of 8 (pg 483)
#define TRXD_MAX_RX_SAMPLES      60000             // 100k samples = 1000 us (100 Msps)

#define NUM_RX                       2
#define NUM_RX_DMA_BUFS             64             // Maximum of 256 (256 data + 256 metadata)
#define NUM_TX_DMA_BUFS             32             // Maximum of 512

#define INTR_GROUP                   8             // Interrupt grouping.

#endif
