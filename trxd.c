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
    const int pwn = min(400, txBufLength);

    MOD->txGateCount = pwn * MOD->p716xGlobalParams.clockAFreq / MOD->p716xGlobalParams.clockBFreq / MOD->ddcDecimation;

    if (MOD->verb) {
        RKLog("%s Expected pulsewidth = " UNDERLINE("%.2f us") " / " UNDERLINE("%.2f km") "\n",
              MOD->name,
              (float)pwn * 1.0e6f / MOD->p716xGlobalParams.clockBFreq,
              (float)pwn * 1.5e5f / MOD->p716xGlobalParams.clockBFreq);
        RKLog(">%s Buffer usage = " UNDERLINE("%.2f %") " (pwn = %s / %s)\n", MOD->name, (float)pwn / txBufLength * 100.0f, RKIntegerToCommaStyleString(pwn), RKIntegerToCommaStyleString(txBufLength));
        RKLog(">%s Loop-back TX sample count = %s\n", MOD->name, RKIntegerToCommaStyleString(MOD->txGateCount));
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
        freq = 0.0f;
        omega = 2.0f * M_PI * freq / MOD->p716xGlobalParams.clockBFreq;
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

    // Set the external triggers to match the pulse width
    for (j = 0; j < 8; j++) {
        MOD->trig->port[j].width = pwn + 4;
    }

    trigModuleUpdate(MOD->trig);

    return 0;
}

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *input) {
    MODULE_RESRC *MOD = NULL;

    // ---------------------------------------------- alloc + init -----------------------------------------------
    if (moduleAlloc(&MOD)) {
        RKLog("Error. Unbable to allocate transceiver.\n");
        exit(EXIT_FAILURE);
    }

    // Override other parameters here
    //MOD->verb = 3;
    MOD->radar = radar;

    double prt = 0.0002;
    float fs = 50.0e6;
    
    int capacity = RKGetPulseCapacity(radar);
    int gateCount = capacity;

    // Parse out input parameters
    if (input) {
        RKLog("%s Input = %s\n", MOD->name, (char *)input);
        char *sb = (char *)input, *se = NULL, *sv = NULL;
        while (*sb == ' ') {
            sb++;
        }
        while ((se = strchr(sb, ' ')) != NULL) {
            sv = se + 1;
            switch (*sb) {
                case 'f':
                    prt = 1.0 / (double)atof(sv);
                    if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
                        RKLog(">prf = %s Hz", RKIntegerToCommaStyleString((long)(1.0f / prt)));
                    }
                    break;
                case 'F':
                    fs = atof(sv);
                    if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
                        RKLog(">fs = %s Hz", RKIntegerToCommaStyleString((long)fs));
                    }
                    break;
                case 'g':
                    gateCount = atoi(sv);
                    if (gateCount > capacity) {
                        RKLog("Warning. gateCount %s is clamped to the capacity %s",
                              RKIntegerToCommaStyleString(gateCount), RKIntegerToCommaStyleString(capacity));
                        gateCount = capacity;
                    }
                    if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
                        RKLog(">gateCount = %s", RKIntegerToCommaStyleString((long)gateCount));
                    }
                    break;
            }
            sb = strchr(sv, ' ');
            if (sb == NULL) {
                break;
            } else {
                while (*sb == ' ') {
                    sb++;
                }
            }
        }
    }

    // Change other values of MOD from default
    //MOD->verb = 3;

    // Initialize the hardware module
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
        } while ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) == 0 ||
                 ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) == 0 );
        RKLog( "%s Clocks locked.  status = %x", MOD->name, status );
    }

    // -------------------------------------------------- body ---------------------------------------------------


    setPRT(MOD, prt);

    MOD->trig->port[TRIG_PORT_SYNC].delay = 0;
    MOD->trig->port[TRIG_PORT_TX].delay = 800;
    MOD->trig->port[TRIG_PORT_RX].delay = 1120;
    for (int j = 0; j < 8; j++) {
        MOD->trig->port[j].delay = 1026;
    }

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
    if (MOD->verb > 1) {
        RKLog("%s received '%s'", MOD->name, input);
    }
    int k;
    uint32_t u32;
    uint32_t key;
    uint32_t value;

    if ((MOD->state & ModuleStateTransceiverReady) != ModuleStateTransceiverReady) {
        RKLog("%s Not ready yet.\n", MOD->name);
        return -1;
    }

    if (!strcmp(input, "disconnect")) {

        stopModule(MOD);
        RKLog("%s stopped.\n", MOD->name);
        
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
    return exitHandler(MOD);
}

/**************************************************************************/
