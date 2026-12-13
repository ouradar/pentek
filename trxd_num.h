//
//  trxd_num.h
//
//  Created by Boonleng Cheong on 12/2/15.
//

#ifndef trxd_num_h
#define trxd_num_h

#ifdef BETA_BRANCH
#define TRXD_BRANCH "b"
#else
#define TRXD_BRANCH ""
#endif

//#define TRXD_VERSION                "6.6.6" TRXD_BRANCH
#define TRXD_VERSION                __RKVersion__ TRXD_BRANCH

#define TRXD_REF_CLK_FREQ           10.0e6         // This can only be 10.0 MHz or 5.0 MHz for 7x621
#define TRXD_MAX_TX_SAMPLES      20000             // 20k samples = 100 us   (200 Msps). Multiple of 8 (pg 483)
#define TRXD_MAX_RX_SAMPLES      60000             // 100k samples = 1000 us (100 Msps)

#define NUM_RX                       2
#define NUM_RX_DMA_BUFS            256             // Maximum of 256 (256 data + 256 metadata)
#define NUM_TX_DMA_BUFS             32             // Maximum of 512

#define INTR_GROUP                  64             // Receive interrupt grouping.

#endif
