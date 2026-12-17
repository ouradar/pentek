/* This is the main script
 *
 * Should have no pentek API calls here.
 *
 */
#include "trxd.h"

// include some outside functions, their corresponding headers are included here as well
#include "trxd_trig.c"
#include "trxd_pref.c"
#include "trxd_fn.c"

// Global variables
RKRadar *myRadar = NULL;

#pragma mark - RadarKit Parameters

static void applyStandardProcessingMode(RKRadar *radar, const SystemPreferences *systemPreferences) {
    if (radar == NULL || systemPreferences == NULL) {
        return;
    }

    // Pulse compressor & calibrator (unified RKOWMResource passthrough when OWM is enabled; never hot-swap RKSetUserModule live)
    #if defined(TRXD_USE_OWM)
    if (systemPreferences->useOWM) {
        RKOWMSetUnifiedMode(true, systemPreferences->usePPC);
        RKOWMSetNextWaveformMode(false, NULL, systemPreferences->usePPC);
        if (radar->userModuleInit != &RKOWMResourceInit) {
            RKSetUserModule(radar, &RKOWMResourceInit, &RKOWMResourceFree, &RKOWMCompressor, &RKOWMCalibrator);
        }
    } else if (!(radar->state & RKRadarStateLive)) {
        if (systemPreferences->usePPC) {
            RKSetUserModule(radar, &PPCInit, &PPCFree, &PPCCompressor, &PPCCalibrator);
        } else {
            RKUnsetUserModule(radar);
        }
    }
    #else
    if (!(radar->state & RKRadarStateLive)) {
        if (systemPreferences->usePPC) {
            RKSetUserModule(radar, &PPCInit, &PPCFree, &PPCCompressor, &PPCCalibrator);
        } else {
            RKUnsetUserModule(radar);
        }
    }
    #endif

    // Pulse ring filter
    if (!strcasecmp(systemPreferences->ringFilter, "e1") || !strcasecmp(systemPreferences->ringFilter, "elliptical1")) {
        RKSetPulseRingFilterByType(radar, RKFilterTypeElliptical1, 0);
    } else if (!strcasecmp(systemPreferences->ringFilter, "e2") || !strcasecmp(systemPreferences->ringFilter, "elliptical2")) {
        RKSetPulseRingFilterByType(radar, RKFilterTypeElliptical2, 0);
    } else if (!strcasecmp(systemPreferences->ringFilter, "e3") || !strcasecmp(systemPreferences->ringFilter, "elliptical3")) {
        RKSetPulseRingFilterByType(radar, RKFilterTypeElliptical3, 0);
    } else if (!strcasecmp(systemPreferences->ringFilter, "e4") || !strcasecmp(systemPreferences->ringFilter, "elliptical4")) {
        RKSetPulseRingFilterByType(radar, RKFilterTypeElliptical4, 0);
    } else if (!strcasecmp(systemPreferences->ringFilter, "impulse") || !strcasecmp(systemPreferences->ringFilter, "none") || !strcasecmp(systemPreferences->ringFilter, "off")) {
        if (radar->pulseRingFilterEngine != NULL) {
            RKPulseRingFilterEngineDisableFilter(radar->pulseRingFilterEngine);
        }
    }

    // Moment methods
    if (!strncasecmp(systemPreferences->momentMethod, "multilag", 8)) {
        int lagChoice = atoi(systemPreferences->momentMethod + 8);
        RKSetMomentProcessorToMultiLag(radar, lagChoice);
    } else if (!strcasecmp(systemPreferences->momentMethod, "pulsepair")) {
        RKSetMomentProcessorToPulsePair(radar);
    } else {
        RKSetMomentProcessorToPulsePairHop(radar);
    }
}

