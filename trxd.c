/* This is the main script
 *
 * Should have no pentek API calls here.
 *
 */

#include "trxd.h"

// include some outside functions
#include "trxd_fn.c"
#include "trxd_trig.c"

int loadWaveform(MODULE_RESRC *MOD) {
    // Convert samples to the required format
    
    // generate channel-packed IQ data
    int ii = 0;
    float m;

    // (2 x int16_t) = (cint16_t) = (4 bytes) per I/Q samples
    const int txBufLength = MOD->txBufSize / sizeof(cint16_t);
    const int pwn = min(2000, txBufLength);
    
    if (MOD->verb) {
        RKLog("Expected pulsewidth = " UNDERLINE("%.2f us") "\n", (float)pwn * 1.0e6f / MOD->p716xGlobalParams.brdClkFreq);
        RKLog("Buffer usage = " UNDERLINE("%.2f %") " (pwn = %s / %s)\n", (float)pwn / txBufLength * 100.0f, RKIntegerToCommaStyleString(pwn), RKIntegerToCommaStyleString(txBufLength));
    }

    cint16_t *wave_hi = (cint16_t *)malloc(MOD->txBufSize);
    cint16_t *wave_lo = (cint16_t *)malloc(MOD->txBufSize);
    cint16_t *x = wave_hi;
    cint16_t *y = wave_lo;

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

    // (2 x int16_t) = (cint16_t) = (4 bytes) per I/Q samples
    const int txBufLength = MOD->txBufSize / sizeof(cint16_t);
    const int pwn = min(20000, txBufLength);

    if (MOD->verb) {
        
        RKLog("Expected pulsewidth = " UNDERLINE("%.2f us") "\n", (float)pwn * 1.0e6f / MOD->p716xGlobalParams.brdClkFreq);
        RKLog("Buffer usage = " UNDERLINE("%.2f %") " (pwn = %s / %s)\n", (float)pwn / txBufLength * 100.0f, RKIntegerToCommaStyleString(pwn), RKIntegerToCommaStyleString(txBufLength));
    }

    const int nHops = 8;
    const float bw = 5.0e6f;
    float freq;
    float omega;
    float omegaStride = bw / (float)nHops;

    cint16_t *wave = (cint16_t *)malloc(MOD->txBufSize);
    memset(wave, 0, MOD->txBufSize);

    for (j = 0; j < nHops; j++) {
        freq = -0.5f * bw  + j * omegaStride;
        omega = 2.0f * M_PI * freq / MOD->p716xGlobalParams.brdClkFreq;
        RKLog("j = %d   f = %.2f MHz\n", j, 1.0e-6 * freq);
        cint16_t *x = wave;
        for (k = 0; k < pwn; k++) {
            x->i = (int16_t)(roundf(32000.0f * cosf(omega * k)));
            x->q = (int16_t)(roundf(-32000.0f * sinf(omega * k)));
            x++;
        }
        memcpy(MOD->txDmaBuf[2 * j].usrBuf, wave, MOD->txBufSize);
        memcpy(MOD->txDmaBuf[2 * j + 1].usrBuf, wave, MOD->txBufSize);
    }

    free(wave);

}


/**************************************************************************/

int main(int argc, char **argv) {
    
    DWORD                status           = PTK716X_STATUS_OK;
    MODULE_RESRC        *MOD              = NULL;

    int                  ret;

    // ---------------------------------------------- alloc + init -----------------------------------------------

    if ((ret = moduleAlloc(&MOD)) != 0) { return ret; }
    if ((ret = moduleInit(MOD)) != 0) { return ret; }

    // -------------------------------------------------- body ---------------------------------------------------

    //MOD->verb = 3;
    MOD->rxGateCount = 40000;
    setPRT(MOD, 0.5e-3);
    
    rxInit(MOD);

    //setDualPRT(MOD, 0.5e-3, 0.25e-3);

    MOD->trig->port[0].delay = 1100;
    MOD->trig->port[0].width = 1000;
    MOD->trig->port[1].delay = 1100;
    MOD->trig->port[1].width = 1001;
    MOD->trig->port[2].delay = 1100;
    MOD->trig->port[2].width = 20500;
    MOD->trig->port[3].delay = 800;
    MOD->trig->port[3].width = 1000;
    MOD->trig->port[4].width = 1000;
    MOD->trig->port[5].width = 1000;
    MOD->trig->port[6].width = 1000;
    MOD->trig->port[7].width = 1000;
    MOD->trig->port[8].width = 1000;
    MOD->trig->port[TRIG_PORT_SYNC].delay = 0;
    MOD->trig->port[TRIG_PORT_TX].delay = 900;
    MOD->trig->port[TRIG_PORT_TX].width = 20000;
    MOD->trig->port[TRIG_PORT_RX].delay = 828;

    trigModuleUpdate(MOD->trig);

    // -------------------------------------------- other threads ------------------------------------------------
    
    startModule(MOD);

    waitUntilModuleEnded(MOD);
    
    // done
    return exitHandler(MOD);
}

