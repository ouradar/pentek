/* This is the main script
 *
 * Should have no pentek API calls here.
 *
 */
#include <RadarKit.h>

#include "trxd.h"

// include some outside functions, their corresponding headers are included here as well
#include "trxd_fn.c"
#include "trxd_trig.c"

int loadWaveform(MODULE_RESRC *MOD) {
    // Convert samples to the required format
    
    // generate channel-packed IQ data
    int ii = 0;
    float m;

    // (2 x int16_t) = (RKInt16C) = (4 bytes) per I/Q samples
    const int txBufLength = MOD->txBufSize / sizeof(RKInt16C);
    const int pwn = min(2000, txBufLength);
    
    if (MOD->verb) {
        RKLog("%s Expected pulsewidth = %.2f us\n", MOD->name, (float)pwn * 1.0e6f / MOD->p716xGlobalParams.brdClkFreq);
        RKLog("%s Buffer usage = %.2f % (pwn = %s / %s)\n", MOD->name, (float)pwn / txBufLength * 100.0f, RKIntegerToCommaStyleString(pwn), RKIntegerToCommaStyleString(txBufLength));
    }

    RKInt16C *wave_hi = (RKInt16C *)malloc(MOD->txBufSize);
    RKInt16C *wave_lo = (RKInt16C *)malloc(MOD->txBufSize);
    RKInt16C *x = wave_hi;
    RKInt16C *y = wave_lo;

    memset(wave_hi, 0, MOD->txBufSize);
    memset(wave_lo, 0, MOD->txBufSize);

    // emulate < 100% duty cycle
    const float chirpRate = 5.0e-6f;
    //const float chirpRate = 0.0f;
    for (ii = 0; ii < pwn; ii++) {
        m = chirpRate * ii * ii;
        x->i = (int16_t)(roundf(32000.0f * cosf(m)));
        x->q = (int16_t)(roundf(32000.0f * sinf(m)));
        x++;
    }
/*
    x = &wave_hi[pwn - 1];
    for (ii = 0; ii < pwn; ii++) {
        *y++ = *x--;
    }
*/
    memcpy(wave_lo, wave_hi, MOD->txBufSize);

    // 0's & 2's
    for (ii = 0; ii < NUM_TX_DMA_BUFS; ii += 4) {
        memcpy(MOD->txDmaBuf[ii    ].usrBuf, wave_hi, MOD->txBufSize);
        memcpy(MOD->txDmaBuf[ii + 2].usrBuf, wave_lo, MOD->txBufSize);
    }
    
    // Now we scale the samples
/*
    x = wave_hi;
    y = wave_lo;
    for (ii = 0; ii < pwn; ii++) {
        x->i >>= 1;
        x->q >>= 1;
        y->i >>= 1;
        y->q >>= 1;
        x++;
        y++;
    }
*/
    // 1's & 3's
    for (ii = 1; ii < NUM_TX_DMA_BUFS; ii += 4) {
        memcpy(MOD->txDmaBuf[ii    ].usrBuf, wave_hi, MOD->txBufSize);
        memcpy(MOD->txDmaBuf[ii + 2].usrBuf, wave_lo, MOD->txBufSize);
    }

    free(wave_hi);
    free(wave_lo);

    return 0;
}


int makeHops(MODULE_RESRC *MOD) {
    int j, k;

    // (2 x int16_t) = (RKInt16C) = (4 bytes) per I/Q samples
    const int txBufLength = MOD->txBufSize / sizeof(RKInt16C);
    const int pwn = min(1000, txBufLength);

    if (MOD->verb) {
        
        RKLog("%s Expected pulsewidth = " UNDERLINE("%.2f us") " / " UNDERLINE("%.2f km") "\n",
              MOD->name,
              (float)pwn * 1.0e6f / MOD->p716xGlobalParams.brdClkFreq,
              (float)pwn * 1.5e5f / MOD->p716xGlobalParams.brdClkFreq);
        RKLog("%s Buffer usage = " UNDERLINE("%.2f %") " (pwn = %s / %s)\n", MOD->name, (float)pwn / txBufLength * 100.0f, RKIntegerToCommaStyleString(pwn), RKIntegerToCommaStyleString(txBufLength));
    }

    const int nHops = 1;
    const float bw = 5.0e6f;
    float freq;
    float omega;
    float omegaStride = bw / (float)nHops;

    RKInt16C *wave = (RKInt16C *)malloc(MOD->txBufSize);
    memset(wave, 0, MOD->txBufSize);

    if (nHops * 2 > NUM_TX_DMA_BUFS) {
        RKLog("%s Error. Cannot fit %d hops in TX buffer.\n", MOD->name);
        return 0;
    }

    // Make the hops
    RKLog("%s Frequency Hops:\n", MOD->name);
    for (j = 0; j < nHops; j++) {
        //freq = -0.5f * bw  + (j + 1) * omegaStride;
        freq = 0.2e6f;
        omega = 2.0f * M_PI * freq / MOD->p716xGlobalParams.brdClkFreq;
        RKLog(">%s f[%d] = %+6.2f MHz\n", MOD->name, j, 1.0e-6 * freq);
        RKInt16C *x = wave;
        for (k = 0; k < pwn; k++) {
            x->i = (int16_t)(roundf(32000.0f * cosf(omega * k)));
            x->q = (int16_t)(roundf(32000.0f * sinf(omega * k)));
            x++;
        }
        // Each hop has two pulses
        memcpy(MOD->txDmaBuf[2 * j    ].usrBuf, wave, MOD->txBufSize);
        memcpy(MOD->txDmaBuf[2 * j + 1].usrBuf, wave, MOD->txBufSize);
    }

    // Duplicate for the remaining buffers
    for (j = 2 * nHops; j < NUM_TX_DMA_BUFS; j += 2 * nHops) {
        for (k = 0; k < 2 * nHops; k++) {
            memcpy(MOD->txDmaBuf[j + k].usrBuf, MOD->txDmaBuf[k].usrBuf, pwn * 2 * sizeof(int16_t));
        }
    }

    free(wave);

    // Set the trigger to match the pulse width
    MOD->trig->port[6].width = pwn + 5;
    MOD->trig->port[7].width = pwn + 5;
    
    return 0;
}

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *userInput) {
    MODULE_RESRC *MOD = NULL;

    // ---------------------------------------------- alloc + init -----------------------------------------------
    if (moduleAlloc(&MOD)) {
        RKLog("Error. Unbable to allocate transceiver.\n");
        exit(EXIT_FAILURE);
    }

    // Override other parameters here
    //MOD->verb = 3;
    MOD->rxGateCount = 5000;
    MOD->radar = radar;

    if (moduleInit(MOD)) {
        exit(EXIT_FAILURE);
    }

    // Wait for clocks to lock
    DWORD status;
    if ( !MOD->useInternalClock )
    {
        RKLog( "%s Waiting for REF clock to lock ...", MOD->name );
        int s = 0;
        do
        {
            P716x_REG_READ( MOD->p716xRegs.clockControlStatus, status );
            usleep( 10000 );
            if (++s % 100 == 0) {
                RKLog( ">%s sleep %.2f  %x", MOD->name, s * 1.0f, status );
            }
        } while ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED == 0 ) ||
                 ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED == 0 ) );
        RKLog( "%s Clocks locked.  status = %x", MOD->name, status );
    }

    // -------------------------------------------------- body ---------------------------------------------------