int applyWaveformProcessingMode(RKRadar *radar,
                                const SystemPreferences *systemPreferences,
                                const RKWaveform *waveform,
                                const char *waveformName) {
    if (radar == NULL || systemPreferences == NULL) {
        return RKResultNullInput;
    }

    #if defined(TRXD_USE_OWM)
    const char *effectiveName = (waveformName != NULL && waveformName[0] != '\0')
                              ? waveformName
                              : (waveform != NULL ? waveform->name : "");
    bool isOWM = false;
    char templatePath[RKMaximumPathLength] = "";

    if (systemPreferences->useOWM && (waveform != NULL || effectiveName[0] != '\0')) {
        // Leading "owm" keyword distinguishes OWM waveforms from o95/ofm/ofmd series
        if (effectiveName[0] != '\0' && strncasecmp(effectiveName, "owm", 3) == 0) {
            isOWM = true;
        }
        const char *searchDirs[] = {
            systemPreferences->owmTemplateDir,
            "templates",
            "data/waveform",
            "/usr/local/share/owm/templates"
        };
        for (size_t d = 0; d < sizeof(searchDirs) / sizeof(searchDirs[0]); d++) {
            if (searchDirs[d] == NULL || searchDirs[d][0] == '\0') {
                continue;
            }
            if (waveform != NULL && RKOWMIsWaveform(waveform, searchDirs[d], templatePath, sizeof(templatePath))) {
                isOWM = true;
            }
            if (templatePath[0] == '\0' && effectiveName[0] != '\0') {
                if (RKOWMResolveTemplatePath(effectiveName, searchDirs[d], templatePath, sizeof(templatePath))) {
                    isOWM = true;
                }
            }
            if (templatePath[0] != '\0') {
                break;
            }
        }
    }

    if (isOWM) {
        if (templatePath[0] == '\0' && (waveform == NULL || waveform->count < 2)) {
            RKLog("Error. OWM waveform '%s' requires a .owm template in '%s' (or templates/, data/waveform/, /usr/local/share/owm/templates).\n",
                  effectiveName, systemPreferences->owmTemplateDir);
            return RKResultFailedToOpenFile;
        }
        RKOWMSetUnifiedMode(true, systemPreferences->usePPC);
        RKOWMSetNextWaveformMode(true, templatePath[0] != '\0' ? templatePath : NULL, systemPreferences->usePPC);
        RKResult r = RKOWMAttachToRadar(radar, templatePath[0] != '\0' ? templatePath : NULL);
        if (r != RKResultSuccess) {
            RKLog("Error. RKOWMAttachToRadar failed for waveform '%s' (r = %d).\n", effectiveName, r);
            return r;
        }
        RKLog("Waveform '%s' -> OWM mode (backend=%s, moment=RKPulsePairOWM, template='%s')\n",
              effectiveName,
              systemPreferences->usePPC ? "OWM-PPC" : "OWM-FullFFT",
              templatePath[0] != '\0' ? templatePath : "<from-waveform>");
        return RKResultSuccess;
    }
    #else
    (void)waveform;
    (void)waveformName;
    #endif

    applyStandardProcessingMode(radar, systemPreferences);
    return RKResultSuccess;
}

