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

#define ORANGE  "ff9900"
#define GREEN   "00ff00"

// User parameters in a struct
typedef struct system_preference {
    char           name[RKNameLength];
    char           filePrefix[RKNameLength];
    float          wavelength;
    int            coresForPulseCompression;
    int            coresForProductGenerator;
    int            prf;
    int            fs;
    int            gateCount;
    int            verbose;
    bool           doNotWrite;
    bool           useLoopback;
    char           pedzyHost[256];
    char           tweetaHost[256];
    char           pedestalMode[256];
    unsigned int   triggerDelay[TRIG_COUNT];
    unsigned int   triggerPadding[TRIG_COUNT];
    float          calibrationZ[2][RKMaxFilterCount];
    float          calibrationD[RKMaxFilterCount];
    float          calibrationP[RKMaxFilterCount];
    float          noise[2][RKMaxFilterCount];
    double         latitude;
    double         longitude;
    double         IFtoRFPowerOffsetdB;
    char           shortcutNames[16][RKNameLength];
    char           shortcutCommand[16][RKMaximumStringLength];
} SystemPreference;

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *input) {
    int j;
    MODULE_RESRC *MOD = NULL;

    // Allocate and initialize the transceiver board
    if (moduleAlloc(&MOD)) {
        RKLog("Error. Unbable to allocate transceiver.\n");
        exit(EXIT_FAILURE);
    }

    SystemPreference *desc = (SystemPreference *)input;

    // Default parameters
    double prt = 0.001;
    int capacity = RKGetPulseCapacity(radar);
    int gateCount = capacity;

    // Parse out input parameters
    if (desc->prf) {
        prt = 1.0 / desc->prf;
        if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
            RKLog(">%s prf = %s Hz", MOD->name, RKIntegerToCommaStyleString((long)(1.0f / prt)));
        }
    }
    if (desc->useLoopback) {
        MOD->useLoopback = true;
        RKLog(">loopback = true\n");
        if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
            RKLog(">loopback = true\n");
        }
    }
    MOD->verb = desc->verbose;
    if (desc->gateCount) {
        gateCount = desc->gateCount;
        if (gateCount > capacity) {
            RKLog("Warning. gateCount %s is clamped to the capacity %s",
                  RKIntegerToCommaStyleString(gateCount), RKIntegerToCommaStyleString(capacity));
            gateCount = capacity;
        }
    }

    // Change other values of MOD from default. Radar has default parameters in preference
    MOD->radar = radar;
    MOD->ddcDecimation = 4;
    MOD->maxRxGateCount = 20000;

    // Any custom GPIO port delays
    for (j = 0; j < TRIG_COUNT; j++) {
        MOD->trig->port[j].delay = desc->triggerDelay[j];   // This is actual registers on the Gate array
        MOD->triggerPadding[j] = desc->triggerPadding[j];   // This is for later adjustments of the width
    }
    // Overide others that I don't want users to change at all
    MOD->trig->port[TRIG_PORT_SYNC].delay = 0;
    MOD->triggerPadding[TRIG_PORT_SYNC] = 0;
    MOD->triggerPadding[TRIG_PORT_RX] = 0;

    MOD->powerOffset = desc->IFtoRFPowerOffsetdB;

    MOD->userResource = desc;
    
    // Initialize the board module
    if (moduleInit(MOD)) {
        RKLog("%s Error. Unbable to initialize transceiver.\n", MOD->name);
        exit(EXIT_FAILURE);
    }

    setPRT(MOD, prt);

    makeHops(MOD, 0.0, 1.0e-6, 1);
    txInit(MOD);
    rxInit(MOD);
    startModule(MOD);

    usleep(100000);

    stopModule(MOD);

    // Evaluate if the transceiver can work properply
    j = RKPreviousModuloS(MIN(MOD->dmaIndices [0], MOD->dmaIndices[1]), NUM_RX_DMA_BUFS);
    if (MOD->rxTic[0][j] == 0 || MOD->rxTic[1][j] == 0) {
        RKLog("%s Error. Transmit-receive chain does not behave correctly.\n", MOD->name);
        // Option 1: Send a message to client for shutdown or something
        // Option 2: Send a delayed shutdown and have pedzy / talia wake me up later.
        RKLog("%s rxTic = {%s, %s} (j = %d)\n", MOD->name, RKIntegerToCommaStyleString(MOD->rxTic[0][j]), RKIntegerToCommaStyleString(MOD->rxTic[1][j]), j);
    } else {
        RKLog("%s Checked. rxTic = {%s, %s} (j = %d)\n", MOD->name, RKIntegerToCommaStyleString(MOD->rxTic[0][j]), RKIntegerToCommaStyleString(MOD->rxTic[1][j]), j);
    }

    usleep(50000);

    makeHops(MOD, 40.0e6, 0.5e-6, 11);
    txInit(MOD);
    rxInit(MOD);
    startModule(MOD);

    return (RKTransceiver *)MOD;
}