<<<<<<< HEAD
    RKSetProgramName("iRadar");
    RKSetWantScreenOutput(true);
    RKLog("Hello");

    //MOD->verb = 3;
    MOD->rxGateCount = 40000;
    setPRT(MOD, 0.5e-3);
    
    rxInit(MOD);
=======
    setPRT(MOD, 0.0002);
>>>>>>> e0e87cde7e32b88fe26038aafb198228ef059150

    //setDualPRT(MOD, 0.5e-3, 0.25e-3);

    MOD->trig->port[TRIG_PORT_SYNC].delay = 0;
<<<<<<< HEAD
    MOD->trig->port[TRIG_PORT_TX].delay = 900;
    MOD->trig->port[TRIG_PORT_TX].width = 20000;
    MOD->trig->port[TRIG_PORT_RX].delay = 828;
=======
    MOD->trig->port[TRIG_PORT_TX].delay = 800;
    MOD->trig->port[TRIG_PORT_RX].delay = 1120;
    MOD->trig->port[6].delay = 1030;
    MOD->trig->port[7].delay = 1030;

>>>>>>> e0e87cde7e32b88fe26038aafb198228ef059150
    trigModuleUpdate(MOD->trig);

    startModule(MOD);

    return (RKTransceiver *)MOD;
}

int pentekTransceiverExec(RKTransceiver transceiver, const char *input, char *response) {
    if (transceiver == NULL) {
        RKLog("Transceiver has not been initialized.\n");
        return -1;
    }
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    RKLog("%s received '%s'", MOD->name, input);
    int k;
    uint32_t u32;
    uint32_t key;
    uint32_t value;

    if ((MOD->state & ModuleStateTransceiverReady) != ModuleStateTransceiverReady) {
        RKLog("%s Not ready yet.\n", MOD->name);
        return -1;
    }

    if (!strcmp(input, "disconnect")) {
        if (MOD->state & ModuleStateActive) {
            MOD->state ^= ModuleStateActive;
        }
    } else if (!strcmp(input, "stat")) {

    } else if (input[0] == 't') {
        switch (input[1]) {
            case 'r':
                k = sscanf(input + 2, "%d", &u32);
                if (k == 1) {
                    sprintf(response, "ACK. RX delay -> %d", u32);
                    MOD->trig->port[TRIG_PORT_RX].delay = u32;
                    trigModuleUpdate(MOD->trig);
                } else {
                    sprintf(response, "NAK. Need an integer paramter");
                }
                break;

            case 't':
                k = sscanf(input + 2, "%d %d", &key, &value);
                if (k == 2) {
                    sprintf(response, "ACK. Trig[%d] delay -> %d",key, value);
                    RKLog("%s %s", MOD->name, response);
                    MOD->trig->port[key].delay = value;
                    trigModuleUpdate(MOD->trig);
                }
                break;

            case 'w':
                k = sscanf(input + 2, "%d %d", &key, &value);
                if (k == 2) {
                    sprintf(response, "ACK. Trig[%d] delay -> %d",key, value);
                    RKLog("%s %s", MOD->name, response);
                    MOD->trig->port[key].width = value;
                    trigModuleUpdate(MOD->trig);
                }
                break;

            case 'y':
                trigModuleStart(MOD->trig);
                break;

            case 'z':
                trigModuleStop(MOD->trig);
                break;

            default:
                sprintf(response, "NAK. Unsupported command.");
                break;
        }
        RKLog("%s %s", MOD->name, response);
    }
    return 0;
}

int pentekTransceiverFree(RKTransceiver transceiver) {
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    return 0;
}

/**************************************************************************/