void updateRadarParameters(SystemPreferences *systemPreferences) {

    int k;

    // Some parameters before the radar is live
    if (!myRadar->active) {
        RKSetProcessingCoreCounts(myRadar,
                                  systemPreferences->coresForPulseCompression,
                                  systemPreferences->coresForPulseRingFilter,
                                  systemPreferences->coresForMomentProcessor);
        if (!systemPreferences->recordRawData) {
            RKRawDataRecorderSetRecord(myRadar->rawDataRecorder, false);
        }
        if (systemPreferences->recorderDataLimitGB) {
            RKLog("Setting disk usage limit to %s B ...\n", RKIntegerToCommaStyleString(systemPreferences->recorderDataLimitGB * (unsigned long)(1 << 30)));
            RKFileManagerSetDiskUsageLimit(myRadar->fileManager, systemPreferences->recorderDataLimitGB * (unsigned long)(1 << 30));
        }
        if (systemPreferences->recorderRawDataLimitGB) {
            RKLog("Setting recorder raw data limit to %s B ...\n", RKIntegerToCommaStyleString(systemPreferences->recorderRawDataLimitGB * (unsigned long)(1 << 30)));
            RKFileManagerSetRawDataLimit(myRadar->fileManager, systemPreferences->recorderRawDataLimitGB * (unsigned long)(1 << 30));
        }
        if (systemPreferences->recorderMomentDataLimitGB) {
            RKLog("Setting recorder moment data limit to %s B ...\n", RKIntegerToCommaStyleString(systemPreferences->recorderMomentDataLimitGB * (unsigned long)(1 << 30)));
            RKFileManagerSetMomentDataLimit(myRadar->fileManager, systemPreferences->recorderMomentDataLimitGB * (unsigned long)(1 << 30));
        }
        if (systemPreferences->recorderHealthDataLimitGB) {
            RKLog("Setting recorder health data limit to %s B ...\n", RKIntegerToCommaStyleString(systemPreferences->recorderHealthDataLimitGB * (unsigned long)(1 << 30)));
            RKFileManagerSetHealthDataLimit(myRadar->fileManager, systemPreferences->recorderHealthDataLimitGB * (unsigned long)(1 << 30));
        }
        if (systemPreferences->doNotWrite) {
            //RKSetDoNotWrite(myRadar, true);
            RKRawDataRecorderSetRecord(myRadar->rawDataRecorder, false);
        }
        if (strlen(systemPreferences->shellScriptAtEndOfSweep)) {
            //RKSweepEngineSetHandleFilesScript(myRadar->sweepEngine, systemPreferences->shellScriptAtEndOfSweep, systemPreferences->arhivedFileExtension);
            RKSweepEngineSetFilesHandlingScript(myRadar->sweepEngine, systemPreferences->shellScriptAtEndOfSweep, systemPreferences->shellScriptProperties);
        }
    }

    // Configure processing mode (preserves OWM mode if an OWM waveform is currently active)
    applyWaveformProcessingMode(myRadar, systemPreferences, myRadar->waveform, NULL);

    // Always refresh the controls
    RKClearControls(myRadar);
    k = 0;
    while (systemPreferences->controls[k].label[0] != '\0' && k < RKMaximumControlCount) {
        RKAddControl(myRadar, &systemPreferences->controls[k]);
        k++;
    }
    RKConcludeControls(myRadar);

    // Always refresh waveform calibrations
    RKClearWaveformCalibrations(myRadar);
    k = 0;
    while (systemPreferences->calibrations[k].name[0] != '\0' && k < RKMaximumWaveformCalibrationCount) {
        RKAddWaveformCalibration(myRadar, &systemPreferences->calibrations[k]);
        k++;
    }
    RKConcludeWaveformCalibrations(myRadar);

    // Update config
    if (myRadar->active) {
        RKAddConfig(myRadar,
                    RKConfigKeySNRThreshold, systemPreferences->SNRThreshold,
                    RKConfigKeySQIThreshold, systemPreferences->SQIThreshold,
                    RKConfigKeySystemZCal, systemPreferences->systemZCal[0], systemPreferences->systemZCal[1],
                    RKConfigKeySystemDCal, systemPreferences->systemDCal,
                    RKConfigKeySystemPCal, systemPreferences->systemPCal,
                    RKConfigKeyTransitionGateCount, systemPreferences->transitionGateCount,
                    RKConfigKeyRingFilterGateCount, systemPreferences->ringFilterGateCount,
                    RKConfigKeyNull);
    } else {
        // Adjust the default PRF so that it obeys the transceiver behavior
        uint32_t count = (uint32_t)roundf(1.0e6f * systemPreferences->FPGAFrequencyMHz / systemPreferences->defaultPRF / 16.0f) * 16;
        systemPreferences->defaultPRF = 1.0e6 * systemPreferences->FPGAFrequencyMHz / count;
        RKAddConfig(myRadar,
                    RKConfigKeyPRF, systemPreferences->defaultPRF,
                    RKConfigKeySNRThreshold, systemPreferences->SNRThreshold,
                    RKConfigKeySQIThreshold, systemPreferences->SQIThreshold,
                    RKConfigKeySystemNoise, systemPreferences->noise[0], systemPreferences->noise[1],
                    RKConfigKeySystemZCal, systemPreferences->systemZCal[0], systemPreferences->systemZCal[1],
                    RKConfigKeySystemDCal, systemPreferences->systemDCal,
                    RKConfigKeySystemPCal, systemPreferences->systemPCal,
                    RKConfigKeyTransitionGateCount, systemPreferences->transitionGateCount,
                    RKConfigKeyRingFilterGateCount, systemPreferences->ringFilterGateCount,
                    RKConfigKeyNull);
    }

    // Force waveform reload to propagate the new waveform calibration values
    RKSetWaveform(myRadar, myRadar->waveform);

    // Position
    if (systemPreferences->ignoreGPS) {
        myRadar->desc.initFlags |= RKInitFlagIgnoreGPS;
        myRadar->desc.latitude = systemPreferences->desc.latitude;
        myRadar->desc.longitude = systemPreferences->desc.longitude;
    } else {
        myRadar->desc.initFlags &= ~RKInitFlagIgnoreGPS;
    }

    // Heading
    if (systemPreferences->ignoreHeading) {
        myRadar->desc.initFlags |= RKInitFlagIgnoreHeading;
        myRadar->desc.heading = systemPreferences->desc.heading;
    } else {
        myRadar->desc.initFlags &= ~RKInitFlagIgnoreHeading;
    }

    // Pedestal position latency
    if (myRadar->desc.positionLatency != systemPreferences->desc.positionLatency) {
        myRadar->desc.positionLatency = systemPreferences->desc.positionLatency;
        RKClockSetOffset(myRadar->positionClock, myRadar->desc.positionLatency);
    }

    // Always refresh trigger parameters
    if (myRadar->transceiver) {
        MODULE_RESRC *MOD = (MODULE_RESRC *)myRadar->transceiver;
        //updateTriggerInversionFlags(MOD);
        uint32_t inverse = 0;
        for (k = 0; k < TRIG_COUNT; k++) {
            inverse |= ((1 & systemPreferences->triggerInverse[k]) << k);
            MOD->trig->port[k].delay = systemPreferences->triggerDelay[k];   // This is actual registers on the Gate array
            MOD->triggerPadding[k] = systemPreferences->triggerPadding[k];   // This is for later adjustments of the width
            RKLog("%s Trigger[%s]    delay = %-3d    padding = %-2d\n", MOD->name,
                  k == TRIG_PORT_SYNC ? "S" : (k == TRIG_PORT_TX ? "T" : (k == TRIG_PORT_RX ? "R" : RKIntegerToCommaStyleString(k))),
                  systemPreferences->triggerDelay[k],
                  systemPreferences->triggerPadding[k]);
        }
        RKLog("%s %s\n", MOD->name, RKVariableInString("InverseMask", &inverse, RKValueTypeUInt32InHex));
        MOD->trig->inverse = inverse;
        trigModuleUpdate(MOD->trig);
    }

}

