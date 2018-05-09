/* This is the main script
 *
 * Should have no pentek API calls here.
 *
 */
#include "trxd.h"

// include some outside functions, their corresponding headers are included here as well
#include "trxd_fn.c"
#include "trxd_trig.c"

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *input) {
    int j;
    MODULE_RESRC *MOD = NULL;

    // Allocate and initialize the transceiver board
    if (moduleAlloc(&MOD)) {
        RKLog("Error. Unable to allocate transceiver.\n");
        return NULL;
    }

    // Just copy over the system preference.
    memcpy(&MOD->systemPreferences, input, sizeof(SystemPreferences));

    // Default parameters
    double prt = 0.001;
    int capacity = RKGetPulseCapacity(radar);
    int gateCount = capacity;

    // Parse out input parameters
    if (MOD->systemPreferences.prf > 0) {
        prt = 1.0 / MOD->systemPreferences.prf;
        if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
            RKLog(">%s prf = %s Hz", MOD->name, RKIntegerToCommaStyleString((long)(1.0f / prt)));
        }
    }
    if (MOD->systemPreferences.useLoopback && radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
        RKLog(">loopback = true\n");
    }
    if (MOD->systemPreferences.useInternalClock && radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
        RKLog(">internalClock = true\n");
    }
    if (MOD->systemPreferences.gateCount) {
        gateCount = MOD->systemPreferences.gateCount;
        if (gateCount > capacity) {
            RKLog("Warning. gateCount %s is clamped to the capacity %s",
                  RKIntegerToCommaStyleString(gateCount), RKIntegerToCommaStyleString(capacity));
            gateCount = capacity;
            MOD->systemPreferences.gateCount = capacity;
        }
    }

    // Change other values of MOD from default. Radar has default parameters in preference
    MOD->radar = radar;
    MOD->maxRxGateCount = gateCount;

    // Any custom GPIO port delays
    for (j = 0; j < TRIG_COUNT; j++) {
        MOD->trig->port[j].delay = MOD->systemPreferences.triggerDelay[j];   // This is actual registers on the Gate array
        MOD->triggerPadding[j] = MOD->systemPreferences.triggerPadding[j];   // This is for later adjustments of the width
    }

    // Initialize the board module
    if (moduleInit(MOD)) {
        RKLog("%s Error. Unbable to initialize transceiver.\n", MOD->name);
        exit(EXIT_FAILURE);
    }

    setPRT(MOD, prt);

    transmitWaveform(MOD, "s1");

    disableTransmitTriggers(MOD);

    waitForSamples(MOD, 250);
    
    transmitWaveform(MOD, MOD->systemPreferences.defaultWaveform);

    waitForSamples(MOD, 250);

    enableTransmitTriggers(MOD);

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
    if (MOD->systemPreferences.verbose > 1) {
        RKLog("%s received '%s'", MOD->name, input);
    }
    int k, m;
    uint32_t u32;
    uint32_t key;
    uint32_t value;
    double fval1, fval2;
    unsigned long tic;
    unsigned long offset;
    RKConfig *config;

    if ((MOD->state & ModuleStateTransceiverReady) != ModuleStateTransceiverReady) {
        RKLog("%s Not ready yet.\n", MOD->name);
        if (feedback != NULL) {
            sprintf(feedback, "NAK. Not ready yet." RKEOL);
        }
        return -1;
    }

    RKRadar *radar = MOD->radar;

    RKPreference *userPreferences = NULL;
    RKPreferenceObject *object;
    char keyword[RKNameLength];

    sprintf(MOD->response, "ACK. No op" RKEOL);

    switch (input[0]) {
        case 'a':
            // Fire a DMAStart
            regDump(MOD);
            sprintf(MOD->response, "ACK. Registers dumped." RKEOL);
            break;

        case 'c':
            // Read the config file
            userPreferences = RKPreferenceInit();
            // Read in calibration values
            if ((object = RKPreferenceFindKeyword(userPreferences, "IFtoRFPowerOffsetdB")) != NULL) {
                MOD->systemPreferences.IFtoRFPowerOffsetdB = object->doubleValues[0];
            }
            if ((object = RKPreferenceFindKeyword(userPreferences, "Noise")) != NULL) {
                MOD->systemPreferences.noise[0][0] = object->doubleValues[0];
                MOD->systemPreferences.noise[1][0] = object->doubleValues[0];
            }
            if ((object = RKPreferenceFindKeyword(userPreferences, "CalibrationZ")) != NULL) {
                MOD->systemPreferences.calibrationZ[0][0] = object->doubleValues[0];
                MOD->systemPreferences.calibrationZ[1][0] = object->doubleValues[1];
            }
            if ((object = RKPreferenceFindKeyword(userPreferences, "CalibrationD")) != NULL) {
                MOD->systemPreferences.calibrationD[0] = object->doubleValues[0];
            }
            if ((object = RKPreferenceFindKeyword(userPreferences, "CalibrationP")) != NULL) {
                MOD->systemPreferences.calibrationP[0] = object->doubleValues[0];
            }
            if ((object = RKPreferenceFindKeyword(userPreferences, "SNRThreshold")) != NULL) {
                MOD->systemPreferences.SNRThreshold = object->doubleValues[0];
            }
            // UPdate calibration values
            RKAddConfig(radar,
                        RKConfigKeyNoise, MOD->systemPreferences.noise[0][0], MOD->systemPreferences.noise[1][0],
                        RKConfigKeyZCal, MOD->systemPreferences.calibrationZ[0][0], MOD->systemPreferences.calibrationZ[1][0],
                        RKConfigKeyDCal, MOD->systemPreferences.calibrationD[0],
                        RKConfigKeyPCal, MOD->systemPreferences.calibrationP[0] * M_PI / 180.0f,
                        RKConfigKeySNRThreshold, MOD->systemPreferences.SNRThreshold,
                        RKConfigKeyNull);
            // Read in and update shortcuts
            k = 0;
            RKClearControls(MOD->radar);
            sprintf(keyword, "Shortcut");
            while ((object = RKPreferenceFindKeyword(userPreferences, keyword)) != NULL) {
                RKParseQuotedStrings(object->valueString, MOD->systemPreferences.controls[k].label, MOD->systemPreferences.controls[k].command, NULL);
                if (MOD->systemPreferences.verbose > 1) {
                    printf("Label:'%s'  Command:'%s'\n", MOD->systemPreferences.controls[k].label, MOD->systemPreferences.controls[k].command);
                }
                RKAddControl(radar, MOD->systemPreferences.controls[k].label, MOD->systemPreferences.controls[k].command);
                k++;
            }
            RKConcludeControls(MOD->radar);
            // We are done with the preference object
            RKPreferenceFree(userPreferences);
            sprintf(MOD->response, "ACK. Configuration updated." RKEOL);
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
                RKLog("%s pentekTransceiverExec / disconnect.\n", MOD->name);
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
                        UNDERLINE("b") " - sets the push button event.\n"
                        UNDERLINE("c") " - reloads the configuration preference file.\n"
                        UNDERLINE("n") " - performs a noise measurement.\n"
                        UNDERLINE("o") " - sets the DDC offset.\n"
                        UNDERLINE("prt") " [VALUE] - sets PRT to VALUE in seconds.\n"
                        UNDERLINE("prf") " [VALUE] - sets PRF to Value in Hz.\n"
                        UNDERLINE("r") " - gets receive counters.\n"
                        UNDERLINE("td") " [PORT] [VALUE] - sets the trigger delay of PORT to VALUE clock cycles.\n"
                        UNDERLINE("tr") " [VALUE] - sets the RX trigger delay to VALUE clock cycles.\n"
                        UNDERLINE("tt") " [VALUE] - sets the TX trigger delay to VALUE clock cycles.\n"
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
                        "\n"
                        "    q[BB][WWW] - LFM waveform with bandwidth of [BB] MHz and pulsewidth of [WWW] us.,\n"
                        "                 [WWW] is assumed 1 if not supplied.\n"
                        "        e.g.,\n"
                        "            q0501 - 5-MHz LFM of 1-us.\n"
                        "\n"
                        "    s[WWW] - single tone rectangular pulse with pulsewidth of [WWW] us.,\n"
                        "             [WWW] is assumed 1 if not supplied.\n"
                        "        e.g.,\n"
                        "            s1 - 1-us pulse.\n"
                        RKEOL);
            break;

        case 'n':
            if (MOD->systemPreferences.useCPITWT) {
                value = RKGetEnumFromLatestHealth(radar, "High Voltage");
                if (value == RKStatusEnumActive) {
                    radar->healthRelayExec(radar->healthRelay, "hv off", MOD->response);
                }
            }
            k = isTransmitTriggerEnabled(MOD);
            if (k) {
                disableTransmitTriggers(MOD);
            }
            // Wait for another chunk of pulses to come in
            tic = MOD->tic + RKPulseCountForNoiseMeasurement;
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
            // Measure again (up to 5 times) if it exceeds our expected maximum noise
            while (u32++ < 5 && (config->noise[0] > MAX_NOISE_POW || config->noise[1] > MAX_NOISE_POW)) {
                usleep(10000);
                RKMeasureNoise(radar);
                config = RKGetLatestConfig(radar);
            }
            if (k) {
                enableTransmitTriggers(MOD);
            }
            if (MOD->systemPreferences.useCPITWT && value == RKStatusEnumActive) {
                radar->healthRelayExec(radar->healthRelay, "hv on", MOD->response);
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

        case 'p':
            // Change PRT
            if (!strncmp(input, "prt", 3)) {
            //                //user->radar->transceiverExec(user->radar->transceiver, O->cmd, string);
                k = sscanf(input + 3, "%lf %lf", &fval1, &fval2);
                if (k == 2) {
                    stopModule(MOD);
                    setDualPRT(MOD, fval1, fval2);
                    rxInit(MOD);
                    startModule(MOD);
                    sprintf(MOD->response, "ACK. PRT = %s / %s ms" RKEOL, RKFloatToCommaStyleString(1.0e3 * fval1), RKFloatToCommaStyleString(1.0e3 * fval2));
                } else {
                    stopModule(MOD);
                    setPRT(MOD , fval1);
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
                        stopModule(MOD);
                        setDualPRT(MOD, 1.0 / fval1, 1.0 / fval2);
                        rxInit(MOD);
                        startModule(MOD);
                        sprintf(MOD->response, "ACK. PRF = %s / %s Hz" RKEOL, RKIntegerToCommaStyleString((long)fval1), RKIntegerToCommaStyleString((long)fval2));
                    } else {
                        sprintf(MOD->response, "NAK. PRF must be >= 100 Hz" RKEOL);
                    }
                } else {
                    if (fval1 >= 100) {
                        stopModule(MOD);
                        setPRT(MOD , 1.0 / fval1);
                        rxInit(MOD);
                        startModule(MOD);
                        sprintf(MOD->response, "ACK. PRF = %s Hz" RKEOL, RKIntegerToCommaStyleString((long)fval1));
                    } else {
                        sprintf(MOD->response, "NAK. PRF must be >= 100 Hz" RKEOL);
                    }
                }
            }
            break;

        case 'r':
            // Registers
            if (input[1] == 'r') {
                // 'rr'
                k = sscanf(input + 1, "%ld", &offset);
                RKGetRegisterValue(radar, &value, offset, 4);
                sprintf(MOD->response, "ACK. Value at %08lx = %08x" RKEOL, offset, value);
            } else if (input[1] == 'w') {
                // 'rw'
                k = sscanf(input + 1, "%ld %d", &offset, &value);
                sprintf(MOD->response, "ACK. Register write." RKEOL);
            }
            break;

        case 's':
            if (!strcmp(input, "state")) {
                // Always declare operate
                sprintf(MOD->response, "1" RKEOL);
            } else {
                // Status string
                k = RKPreviousNModuloS(MOD->dmaIndices[0], INTR_GROUP, NUM_RX_DMA_BUFS);
                sprintf(MOD->response,
                        "MOD->state          = 0x%04x\n"
                        "MOD->tic            = %s\n"
                        "MOD->triggerCounter = %s (ReadyFlow)\n"
                        "MOD->sampleCounter  = %s (User)\n"
                        "MOD->txTic          = %s\n"
                        "MOD->rxTic          = %s / %s\n"
                        "MOD->rxLost         = %s / %s\n"
                        "MOD->expectPulses   = %s\n"
                        "MOD->rxBurstCount   = %s" RKEOL,
                        MOD->state,
                        RKIntegerToCommaStyleString(MOD->tic),
                        RKIntegerToCommaStyleString(MOD->triggerCounter),
                        RKIntegerToCommaStyleString(MOD->sampleCounter),
                        RKIntegerToCommaStyleString(MOD->txTic),
                        RKIntegerToCommaStyleString(MOD->rxTic[0][k]),
                        RKIntegerToCommaStyleString(MOD->rxTic[1][k]),
                        RKIntegerToCommaStyleString(MOD->rxLost[0]),
                        RKIntegerToCommaStyleString(MOD->rxLost[1]),
                        MOD->expectPulses ? "true" : "false",
                        RKIntegerToCommaStyleString(MOD->rxBurstCount));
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
                        MOD->trig->port[key].width = value;
                        trigModuleUpdate(MOD->trig);
                    } else if (k == 1) {
                        sprintf(MOD->response, "ACK. Trig[%d] width = %d" RKEOL, key, MOD->trig->port[key].width);
                    }
                    break;

                case 'x':
                    toggleTransmitTriggers(MOD);
                    sprintf(MOD->response, "ACK. TX trigger toggled." RKEOL);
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
            //RKLog("%s %s", MOD->name, MOD->response);
            break;

        case 'w':
            // Waveform
            k = 0;
            m = 0;
            if (MOD->systemPreferences.useCPITWT) {
                value = RKGetEnumFromLatestHealth(radar, "High Voltage");
                if (value == RKStatusEnumActive) {
                    radar->healthRelayExec(radar->healthRelay, "hv off", MOD->response);
                    if (!strncmp(MOD->response, "ACK", 3)) {
                        k++;
                    }
                    m++;
                }
                disableTransmitTriggersExceptHPA(MOD);
            } else {
                disableTransmitTriggers(MOD);
            }
            transmitWaveform(MOD, input + (input[1] == ' ' ? 2 : 1));
            if (m == k) {
                // Wait for another chunk of pulses to come in
                tic = MOD->tic + RKPulseCountForNoiseMeasurement;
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
                // Measure again (up to 5 times) if it exceeds our expected maximum noise
                while (u32++ < 5 && (config->noise[0] > MAX_NOISE_POW || config->noise[1] > MAX_NOISE_POW)) {
                    usleep(10000);
                    RKMeasureNoise(radar);
                    config = RKGetLatestConfig(radar);
                }
                // Turn on the TWT back now if it was on (value RKStatusEnumActive from "High Voltage")
                if (MOD->systemPreferences.useCPITWT) {
                    tic = 0;
                    while (tic < 5 && MOD->state & ModuleStateActive ) {
                        usleep(100000);
                        tic++;
                    }
                    radar->healthRelayExec(radar->healthRelay, "hv on", MOD->response);
                    if (!strncmp(MOD->response, "ACK", 3)) {
                        k++;
                    }
                    m++;
                }
                enableTransmitTriggers(MOD);
                if (k == m) {
                    sprintf(MOD->response, "ACK. Waveform '%s' noise %.2f %.2f ADU^2" RKEOL, config->waveform, config->noise[0], config->noise[1]);
                    break;
                }
            }
            sprintf(MOD->response, "NAK. Waveform '%s' failed" RKEOL, input + (input[1] == ' ' ? 2 : 1));
            break;
            
        case 'x':
            // Experiments for developer
            MOD->rxBurstCount++;
            sprintf(MOD->response, "ACK. Experiment going." RKEOL);
            break;

        case 'y':
            k = 0;
            m = 2;
            //printf("pedestalMode = '%s'\n", MOD->systemPreferences.defaultPedestalMode);
            radar->pedestalExec(radar->pedestal, MOD->systemPreferences.defaultPedestalMode, MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            if (MOD->systemPreferences.useLEDButton) {
                radar->healthRelayExec(radar->healthRelay, "led " GREEN " 0", MOD->response);
                if (!strncmp(MOD->response, "ACK", 3)) {
                    k++;
                }
                m++;
            }
            sprintf(MOD->command, "w %s" RKEOL, MOD->systemPreferences.defaultWaveform);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            if (k == m) {
                sprintf(MOD->response, "ACK. Everything starts." RKEOL);
            } else {
                sprintf(MOD->response, "NAK. Some errors occurred  (k = %d)." RKEOL, k);
            }
            break;

        case 'z':
            k = 0;
            m = 1;
            radar->pedestalExec(radar->pedestal, "stop", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            if (MOD->systemPreferences.useCPITWT) {
                radar->healthRelayExec(radar->healthRelay, "hv off", MOD->response);
                if (!strncmp(MOD->response, "ACK", 3)) {
                    k++;
                }
                m++;
            }
            if (MOD->systemPreferences.useLEDButton) {
                radar->healthRelayExec(radar->healthRelay, "led " ORANGE " 2", MOD->response);
                if (!strncmp(MOD->response, "ACK", 3)) {
                    k++;
                }
                m++;
            }
            disableTransmitTriggers(MOD);
            if (k == m) {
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
        RKStripTail(MOD->response);
        RKLog("%s %s\n", MOD->name, MOD->response);
    }
    return 0;
}

int pentekTransceiverFree(RKTransceiver transceiver) {
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    RKLog("%s pentekTransceiverFree()\n", MOD->name);
    stopModule(MOD);
    RKLog("%s moduleFree()\n", MOD->name);
    return moduleFree(MOD);
}