int pentekTransceiverExec(RKTransceiver transceiver, const char *input, char *feedback) {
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
    double fval1, fval2;

    if ((MOD->state & ModuleStateTransceiverReady) != ModuleStateTransceiverReady) {
        RKLog("%s Not ready yet.\n", MOD->name);
        if (feedback != NULL) {
            sprintf(feedback, "NAK. Not ready yet." RKEOL);
        }
        return -1;
    }

    RKRadar *radar = MOD->radar;
    SystemPreference *pref = (SystemPreference *)MOD->userResource;

    char *response = MOD->response;

    switch (input[0]) {
        case 'd':
            // Required to process "disconnect"
            if (!strcmp(input, "disconnect")) {
                stopModule(MOD);
                RKLog("%s stopped.\n", MOD->name);
            }
            break;

        case 'h':
            if (feedback == NULL) {
                return -1;
            }
            k = sprintf(response,
                        UNDERLINE("o") " - sets the DDC offset.\n"
                        UNDERLINE("r") " - gets receive counters.\n"
                        UNDERLINE("prt") " [VALUE] - sets PRT to VALUE in seconds.\n"
                        UNDERLINE("prf") " [VALUE] - sets PRF to Value in Hz.\n"
                        UNDERLINE("tr") " [VALUE] - sets the RX trigger delay to VALUE clock cycles.\n"
                        UNDERLINE("tt") " [VALUE] - sets the TX trigger delay to VALUE clock cycles.\n"
                        UNDERLINE("td") " [PORT] [VALUE] - sets the trigger delay of PORT to VALUE clock cycles.\n"
                        UNDERLINE("tw") " [VALUE] - sets the trigger width to VALUE in clock cycles.\n"
                        UNDERLINE("ty") " - starts the trigger module.\n"
                        UNDERLINE("tz") " - stops the trigger module.\n"
                        UNDERLINE("w") " [WAVEFORM_NAME] - sets the waveform acoording to a pseudo-name in the convention:\n"
                        "    h[BB][HH][WWW] - [BB] MHz distributed over [HH] hops with pulsewidth of [WWW] us.,\n"
                        "                     [WWW] is assumed 1 if not supplied.\n"
                        "        e.g.,\n"
                        "            h4011 - 40-MHz bandwidth over 11 hops using 1-us pulses.\n"
                        "            h40112 - 40-MHz bandwidth over 11 hops using 2-us pulses.\n"
                        "            h2005.1 - 20-MHz bandwidth over 5 hops using 0.1-us pulses.\n"
                        RKEOL);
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
            sprintf(response, "ACK. rxLost = %lu %lu" RKEOL, MOD->rxLost[0], MOD->rxLost[1]);
            break;

        case 'p':
            // Change PRT
            if (!strncmp(input, "prt", 3)) {
            //                //user->radar->transceiverExec(user->radar->transceiver, O->cmd, string);
                k = sscanf(input + 3, "%lf %lf", &fval1, &fval2);
                if (k == 2) {
                    RKLog("%s Changing PRT to %.4f + %.4f ms ...\n", MOD->name, fval1, fval2);
                    setDualPRT(MOD, fval1, fval2);
                    stopModule(MOD);
                    startModule(MOD);
                    sprintf(response, "ACK. PRT = %s / %s ms" RKEOL, RKFloatToCommaStyleString(1.0e3 * fval1), RKFloatToCommaStyleString(1.0e3 * fval2));
                } else {
                    RKLog("%s %s Changing PRT to %.4f s ...\n", MOD->name, fval1);
                    setPRT(MOD , fval1);
                    stopModule(MOD);
                    startModule(MOD);
                    sprintf(response, "ACK. PRT = %s ms" RKEOL, RKFloatToCommaStyleString(1.0e3 * fval1));
                }
            } else if (!strncmp(input, "prf", 3)) {
                k = sscanf(input + 3, "%lf %lf", &fval1, &fval2);
                fval1 = round(fval1);
                if (k == 2) {
                    fval2 = roundf(fval2);
                    RKLog("%s Changing PRF to %s + %s Hz ...\n", MOD->name, RKIntegerToCommaStyleString((long)fval1), RKIntegerToCommaStyleString((long)fval2));
                    setDualPRT(MOD, 1.0 / fval1, 1.0 / fval2);
                    stopModule(MOD);
                    startModule(MOD);
                    sprintf(response, "ACK. PRF = %s / %s Hz" RKEOL, RKIntegerToCommaStyleString((long)fval1), RKIntegerToCommaStyleString((long)fval2));
                } else {
                    RKLog("%s Changing PRF to %s Hz ...\n", MOD->name, RKIntegerToCommaStyleString((long)fval1));
                    setPRT(MOD , 1.0 / fval1);
                    stopModule(MOD);
                    startModule(MOD);
                    sprintf(response, "ACK. PRF = %s Hz" RKEOL, RKIntegerToCommaStyleString((long)fval1));
                }
            }
            break;

        case 's':
            // Status string
            k = RKPreviousModuloS(MOD->dmaIndices[0], NUM_RX_DMA_BUFS);
            sprintf(response, "rxTic = %s / %s   counters = %s (ReadyFlow) / %s (User)   State:0x%04x" RKEOL,
                    RKIntegerToCommaStyleString(MOD->rxTic[0][k]),
                    RKIntegerToCommaStyleString(MOD->rxTic[1][k]),
                    RKIntegerToCommaStyleString(MOD->triggerCounter),
                    RKIntegerToCommaStyleString(MOD->sampleCounter),
                    MOD->state);
            break;

        case 'T':
            MOD->triggerCounter--;
            MOD->sampleCounter--;
            sprintf(response, "tirgCounter -> %lu" RKEOL, MOD->triggerCounter);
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
                        sprintf(response, "ACK. RX delay = %d" RKEOL, MOD->trig->port[TRIG_PORT_RX].delay);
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
                        sprintf(response, "ACK. TX delay = %d" RKEOL, MOD->trig->port[TRIG_PORT_TX].delay);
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
                    k = sscanf(input + 2, "%d %d", &key, &value);
                    if (k == 2) {
                        sprintf(response, "ACK. Trig[%d] padding -> %d" RKEOL, key, value);
                        RKLog("%s %s", MOD->name, response);
                        MOD->triggerPadding[key] = value;
                        MOD->trig->port[key].width = MOD->txGateCount + MOD->triggerPadding[key];
                        trigModuleUpdate(MOD->trig);
                    } else if (k == 1) {
                        sprintf(response, "ACK. Trig[%d] padding = %d" RKEOL, key, MOD->triggerPadding[key]);
                    }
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
                    startModule(MOD);
                    sprintf(response, "ACK. Transceiver started." RKEOL);
                    break;

                case 'z':
                    //trigModuleStop(MOD->trig);
                    stopModule(MOD);
                    sprintf(response, "ACK. Transceiver stopped." RKEOL);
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

                // Hop type
                strncpy(s1, str + 1, 2); // [BB]
                strncpy(s2, str + 3, 2); // [HH]
                key = atoi(s1);          // bandwidth
                value = atoi(s2);        // number of hops
                if (str[5] != '\0') {
                    fval1 = atof(str + 5);   // pulsewidth
                } else {
                    fval1 = 0.5;
                }
                RKLog("%s Command %s --> '%s' --> %d MHz in %d hops %.1f us\n", MOD->name, input, str, key, value, fval1);
                stopModule(MOD);
                usleep(50000);
                makeHops(MOD, 1.0e6 * (double)key, 1.0e-6 * fval1, value);
                txInit(MOD);
                rxInit(MOD);
                startModule(MOD);
                sprintf(response, "ACK. Waveform '%s' --> %d MHz / %d hops %.1f us." RKEOL, str, key, value, fval1 );

            } else if (str[0] == 'w') {

                // Windowed LFM

            } else if (str[0] == 's') {

                // Rectangular Single Tone
                strncpy(s1, str + 1, 3); // [WWW]
                if (strlen(s1) == 2) {
                    fval1 = atof(s1);
                } else {
                    fval1 = atof(s1) * 0.1;
                }
                stopModule(MOD);
                makeHops(MOD, 0.0f, 1.0e-6 * fval1, 1);
                txInit(MOD);
                rxInit(MOD);
                startModule(MOD);
                RKLog("%s Command %s --> '%s' --> %.1f us\n", MOD->name, input, str, fval1);
                sprintf(response, "ACK. Waveform '%s' --> %.1f us." RKEOL, str, fval1 );

            }
            break;

        case 'y':
            k = 0;
            //printf("pedestalMode = '%s'\n", pref->pedestalMode);
            radar->pedestalExec(radar->pedestal, pref->pedestalMode, response);
            if (!strncmp(response, "ACK", 3)) {
                k++;
            }
            radar->healthRelayExec(radar->healthRelay, "hv on", response);
            if (!strncmp(response, "ACK", 3)) {
                k++;
            }
            radar->healthRelayExec(radar->healthRelay, "led " GREEN " 0", response);
            if (!strncmp(response, "ACK", 3)) {
                k++;
            }
            radar->transceiverExec(radar->transceiver, "w h4011", response);
            if (!strncmp(response, "ACK", 3)) {
                k++;
            }
            if (k == 4) {
                RKLog("%s Everything goes.\n", MOD->name);
                sprintf(response, "ACK. Everything starts." RKEOL);
            } else {
                sprintf(response, "NAK. Some errors occurred  (k = %d)." RKEOL, k);
            }
            break;

        case 'z':
            k = 0;
            radar->pedestalExec(radar->pedestal, "stop", response);
            if (!strncmp(response, "ACK", 3)) {
                k++;
            }
            radar->healthRelayExec(radar->healthRelay, "hv off", response);
            if (!strncmp(response, "ACK", 3)) {
                k++;
            }
            radar->healthRelayExec(radar->healthRelay, "led " ORANGE " 2", response);
            if (!strncmp(response, "ACK", 3)) {
                k++;
            }
            if (k == 3) {
                RKLog("%s Everything stops.\n", MOD->name);
                sprintf(response, "ACK. Everything stops." RKEOL);
            } else {
                sprintf(response, "NAK. Some errors occurred  (k = %d)." RKEOL, k);
            }
            break;

        default:
            sprintf(response, "NAK. Not understood." RKEOL);
            break;
    }

    if (feedback != NULL) {
        strcpy(feedback, response);
    }
    return 0;
}

int pentekTransceiverFree(RKTransceiver transceiver) {
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    stopModule(MOD);
    return moduleFree(MOD);
}