#pragma mark - Main Init, Exec and Free

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *input) {
    int j;
    MODULE_RESRC *MOD = NULL;

    // Allocate and initialize the transceiver board
    if (moduleAlloc(&MOD, radar->desc.initFlags & RKInitFlagVerbose ? 1 : 0)) {
        RKLog("Error. Unable to allocate transceiver.\n");
        return NULL;
    }

    // Keep a copy of the radar reference as suggested in RadarKit
    MOD->radar = radar;

    // Just store the system preference pointer.
    MOD->systemPreferences = (SystemPreferences *)input;

    // Parse out input parameters
    if (MOD->systemPreferences->useLoopback && radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
        RKLog(">loopback = true\n");
    }
    if (MOD->systemPreferences->useInternalClock && radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
        RKLog(">internalClock = true\n");
    }

    // Pulse capacity check
    int capacity = RKGetPulseCapacity(radar);
    if (MOD->systemPreferences->rangeGateCapacity > 0 && MOD->systemPreferences->rangeGateCapacity > capacity) {
        RKLog("Warning. gateCount %s is clamped to the capacity %s",
              RKIntegerToCommaStyleString(MOD->systemPreferences->rangeGateCapacity), RKIntegerToCommaStyleString(capacity));
        MOD->systemPreferences->rangeGateCapacity = capacity;
    }
    MOD->maxRxGateCount = MOD->systemPreferences->rangeGateCapacity;

    // Any custom GPIO port delays
    uint32_t inverse = 0;
    for (j = 0; j < TRIG_COUNT; j++) {
        inverse |= ((1 & MOD->systemPreferences->triggerInverse[j]) << j);
        MOD->trig->port[j].delay = MOD->systemPreferences->triggerDelay[j];   // This is actual registers on the Gate array
        MOD->triggerPadding[j] = MOD->systemPreferences->triggerPadding[j];   // This is for later adjustments of the width
    }
    RKLog("%s %s\n", MOD->name, RKVariableInString("InverseMask", &inverse, RKValueTypeUInt32InHex));

    MOD->trig->inverse = inverse;
    trigModuleUpdate(MOD->trig);

    moduleInit(MOD);

    return (RKTransceiver *)MOD;
}

