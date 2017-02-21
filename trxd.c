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

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *input) {
    MODULE_RESRC *MOD = NULL;

    // Allocate and initialize the transceiver board
    if (moduleAlloc(&MOD)) {
        RKLog("Error. Unbable to allocate transceiver.\n");
        exit(EXIT_FAILURE);
    }

    // Default parameters
    //double prt = 1.0 / 4000.0;
    double prt = 0.001;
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

    // Change other values of MOD from default. Radar has default parameters in preference
    MOD->verb = 1;
    MOD->radar = radar;
    MOD->ddcDecimation = 4;
    MOD->maxRxGateCount = 32768;

    // Any custom GPIO port delays
    MOD->trig->port[TRIG_PORT_TX].delay = 800;
    MOD->trig->port[TRIG_PORT_RX].delay = 1150;
//    MOD->trig->port[TRIG_PORT_RX].delay = 1050;
    for (int j = 0; j < 8; j++) {
        MOD->trig->port[j].delay = 1026;
    }

    // Initialize the board module
    if (moduleInit(MOD)) {
        RKLog("%s Error. Unbable to initialize transceiver.\n", MOD->name);
        exit(EXIT_FAILURE);
    }

    RKWaveform *waveform;

    waveform = RKWaveformInitWithCountAndDepth(22, 200);
    RKWaveformMakeHops(waveform, TRXD_BRD_CLK_FREQ, 40.0e6);

    loadWaveform(MOD, waveform);

    waveform->depth /= MOD->ddcDecimation;
    RKWaveformMakeHops(waveform, TRXD_BRD_CLK_FREQ / MOD->ddcDecimation, 40.0e6);

    RKSetWaveform(radar, waveform, 0, MOD->maxRxGateCount);

    free(waveform);

    //makeHops( MOD, 40.0e6, 11 );


    // Custom PRT
    setPRT(MOD, prt);

    txInit(MOD);

    rxInit(MOD);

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
    char str[64], s1[64], s2[64];

    if ((MOD->state & ModuleStateTransceiverReady) != ModuleStateTransceiverReady) {
        RKLog("%s Not ready yet.\n", MOD->name);
        return -1;
    }

    switch (input[0]) {
        case 'd':
            // Required to process "disconnect"
            if (!strcmp(input, "disconnect")) {
                stopModule(MOD);
                RKLog("%s stopped.\n", MOD->name);
            }
            break;

        case 'o':
            // Offset
            k = sscanf(input + 1, "%d %d", &key, &value);
            if (k == 2 && key < 3) {
                sprintf(response, "ACK. Offset[%d] -> %d" RKEOL, key, value);
                MOD->p716xDdcParams[ key ].iDataPreOffset = value;
                MOD->p716xDdcParams[ key ].qDataPreOffset = value;
                P716xInitDdcRegs( &MOD->p716xDdcParams[ key ], &MOD->p716xDdcRegs, key, MOD->p716xGlobalParams.brdClkFreq );
            } else if (k == 1 && key < 3) {
                sprintf(response, "ACK. Offset[%d] -> %d" RKEOL, key, MOD->p716xDdcParams[ key ].iDataPreOffset);
            } else {
                sprintf(response, "NAK. Unable to process." RKEOL);
            }
            break;

        case 'r':
            // Registers
            sprintf(response, "ACK. rxLost = %d %d %d" RKEOL, MOD->rxLost[0], MOD->rxLost[1], MOD->rxLost[2]);
            break;

        case 's':
            // Status string
            sprintf(response, "rxTic = %u %u %u  %u" RKEOL, MOD->rxTic[0], MOD->rxTic[1], MOD->rxTic[2], MOD->trigCounter);
            break;

        case 'T':
            MOD->trigCounter++;
            sprintf(response, "tirgCounter -> %llu" RKEOL, MOD->trigCounter);
            break;

        case 't':
            // Trigger module: tr, tt, td, tw
            switch (input[1]) {
                case 'r':
                    // RX port
                    k = sscanf(input + 2, "%d", &u32);
                    if (k == 1) {
                        sprintf(response, "ACK. RX delay -> %d" RKEOL, u32);
                        MOD->trig->port[TRIG_PORT_RX].delay = u32;
                        trigModuleUpdate(MOD->trig);
                    } else {
                        sprintf(response, "ACK. RX delay = %d" RKEOL, MOD->trig->port[TRIG_PORT_RX]);
                    }
                    break;

                case 't':
                    // TX port
                    k = sscanf(input + 2, "%d", &u32);
                    if (k == 1) {
                        sprintf(response, "ACK. TX delay -> %d" RKEOL, u32);
                        MOD->trig->port[TRIG_PORT_TX].delay = u32;
                        trigModuleUpdate(MOD->trig);
                    } else {
                        sprintf(response, "ACK. TX delay = %d" RKEOL, MOD->trig->port[TRIG_PORT_TX]);
                    }
                    break;

                case 'd':
                    // Delay of specific port
                    k = sscanf(input + 2, "%d %d", &key, &value);
                    if (k == 2) {
                        sprintf(response, "ACK. Trig[%d] delay -> %d" RKEOL, key, value);
                        RKLog("%s %s", MOD->name, response);
                        MOD->trig->port[key].delay = value;
                        trigModuleUpdate(MOD->trig);
                    } else if (k == 1) {
                        sprintf(response, "ACK. Trig[%d] delay = %d" RKEOL, key, MOD->trig->port[key].delay);
                    }
                    break;

                case 'p':
                    // Padding of specific port
                    break;

                case 'w':
                    // Width of specific port
                    k = sscanf(input + 2, "%d %d", &key, &value);
                    if (k == 2) {
                        sprintf(response, "ACK. Trig[%d] width -> %d" RKEOL, key, value);
                        RKLog("%s %s", MOD->name, response);
                        MOD->trig->port[key].width = value;
                        trigModuleUpdate(MOD->trig);
                    } else if (k == 1) {
                        sprintf(response, "ACK. Trig[%d] width = %d" RKEOL, key, MOD->trig->port[key].width);
                    }
                    break;

                case 'y':
                    trigModuleStart(MOD->trig);
                    break;

                case 'z':
                    trigModuleStop(MOD->trig);
                    break;
                    
                default:
                    sprintf(response, "NAK. Unsupported command." RKEOL);
                    break;
            }
            RKLog("%s %s", MOD->name, response);
            break;

        case 'w':
            // Waveform
            strncpy(str, input + (input[1] == ' ' ? 2 : 1), 63);
            if (str[0] == 'h') {

                // Hope type
                strncpy(s1, str + 1, 2);
                strncpy(s2, str + 3, 2);
                key = atoi(s1);
                value = atoi(s2);
                RKLog("%s Command %s --> '%s' --> %d MHz in %d hops\n", MOD->name, input, str, key, value);
                stopPulsing(MOD);
                makeHops(MOD, 1.0e6 * (double)key, value);
                txInit(MOD);
                rxInit(MOD);
                startPulsing(MOD);

            } else if (str[0] == 'w') {

                // Windowed LFM

            } else if (str[0] == 'r') {

                // Rectangular LFM

            }
            break;

        default:
            break;
    }

    return 0;
}

int pentekTransceiverFree(RKTransceiver transceiver) {
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    return exitHandler(MOD);
}

/**************************************************************************/
