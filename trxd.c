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
    char           dataPath[RKNameLength];
    float          wavelength;
    int            coresForPulseCompression;
    int            coresForProductGenerator;
    int            prf;
    int            fs;
    int            gateCount;
    int            verbose;
    bool           doNotWrite;
    bool           useLoopback;
    bool           useInternalClock;
    char           pedzyHost[256];
    char           tweetaHost[256];
    char           defaultPedestalMode[256];
    char           defaultWaveform[RKNameLength];
    unsigned int   triggerDelay[TRIG_COUNT];
    unsigned int   triggerPadding[TRIG_COUNT];
    float          calibrationZ[2][RKMaxFilterCount];
    float          calibrationD[RKMaxFilterCount];
    float          calibrationP[RKMaxFilterCount];
    float          noise[2][RKMaxFilterCount];
    float          SNRThreshold;
    double         latitude;
    double         longitude;
    double         IFtoRFPowerOffsetdB;
    double         maximumDutyCycle;
    RKControl      controls[64];
} SystemPreference;

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *input) {
    int j, k;
    MODULE_RESRC *MOD = NULL;

    // Allocate and initialize the transceiver board
    if (moduleAlloc(&MOD)) {
        RKLog("Error. Unbable to allocate transceiver.\n");
        exit(EXIT_FAILURE);
    }

    SystemPreference *systemPreferences = (SystemPreference *)input;

    // Default parameters
    double prt = 0.001;
    int capacity = RKGetPulseCapacity(radar);
    int gateCount = capacity;

    // Parse out input parameters
    if (systemPreferences->prf) {
        prt = 1.0 / systemPreferences->prf;
        if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
            RKLog(">%s prf = %s Hz", MOD->name, RKIntegerToCommaStyleString((long)(1.0f / prt)));
        }
    }
    if (systemPreferences->useLoopback) {
        MOD->useLoopback = true;
        if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
            RKLog(">loopback = true\n");
        }
    }
    if (systemPreferences->useInternalClock) {
        MOD->useInternalClock = true;
        if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
            RKLog(">internalClock = true\n");
        }
    }
    MOD->verb = systemPreferences->verbose;
    if (systemPreferences->gateCount) {
        gateCount = systemPreferences->gateCount;
        if (gateCount > capacity) {
            RKLog("Warning. gateCount %s is clamped to the capacity %s",
                  RKIntegerToCommaStyleString(gateCount), RKIntegerToCommaStyleString(capacity));
            gateCount = capacity;
        }
    }

    // Change other values of MOD from default. Radar has default parameters in preference
    MOD->radar = radar;
    MOD->ddcDecimation = 4;
    MOD->maxRxGateCount = capacity;

    // Any custom GPIO port delays
    for (j = 0; j < TRIG_COUNT; j++) {
        MOD->trig->port[j].delay = systemPreferences->triggerDelay[j];   // This is actual registers on the Gate array
        MOD->triggerPadding[j] = systemPreferences->triggerPadding[j];   // This is for later adjustments of the width
    }
    // Overide others that I don't want users to change at all
    MOD->trig->port[TRIG_PORT_SYNC].delay = 0;
    MOD->triggerPadding[TRIG_PORT_SYNC] = 0;
    MOD->triggerPadding[TRIG_PORT_RX] = 0;

    MOD->powerOffset = systemPreferences->IFtoRFPowerOffsetdB;
    MOD->maximumDutyCycle = systemPreferences->maximumDutyCycle;

    MOD->userResource = systemPreferences;

    // Initialize the board module
    if (moduleInit(MOD)) {
        RKLog("%s Error. Unbable to initialize transceiver.\n", MOD->name);
        exit(EXIT_FAILURE);
    }

    setPRT(MOD, prt);

    makeHops(MOD, 0.0, 1.0e-6, 1);
    txInitWithRetry(MOD);
    rxInit(MOD);
    startModule(MOD);

    j = 0;
    k = 0;
    while ((j == 0 || MOD->rxTic[0][j] <= 250 || MOD->rxTic[1][j] <= 250) && k++ < 10) {
        j = RKPreviousModuloS(MIN(MOD->dmaIndices[0], MOD->dmaIndices[1]), NUM_RX_DMA_BUFS);
        usleep(100000);
    }

    stopModule(MOD);

    // Evaluate if the transceiver can work properply
    j = RKPreviousModuloS(MIN(MOD->dmaIndices[0], MOD->dmaIndices[1]), NUM_RX_DMA_BUFS);
    if (MOD->rxTic[0][j] == 0 || MOD->rxTic[1][j] == 0) {
        RKLog("%s rxTic = {%s, %s} (j = %d  k = %d)\n", MOD->name, RKIntegerToCommaStyleString(MOD->rxTic[0][j]), RKIntegerToCommaStyleString(MOD->rxTic[1][j]), j, k);
        RKLog("%s Error. Transmit-receive chain does not behave correctly.\n", MOD->name);
        // Option 1: Send a message to client for shutdown or something
        // Option 2: Send a delayed shutdown and have pedzy / talia wake me up later.
    } else {
        RKLog("%s Checked. rxTic = {%s, %s} (j = %d  k = %d)\n", MOD->name, RKIntegerToCommaStyleString(MOD->rxTic[0][j]), RKIntegerToCommaStyleString(MOD->rxTic[1][j]), j, k);
        RKPulse *pulse = RKGetPulse(radar->pulses, 250);
        RKFloat noise[2];
        if (RKMeasureNoiseFromPulse(noise, pulse) == RKResultSuccess) {
            RKLog("Noise = %.4f %.4f  (j = %d)\n", noise[0], noise[1], j);
        }
    }

    transmitWaveform(MOD, systemPreferences->defaultWaveform);

    j = 0;
    k = 0;
    while ((j == 0 || MOD->rxTic[0][j] <= 250 || MOD->rxTic[1][j] <= 250) && k++ < 10) {
        j = RKPreviousModuloS(MIN(MOD->dmaIndices[0], MOD->dmaIndices[1]), NUM_RX_DMA_BUFS);
        usleep(100000);
    }

    if (MOD->rxTic[0][j] == 0 || MOD->rxTic[1][j] == 0) {
        RKLog("%s rxTic = {%s, %s} (j = %d  k = %d)\n", MOD->name, RKIntegerToCommaStyleString(MOD->rxTic[0][j]), RKIntegerToCommaStyleString(MOD->rxTic[1][j]), j, k);
        RKLog("%s Error. Transmit-receive chain does not behave correctly.\n", MOD->name);
        // Option 1: Send a message to client for shutdown or something
        // Option 2: Send a delayed shutdown and have pedzy / talia wake me up later.
    } else {
        RKLog("%s Checked. rxTic = {%s, %s} (j = %d  k = %d)\n", MOD->name, RKIntegerToCommaStyleString(MOD->rxTic[0][j]), RKIntegerToCommaStyleString(MOD->rxTic[1][j]), j, k);
        //RKPulse *pulse = RKGetPulse(radar->pulses, 250);
        RKPulse *pulse = RKGetLatestPulse(radar);
        RKFloat noise[2];
        if (RKMeasureNoiseFromPulse(noise, pulse) == RKResultSuccess) {
            RKLog("Noise = %.4f %.4f  (j = %d)\n", noise[0], noise[1], j);
        }
    }

    startBoardMonitor(MOD);
    startPulseMonitor(MOD);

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
    unsigned long tic;
    RKConfig *config;
    RKHealth *health;

    if ((MOD->state & ModuleStateTransceiverReady) != ModuleStateTransceiverReady) {
        RKLog("%s Not ready yet.\n", MOD->name);
        if (feedback != NULL) {
            sprintf(feedback, "NAK. Not ready yet." RKEOL);
        }
        return -1;
    }

    RKRadar *radar = MOD->radar;
    SystemPreference *pref = (SystemPreference *)MOD->userResource;

    switch (input[0]) {
        case 'a':
            // Fire a DMAStart
            regDump(MOD);
            sprintf(MOD->response, "ACK. Registers dumped." RKEOL);
            break;

        case 'b':
            // Button event
            radar->healthRelayExec(radar->healthRelay, "state", MOD->response);
            value = atoi(MOD->response);
            radar->pedestalExec(radar->pedestal, "state", MOD->response);
            value += atoi(MOD->response);
            if (value) {
                radar->masterControllerExec(radar->masterController, "z", MOD->response);
            } else {
                radar->masterControllerExec(radar->masterController, "y", MOD->response);
            }
            break;

        case 'd':
            // Required to process "disconnect"
            if (!strcmp(input, "disconnect")) {
                stopModule(MOD);
                stopBoardMonitor(MOD);
                stopPulseMonitor(MOD);
                RKLog("%s stopped.\n", MOD->name);
            }
            break;

        case 'h':
            if (feedback == NULL) {
                return -1;
            }
            k = sprintf(MOD->response,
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

        case 'n':
            radar->healthRelayExec(radar->healthRelay, "hv off", MOD->response);
            //trigModuleDisable(MOD->trig, TRIG_PORT_TX);
            tic = MOD->tic + 500;
            u32 = 0;
            while (MOD->tic < tic && u32++ < 1000) {
                usleep(10000);
            }
            if (u32 >= 1000){
                sprintf(MOD->response, "NAK. Something wrong." RKEOL);
                break;
            }
            RKMeasureNoise(radar);
            config = RKGetLatestConfig(radar);
            u32 = 0;
            while (u32++ < 5 && (config->noise[0] > 10.0f || config->noise[1] > 10.0f)) {
                usleep(10000);
                RKMeasureNoise(radar);
                config = RKGetLatestConfig(radar);
            }
            sprintf(MOD->response, "ACK. Noise measured to be %.2f %.2f ADU^2" RKEOL, config->noise[0], config->noise[1]);
            break;

        case 'o':
            // Offset
            k = sscanf(input + 1, "%d %d", &key, &value);
            if (k == 2 && key < 3) {
                sprintf(MOD->response, "ACK. Offset[%d] -> %d" RKEOL, key, value);
                MOD->p716xDdcParams[ key ].iDataPreOffset = value;
                MOD->p716xDdcParams[ key ].qDataPreOffset = value;
                P716xInitDdcRegs( &MOD->p716xDdcParams[ key ], &MOD->p716xDdcRegs, key, MOD->p716xGlobalParams.brdClkFreq );
            } else if (k == 1 && key < 3) {
                sprintf(MOD->response, "ACK. Offset[%d] -> %d" RKEOL, key, MOD->p716xDdcParams[ key ].iDataPreOffset);
            } else {
                sprintf(MOD->response, "NAK. Unable to process." RKEOL);
            }
            break;

        case 'r':
            // Registers
            sprintf(MOD->response, "ACK. rxLost = %lu %lu" RKEOL, MOD->rxLost[0], MOD->rxLost[1]);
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
                    rxInit(MOD);
                    startModule(MOD);
                    sprintf(MOD->response, "ACK. PRT = %s / %s ms" RKEOL, RKFloatToCommaStyleString(1.0e3 * fval1), RKFloatToCommaStyleString(1.0e3 * fval2));
                } else {
                    RKLog("%s %s Changing PRT to %.4f s ...\n", MOD->name, fval1);
                    setPRT(MOD , fval1);
                    stopModule(MOD);
                    rxInit(MOD);
                    startModule(MOD);
                    sprintf(MOD->response, "ACK. PRT = %s ms" RKEOL, RKFloatToCommaStyleString(1.0e3 * fval1));
                }
            } else if (!strncmp(input, "prf", 3)) {
                k = sscanf(input + 3, "%lf %lf", &fval1, &fval2);
                fval1 = round(fval1);
                if (k == 2) {
                    fval2 = roundf(fval2);
                    if (fval1 >= 100 && fval2 >= 100) {
                        RKLog("%s Changing PRF to %s + %s Hz ...\n", MOD->name, RKIntegerToCommaStyleString((long)fval1), RKIntegerToCommaStyleString((long)fval2));
                        setDualPRT(MOD, 1.0 / fval1, 1.0 / fval2);
                        stopModule(MOD);
                        rxInit(MOD);
                        startModule(MOD);
                        sprintf(MOD->response, "ACK. PRF = %s / %s Hz" RKEOL, RKIntegerToCommaStyleString((long)fval1), RKIntegerToCommaStyleString((long)fval2));
                    } else {
                        sprintf(MOD->response, "NAK. PRF must be >= 100 Hz" RKEOL);
                    }
                } else {
                    if (fval1 >= 100) {
                        RKLog("%s Changing PRF to %s Hz ...\n", MOD->name, RKIntegerToCommaStyleString((long)fval1));
                        setPRT(MOD , 1.0 / fval1);
                        stopModule(MOD);
                        rxInit(MOD);
                        startModule(MOD);
                        sprintf(MOD->response, "ACK. PRF = %s Hz" RKEOL, RKIntegerToCommaStyleString((long)fval1));
                    } else {
                        sprintf(MOD->response, "NAK. PRF must be >= 100 Hz" RKEOL);
                    }
                }
            }
            break;

        case 's':
            if (!strcmp(input, "state")) {
                // Always declare operate
                sprintf(MOD->response, "1" RKEOL);
            } else {
                // Status string
                k = RKPreviousModuloS(MOD->dmaIndices[0], NUM_RX_DMA_BUFS);
                sprintf(MOD->response, "MOD->tic = %s   rxTic = %s / %s   txTic = %s   counters = %s (ReadyFlow) / %s (User)   State:0x%04x   expectPulses = %s" RKEOL,
                        RKIntegerToCommaStyleString(MOD->tic),
                        RKIntegerToCommaStyleString(MOD->rxTic[0][k]),
                        RKIntegerToCommaStyleString(MOD->rxTic[1][k]),
                        RKIntegerToCommaStyleString(MOD->txTic),
                        RKIntegerToCommaStyleString(MOD->triggerCounter),
                        RKIntegerToCommaStyleString(MOD->sampleCounter),
                        MOD->state,
                        MOD->expectPulses ? "true" : "false");
            }
            break;

        case 'T':
            MOD->triggerCounter--;
            MOD->sampleCounter--;
            sprintf(MOD->response, "tirgCounter -> %lu" RKEOL, MOD->triggerCounter);
            break;

        case 't':
            // Trigger module: tr, tt, td, tw
            switch (input[1]) {
                case 'r':
                    // RX port
                    k = sscanf(input + 2, "%d", &u32);
                    if (k == 1) {
                        sprintf(MOD->response, "ACK. RX delay -> %d" RKEOL, u32);
                        MOD->trig->port[TRIG_PORT_RX].delay = u32;
                        trigModuleUpdate(MOD->trig);
                    } else {
                        sprintf(MOD->response, "ACK. RX delay = %d" RKEOL, MOD->trig->port[TRIG_PORT_RX].delay);
                    }
                    break;

                case 't':
                    // TX port
                    k = sscanf(input + 2, "%d", &u32);
                    if (k == 1) {
                        sprintf(MOD->response, "ACK. TX delay -> %d" RKEOL, u32);
                        MOD->trig->port[TRIG_PORT_TX].delay = u32;
                        trigModuleUpdate(MOD->trig);
                    } else {
                        sprintf(MOD->response, "ACK. TX delay = %d" RKEOL, MOD->trig->port[TRIG_PORT_TX].delay);
                    }
                    break;

                case 'd':
                    // Delay of specific port
                    k = sscanf(input + 2, "%d %d", &key, &value);
                    if (k == 2) {
                        sprintf(MOD->response, "ACK. Trig[%d] delay -> %d" RKEOL, key, value);
                        RKLog("%s %s", MOD->name, MOD->response);
                        MOD->trig->port[key].delay = value;
                        trigModuleUpdate(MOD->trig);
                    } else if (k == 1) {
                        sprintf(MOD->response, "ACK. Trig[%d] delay = %d" RKEOL, key, MOD->trig->port[key].delay);
                    }
                    break;

                case 'p':
                    // Padding of specific port
                    k = sscanf(input + 2, "%d %d", &key, &value);
                    if (k == 2) {
                        sprintf(MOD->response, "ACK. Trig[%d] padding -> %d" RKEOL, key, value);
                        RKLog("%s %s", MOD->name, MOD->response);
                        MOD->triggerPadding[key] = value;
                        MOD->trig->port[key].width = MOD->txGateCount + MOD->triggerPadding[key];
                        trigModuleUpdate(MOD->trig);
                    } else if (k == 1) {
                        sprintf(MOD->response, "ACK. Trig[%d] padding = %d" RKEOL, key, MOD->triggerPadding[key]);
                    }
                    break;

                case 'w':
                    // Width of specific port
                    k = sscanf(input + 2, "%d %d", &key, &value);
                    if (k == 2) {
                        sprintf(MOD->response, "ACK. Trig[%d] width -> %d" RKEOL, key, value);
                        RKLog("%s %s", MOD->name, MOD->response);
                        MOD->trig->port[key].width = value;
                        trigModuleUpdate(MOD->trig);
                    } else if (k == 1) {
                        sprintf(MOD->response, "ACK. Trig[%d] width = %d" RKEOL, key, MOD->trig->port[key].width);
                    }
                    break;

                case 'y':
                    startModule(MOD);
                    sprintf(MOD->response, "ACK. Transceiver started." RKEOL);
                    break;

                case 'z':
                    //trigModuleStop(MOD->trig);
                    stopModule(MOD);
                    sprintf(MOD->response, "ACK. Transceiver stopped." RKEOL);
                    break;

                default:
                    sprintf(MOD->response, "NAK. Unsupported command." RKEOL);
                    break;
            }
            RKLog("%s %s", MOD->name, MOD->response);
            break;

        case 'w':
            // Waveform
            k = 0;
            radar->healthRelayExec(radar->healthRelay, "hv off", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            transmitWaveform(MOD, input + (input[1] == ' ' ? 2 : 1));
            RKMeasureNoise(radar);
            config = RKGetLatestConfig(radar);
            u32 = 0;
            while (u32++ < 5 && (config->noise[0] > 10.0f || config->noise[1] > 10.0f)) {
                usleep(10000);
                RKMeasureNoise(radar);
                config = RKGetLatestConfig(radar);
            }
            radar->healthRelayExec(radar->healthRelay, "hv on", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            if (k == 2) {
                sprintf(MOD->response, "ACK. Waveform '%s' noise %.2f %.2f ADU^2" RKEOL, config->waveform, config->noise[0], config->noise[1]);
            } else {
                sprintf(MOD->response, "NAK. Waveform '%s' failed" RKEOL, input + (input[1] == ' ' ? 2 : 1));
            }
            break;
            
        case 'x':
            // Experiments for developer
            trigModuleStop(MOD->trig);
            sprintf(MOD->response, "ACK. Experiment going." RKEOL);
            break;

        case 'y':
            k = 0;
            //printf("pedestalMode = '%s'\n", pref->pedestalMode);
            radar->pedestalExec(radar->pedestal, pref->defaultPedestalMode, MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            radar->healthRelayExec(radar->healthRelay, "hv on", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            radar->healthRelayExec(radar->healthRelay, "led " GREEN " 0", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            radar->transceiverExec(radar->transceiver, "w h4011", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            if (k == 4) {
                RKLog("%s Everything starts.\n", MOD->name);
                sprintf(MOD->response, "ACK. Everything starts." RKEOL);
            } else {
                sprintf(MOD->response, "NAK. Some errors occurred  (k = %d)." RKEOL, k);
            }
            break;

        case 'z':
            k = 0;
            radar->pedestalExec(radar->pedestal, "stop", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            radar->healthRelayExec(radar->healthRelay, "hv off", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            radar->healthRelayExec(radar->healthRelay, "led " ORANGE " 2", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            if (k == 3) {
                RKLog("%s Everything stops.\n", MOD->name);
                sprintf(MOD->response, "ACK. Everything stops." RKEOL);
            } else {
                sprintf(MOD->response, "NAK. Some errors occurred  (k = %d)." RKEOL, k);
            }
            break;

        default:
            sprintf(MOD->response, "NAK. Not understood." RKEOL);
            break;
    }

    if (feedback != NULL) {
        strcpy(feedback, MOD->response);
    }
    return 0;
}

int pentekTransceiverFree(RKTransceiver transceiver) {
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    stopModule(MOD);
    return moduleFree(MOD);
}