int pentekTransceiverExec(RKTransceiver transceiver, const char *input, char *feedback) {
    if (transceiver == NULL) {
        RKLog("Transceiver has not been initialized.\n");
        return -1;
    }
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    if (MOD->systemPreferences->verbose > 1) {
        RKLog("%s Received '%s'", MOD->name, input);
    }
    int k, m;
    uint32_t u32;
    uint32_t key;
    uint32_t value;
    double fval1, fval2;
    unsigned long tic;
    unsigned long offset;
//    char *lastLine;
    RKConfig *config;
    char *c;

//    if ((MOD->state & ModuleStateTransceiverReady) != ModuleStateTransceiverReady) {
//        RKLog("%s Not ready yet.\n", MOD->name);
//        if (feedback != NULL) {
//            sprintf(feedback, "NAK. Not ready yet." RKEOL);
//        }
//        return -1;
//    }

    RKRadar *radar = MOD->radar;

//    RKPreference *userPreferences = NULL;
//    RKPreferenceObject *object;
//    char keyword[RKNameLength];

    sprintf(MOD->response, "ACK. No op" RKEOL);

    switch (input[0]) {
        case 'a':
            // Fire a DMAStart
            regDump(MOD);
            sprintf(MOD->response, "ACK. Registers dumped." RKEOL);
            break;

        case 'c':
            // Update user parameters from preference file
            updateSystemPreferencesFromControlFile(MOD->systemPreferences);
            updateRadarParameters(MOD->systemPreferences);
            sprintf(MOD->response, "ACK. Configuration updated." RKEOL);
            break;

        case 'b':
            // Button event
            // radar->healthRelayExec(radar->healthRelay, "state", MOD->response);
            // value = atoi(MOD->response);
            // radar->pedestalExec(radar->pedestal, "state", MOD->response);
            // value += atoi(MOD->response);
            // if (value) {
            //     radar->masterControllerExec(radar->masterController, "z", MOD->response);
            // } else {
            //     radar->masterControllerExec(radar->masterController, "y", MOD->response);
            // }
            k = RKGetEnumFromLatestHealth(radar, "Transmit H");
            if (k == RKStatusEnumNormal) {
                radar->masterControllerExec(radar->masterController, "z", MOD->response);
            } else {
                radar->masterControllerExec(radar->masterController, "y", MOD->response);
            }
            break;

        case 'd':
            // Required to process "disconnect"
            //RKLog("%s Getting 'd' to transceiver %s ...\n", MOD->name, input);
            if (!strcmp(input, "disconnect")) {
                stopModule(MOD);
            }
            break;

        case 'h':
            if (feedback == NULL) {
                return RKResultFailedToExecuteCommand;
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
                        UNDERLINE("w") " [WAVEFORM_NAME] - sets the waveform according to a pseudo-name in the convention:\n"
                        "    h[BB][HH][WWW] - [BB] MHz distributed over [HH] hops with pulse width of [WWW] us.,\n"
                        "                     [WWW] is assumed 1 if not supplied.\n"
                        "        e.g.,\n"
                        "            h4011 - 40-MHz bandwidth over 11 hops using 1-us pulses.\n"
                        "            h40112 - 40-MHz bandwidth over 11 hops using 2-us pulses.\n"
                        "            h2005.1 - 20-MHz bandwidth over 5 hops using 0.1-us pulses.\n"
                        "\n"
                        "    q[BB][WWW] - LFM waveform with bandwidth of [BB] MHz and pulse width of [WWW] us.,\n"
                        "                 [WWW] is assumed 1 if not supplied.\n"
                        "        e.g.,\n"
                        "            q0501 - 5-MHz LFM of 1-us.\n"
                        "\n"
                        "    s[WWW] - single tone rectangular pulse with pulse width of [WWW] us.,\n"
                        "             [WWW] is assumed 1 if not supplied.\n"
                        "        e.g.,\n"
                        "            s1 - 1-us pulse.\n"
                        "\n"
                        "    owm* - Orthogonal Waveform Multiplexing (loads data/waveform/<name>.rkwav\n"
                        "           and matching .owm template; switches to OWM-PPC + RKPulsePairOWM).\n"
                        "        e.g.,\n"
                        "            owm95ecob - OWM 95-us waveform using templates/owm95b.owm.\n"
                        UNDERLINE("wf") " [WAVEFORM_FILENAME] - sets the waveform from FILENAME\n"
                        );
            break;

        case 'n':
            if (MOD->systemPreferences->useCPITWT) {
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
            if (MOD->systemPreferences->useCPITWT && value == RKStatusEnumActive) {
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

                #if defined(READYFLOW_43)

                P716xInitDdcRegs( &MOD->p716xDdcParams[ key ], &MOD->p716xDdcRegs, key, MOD->p716xGlobalParams.brdClkFreq, &MOD->p716xBrdResrc );

                #else

                P716xInitDdcRegs( &MOD->p716xDdcParams[ key ], &MOD->p716xDdcRegs, key, MOD->p716xGlobalParams.brdClkFreq );

                #endif

            } else if (k == 1 && key < 3) {
                sprintf(MOD->response, "ACK. Offset[%d] -> %d" RKEOL, key, MOD->p716xDdcParams[ key ].iDataPreOffset);
            } else {
                sprintf(MOD->response, "NAK. Unable to process." RKEOL);
            }
            break;

        case 'p':
            // Change PRT / PRF / PRC
            if (!strncmp(input, "prt", 3)) {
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
                if (k == 2) {
                    if (fval1 >= 100.0 && fval2 >= 100.0) {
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
            } else if (!strncmp(input, "prc", 3)) {
                k = sscanf(input + 3, "%lf %lf", &fval1, &fval2);
                if (k == 2) {
                    if (fval1 >= 10000.0 && fval2 >= 10000.0) {
                        stopModule(MOD);
                        setDualPRTByCount(MOD, (uint32_t)fval1, (uint32_t)fval2);
                        rxInit(MOD);
                        startModule(MOD);
                        sprintf(MOD->response, "ACK. PRC = %s / %s" RKEOL, RKIntegerToCommaStyleString((long)fval1), RKIntegerToCommaStyleString((long)fval2));
                    } else {
                        sprintf(MOD->response, "NAK. PRC must be >= 10000" RKEOL);
                    }
                } else {
                    if (fval1 >= 10000.0) {
                        stopModule(MOD);
                        setPRTByCount(MOD, (uint32_t)fval1);
                        rxInit(MOD);
                        startModule(MOD);
                        sprintf(MOD->response, "ACK. PRC = %s" RKEOL, RKIntegerToCommaStyleString((long)fval1));
                    } else {
                        sprintf(MOD->response, "NAK. PRC must be >= 10000" RKEOL);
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
                    k = isTransmitTriggerEnabled(MOD);
                    sprintf(MOD->response, "ACK. TX trigger %s." RKEOL, k ? "enabled" : "disabled");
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
            if (MOD->systemPreferences->useCPITWT) {
                //value = RKGetEnumFromLatestHealth(radar, "High Voltage");
                //if (value == RKStatusEnumActive) {
                radar->healthRelayExec(radar->healthRelay, "hv off", MOD->response);
                if (!strncmp(MOD->response, "ACK", 3)) {
                    k++;
                }
                m++;
                //}
                disableTransmitTriggersExceptHPA(MOD);
            } else {
                RKLog("%s Disabling transmit triggers for waveform change.\n", MOD->name);
                disableTransmitTriggers(MOD);
            }
            RKLog("%s Setting waveform to '%s' ...\n", MOD->name, input + (input[1] == ' ' ? 2 : 1));
            int wfStatus = 0;
            if (input[1] == 'f') {
                // Command 'wf FILENAME'
                wfStatus = transmitWaveformFromFile(MOD, input + (input[2] == ' ' ? 3 : 2));
            } else {
                // Command 'w WAVEFORM'
                wfStatus = transmitWaveform(MOD, input + (input[1] == ' ' ? 2 : 1));
            }
            if (wfStatus != 0) {
                break;
            }
            if (m == k) {
                // Wait for another chunk of pulses to come in
                tic = MOD->tic + RKPulseCountForNoiseMeasurement;
                u32 = 0;
                while (MOD->tic < tic && u32++ < 1000) {
                    usleep(10000);
                }
                if (u32 >= 1000){
                    sprintf(MOD->response, "NAK. Something went wrong." RKEOL);
                    break;
                }
                RKMeasureNoise(radar);
                config = RKGetLatestConfig(radar);
                u32 = 0;
                // Measure again (up to 5 times) if it exceeds our expected maximum noise
                while (u32++ < 5 && (config->noise[0] > MAX_NOISE_POW || config->noise[1] > MAX_NOISE_POW)) {
                    RKLog("%s Noise measurement %d: noise = %.2f, %.2f\n", MOD->name, u32, config->noise[0], config->noise[1]);
                    usleep(10000);
                    RKMeasureNoise(radar);
                    config = RKGetLatestConfig(radar);
                }
                RKLog("%s Noise measurement done. noise = %.2f, %.2f\n", MOD->name, config->noise[0], config->noise[1]);
                if (config->noise[0] < 1.0 || config->noise[1] < 1.0) {
                    config->noise[0] = MOD->systemPreferences->noise[0];
                    config->noise[1] = MOD->systemPreferences->noise[1];
                    sprintf(MOD->response, "NAK. Noise measurement failed. Default to %+.2f %+.2f." RKEOL, config->noise[0], config->noise[1]);
                }
                // Turn on the TWT back now if it was on (value RKStatusEnumActive from "High Voltage")
                if (MOD->systemPreferences->useCPITWT) {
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
                RKLog("%s Enabling transmit triggers for waveform ...\n", MOD->name);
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
            m = 0;
            RKSteerEngineExecuteString(radar->steerEngine, MOD->systemPreferences->defaultPedestalMode, MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            m++;
            if (MOD->systemPreferences->useLEDButton >=0 && MOD->systemPreferences->useLEDButton <= 2) {
                RKUserDevice *device = &radar->userDevices[MOD->systemPreferences->useLEDButton];
                device->exec(device->device, "led " GREEN " 0", MOD->response);
                if (!strncmp(MOD->response, "ACK", 3)) {
                    k++;
                }
                m++;
            }
            sprintf(MOD->command, "w %s", MOD->systemPreferences->defaultWaveform);
            radar->transceiverExec(radar->transceiver, MOD->command, MOD->response);
            RKLog("%s Transceiver response = '%s'\n", MOD->name, MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            m++;
            if (k == m) {
                sprintf(MOD->response, "ACK. Everything starts." RKEOL);
            } else {
                sprintf(MOD->response, "NAK. Some errors occurred  (k = %d / %d)." RKEOL, k, m);
            }
            break;

        case 'z':
            k = 0;
            m = 0;
            RKSteerEngineExecuteString(radar->steerEngine, "stop", MOD->response);
            if (!strncmp(MOD->response, "ACK", 3)) {
                k++;
            }
            m++;
            // if (MOD->systemPreferences->useCPITWT) {
            //     radar->healthRelayExec(radar->healthRelay, "hv off", MOD->response);
            //     if (!strncmp(MOD->response, "ACK", 3)) {
            //         k++;
            //     }
            //     m++;
            // }
            if (MOD->systemPreferences->useLEDButton >=0 && MOD->systemPreferences->useLEDButton <= 2) {
                RKUserDevice *device = &radar->userDevices[MOD->systemPreferences->useLEDButton];
                RKLog("LED using userDevice[%d] ...\n", MOD->systemPreferences->useLEDButton);
                device->exec(device->device, "led " ORANGE " 2", MOD->response);
                if (!strncmp(MOD->response, "ACK", 3)) {
                    k++;
                }
                m++;
            }
            disableTransmitTriggers(MOD);
            if (k == m) {
                sprintf(MOD->response, "ACK. Everything stops." RKEOL);
            } else {
                sprintf(MOD->response, "NAK. Some errors occurred  (k = %d / %d)." RKEOL, k, m);
            }
            break;

        default:
            sprintf(MOD->response, "NAK. Not understood." RKEOL);
            break;
    }

    if (feedback != NULL) {
        strcpy(feedback, MOD->response);
        RKStripTail(MOD->response);
        if (MOD->systemPreferences->verbose > 1) {
            RKLog("%s %s\n", MOD->name, MOD->response);
        }
    }
    return RKResultSuccess;
}

int pentekTransceiverFree(RKTransceiver transceiver) {
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    RKLog("%s pentekTransceiverFree()\n", MOD->name);
    stopModule(MOD);
    return moduleFree(MOD);
}
