#include <RadarKit.h>

#include "trxd.c"

// Global variables
RKRadar *myRadar = NULL;

#pragma mark - Static Functions

// Functions
void *exitAfterAWhile(void *s) {
    sleep(5);
    RKLog("Forced exit.\n");
    exit(EXIT_SUCCESS);
}

// Ctrl-C or SIGKILL
static void handleSignals(int signal) {
    if (myRadar == NULL) {
        return;
    }
    fprintf(stderr, "\n");
    RKLog("Caught a %s (%d)  radar->state = 0x%x.\n", RKSignalString(signal), signal, myRadar->state);
    myRadar->pedestalExec(myRadar->pedestal, "stop", NULL);
    RKStop(myRadar);
    pthread_t t;
    pthread_create(&t, NULL, exitAfterAWhile, NULL);
}

static void showHelp() {
    printf("Transceiver Daemon with Pentek 71621\n\n"
           "trxd [options]\n\n"
           "OPTIONS:\n"
           "     Unless specifically stated, all options are interpreted in sequence. Some\n"
           "     options can be specified multiples times for repetitions. For example, the\n"
           "     verbosity is increased by repeating the option multiple times.\n"
           "\n"
           "  -b (--bandwidth) " UNDERLINE("value") "\n"
           "         Sets the system bandwidth to " UNDERLINE("value") " in Hz.\n"
           "         If not specified, the default bandwidth is 5,000,000 Hz.\n"
           "\n"
           "  -c (--core) " UNDERLINE("P,M") " (no space before or after ,)\n"
           "         Sets the number of threads for pulse compression to " UNDERLINE("P") "\n"
           "         and the number of threads for moment product generator to " UNDERLINE("M") ".\n"
           "         If not specified, the default core counts are 8 / 4.\n"
           "\n"
           "  -g (--gate-count) " UNDERLINE("value") "\n"
           "         Sets the gate count to " UNDERLINE("value") "\n"
           "         This argument has no effect if it comes before -s option.\n"
           "\n"
           "  -h (--help)\n"
           "         Shows this help text.\n"
           "\n"
           "  -i (--internal-clock)\n"
           "         Sets the digital transceiver to operate on internal clock.\n"
           "\n"
           "  -p (--pedzy-host)\n"
           "         Sets the host of pedzy pedestal controller.\n"
           "         This option overrids the host specified in configuration file.\n"
           "\n"
           "  -t (--tweeta-host)\n"
           "         Sets the host of tweeta health relay.\n"
           "         This option overrids the host specified in configuration file.\n"
           "\n"
           "  -s (--system) " UNDERLINE("level") "\n"
           "         Sets the system to one of the following levels:\n"
           "          1 - 5-MHz 2,000 gates\n"
           "          2 - 10-MHz 10,000 gates\n"
           "          3 - 20-MHz 20,000 gates\n"
           "          4 - 50-MHz 50,000 gates\n"
           "          5 - 100-MHz 100,000 gates\n"
           "\n"
           "  -v (--verbose)\n"
           "         Increases verbosity level, which can be specified multiple times.\n"
           "\n"
           "trxd v" TRXD_VERSION "\n\n"
           );
}

#pragma mark - TWT Monitor

#define TWT_STATE(s)  \
(s == RKStatusEnumInvalid ? "(NULL)" : \
(s == RKStatusEnumNotOperational ? "Off" : \
(s == RKStatusEnumActive ? "On" : \
(s == RKStatusEnumStandby ? "Standby" : "Other"))))

#define PRF_STATE(s)  \
(s == RKStatusEnumInvalid ? "(NULL)" : \
(s == RKStatusEnumNotOperational ? "Off" : \
(s == RKStatusEnumNormal ? "Normal" : "Other")))

void *monitorTWT(void *in) {
    int s0 = 0;
    int p0 = 0;
    int openCount = 0;

    int wu0, wu1 = RKStatusEnumInvalid;
    int hv0, hv1 = RKStatusEnumInvalid;
    int tx0, tx1 = RKStatusEnumInvalid;

    SystemPreferences *systemPreferences = (SystemPreferences *)in;
    
    // Turn on TWT
    char response[256];
    myRadar->healthRelayExec(myRadar->healthRelay, "twt on", response);
    if (systemPreferences->useLEDButton) {
        myRadar->healthRelayExec(myRadar->healthRelay, "updateled off", response);
    }
    myRadar->healthRelayExec(myRadar->healthRelay, "exint close", response);

    while (myRadar->active) {
        s0 = RKGetEnumFromLatestHealth(myRadar, "TWT Interlock");
        p0 = RKGetEnumFromLatestHealth(myRadar, "TWT Power");
        if (s0 != RKStatusEnumNormal && p0 == RKStatusEnumNormal) {
            if (openCount++ > 1) {
                openCount = 0;
                RKLog("Closing interlock ...");
                myRadar->healthRelayExec(myRadar->healthRelay, "exint close", response);
            }
        } else {
            openCount = 0;
        }
        
        wu0 = RKGetEnumFromLatestHealth(myRadar, "TWT Warmed Up");
        hv0 = RKGetEnumFromLatestHealth(myRadar, "TWT High Voltage");
        tx0 = RKGetEnumFromLatestHealth(myRadar, "PRF");

        if (hv0 == RKStatusEnumOff) {
            if (wu1 != wu0) {
                if (myRadar->desc.initFlags & RKInitFlagVerbose) {
                    RKLog("TWT Warmed Up state change: %s -> %s\n", TWT_STATE(wu1), TWT_STATE(wu0));
                }
                if (systemPreferences->useLEDButton) {
                    if (wu0 == RKStatusEnumNormal) {
                        myRadar->healthRelayExec(myRadar->healthRelay, "led " ORANGE " 2", NULL);
                    } else {
                        myRadar->healthRelayExec(myRadar->healthRelay, "led " GREEN " 2", NULL);
                    }
                }
            }
        } else {
            if (hv1 != hv0 || tx1 != tx0) {
                if (tx1 != tx0) {
                    if (myRadar->desc.initFlags & RKInitFlagVeryVerbose) {
                        RKLog("PRF state change: %s -> %s\n", PRF_STATE(tx1), PRF_STATE(tx0));
                    }
                }
                if (hv1 != hv0) {
                    if (myRadar->desc.initFlags & RKInitFlagVerbose) {
                        RKLog("TWT High Voltage state change: %s -> %s\n", TWT_STATE(hv1), TWT_STATE(hv0));
                    }
                    if (systemPreferences->useLEDButton) {
                        if (hv0 == RKStatusEnumNormal && tx0 == RKStatusEnumNormal) {
                            myRadar->healthRelayExec(myRadar->healthRelay, "led " GREEN " 2", NULL);
                        } else {
                            // Either no high voltage or no pulse, we are not transmitting
                            myRadar->healthRelayExec(myRadar->healthRelay, "led " ORANGE " 2", NULL);
                        }
                    }
                }
            }
        }

        wu1 = wu0;
        hv1 = hv0;
        tx1 = tx0;
        
        usleep(500000);
    }
}

#pragma mark - Radar Parameters

static void updateRadarParameters(SystemPreferences *systemPreferences) {

    int k;

    // Some parameters before the radar is live
    if (!myRadar->active) {
        RKSetProcessingCoreCounts(myRadar, systemPreferences->coresForPulseCompression, systemPreferences->coresForProductGenerator);
        if (!systemPreferences->recordRawData) {
            RKDataRecorderSetDoNotWrite(myRadar->dataRecorder, true);
        }
        if (systemPreferences->doNotWrite) {
            RKSetDoNotWrite(myRadar, true);
            RKDataRecorderSetDoNotWrite(myRadar->dataRecorder, true);
        }
        RKSweepEngineSetHandleFilesScript(myRadar->sweepEngine, "scripts/handlefiles.sh", true);
    }

    // Moment methods
    if (!strncasecmp(systemPreferences->momentMethod, "multilag", 8)) {
        int lagChoice = atoi(systemPreferences->momentMethod + 8);
        RKSetMomentProcessorToMultiLag(myRadar, lagChoice);
        RKLog("Setting moment processor to Multilag %d ...", lagChoice);
    } else {
        RKSetMomentProcessorToPulsePairHop(myRadar);
        RKLog("Moment Processor = Pulse Pair for Frequency Hopping\n");
    }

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
    RKAddConfig(myRadar,
                RKConfigKeyNoise, systemPreferences->noise[0], systemPreferences->noise[1],
                RKConfigKeySystemZCal, systemPreferences->systemZCal[0], systemPreferences->systemZCal[1],
                RKConfigKeySystemDCal, systemPreferences->systemDCal,
                RKConfigKeySystemPCal, systemPreferences->systemPCal * M_PI / 180.0f,
                RKConfigKeySNRThreshold, systemPreferences->SNRThreshold,
                RKConfigKeyNull);

}

static void handlePreferenceFileUpdate(void *in) {
    RKFileMonitor *engine = (RKFileMonitor *)in;
    SystemPreferences *systemPreferences = (SystemPreferences *)engine->userResource;

    RKLog("%s Preference file '%s' update detected.  radar->state = %x.\n", engine->name, engine->filename, myRadar->state);

    // Update user parameters from preference file
    updateSystemPreferencesFromControlFile(systemPreferences);

    updateRadarParameters(systemPreferences);
}

#pragma mark - Main

//
//  M A I N
//
int main(int argc, const char **argv) {

    int k;

    // Logging parameters
    RKSetProgramName("trxd");
    RKSetWantScreenOutput(true);

    // Color output is possible
    char *term = getenv("TERM");
    if (term == NULL || (strcasestr(term, "color") == NULL && strcasestr(term, "ansi") == NULL)) {
        RKSetWantColor(false);
    }

    // Initial system preferences
    SystemPreferences *systemPreferences = systemPreferencesInit();

    // Override with command line input arguments
    updateSystemPreferencesFromCommandLine(systemPreferences, argc, argv, true);
    updateSystemPreferencesFromControlFile(systemPreferences);
    updateSystemPreferencesFromCommandLine(systemPreferences, argc, argv, false);

    // Show and quit if -h was specified
    if (systemPreferences->showHelp) {
        showHelp();
        exit(EXIT_SUCCESS);
    }
    
    // Set the root folder for raw data, moment, health log, etc.
    RKSetUseDailyLog(true);
    RKSetRootFolder(systemPreferences->desc.dataPath);

    // Initial screen output based on verbosity level
    if (!systemPreferences->verbose) {
        RKSetWantScreenOutput(false);
    }
    RKLog("Version %s\n", TRXD_VERSION);
    RKLog("Level II recording: %s\n", systemPreferences->recordRawData ? "true" : "false");
    if (systemPreferences->verbose > 1) {
        printf("TERM = %s --> %s\n", term, rkGlobalParameters.showColor ? "showColor" : "noColor");
    }

    // Do certain condition check to ensure successful operations
    if (systemPreferences->FPGAFrequencyMHz / systemPreferences->ddcDecimation > 80.0f) {
        RKLog("Error. Effective fs = %.2f MHz > 50.0 MHz.\n", systemPreferences->FPGAFrequencyMHz / systemPreferences->ddcDecimation);
        free(systemPreferences);
        return EXIT_FAILURE;
    }

    // Adjust RX trigger delay when we are in loopback mode
    if (systemPreferences->useLoopback) {
        systemPreferences->triggerDelay[TRIG_PORT_RX] -= (unsigned int)((float)systemPreferences->FPGAFrequencyMHz * systemPreferences->loopbackOffsetNs * 1.0e-3f);
        RKLog("RX Trigger adjusted by -%.2f ns to %d for loopback mode.\n", systemPreferences->loopbackOffsetNs, systemPreferences->triggerDelay[TRIG_PORT_RX]);
    }

    // Condition / derive some other variables in RadarDesc
    systemPreferences->desc.pulseCapacity = (uint32_t)ceilf((float)systemPreferences->gateCount * sizeof(RKFloat) / RKSIMDAlignSize) * RKSIMDAlignSize / sizeof(RKFloat);

    // Initialize a radar
    myRadar = RKInitWithDesc(systemPreferences->desc);
    if (myRadar == NULL) {
        RKLog("Error. Could not allocate radar.\n");
        exit(EXIT_FAILURE);
    }

    RKSetVerbose(myRadar, systemPreferences->verbose);
    for (k = 0; k < 256; k++) {
        switch (k) {
            case 'a':
                RKPositionEngineSetVerbose(myRadar->positionEngine, systemPreferences->verbose + systemPreferences->engineVerbose[k]);
                break;
            case 'm':
                RKMomentEngineSetVerbose(myRadar->momentEngine, systemPreferences->verbose + systemPreferences->engineVerbose[k]);
                break;
            case 'p':
                RKPulseCompressionEngineSetVerbose(myRadar->pulseCompressionEngine, systemPreferences->verbose + systemPreferences->engineVerbose[k]);
                break;
            case 's':
                RKSweepEngineSetVerbose(myRadar->sweepEngine, systemPreferences->verbose + systemPreferences->engineVerbose[k]);
                break;
            default:
                break;
        }
    }

    // Show some info
    RKLog("Pedestal input = '%s'\n", systemPreferences->pedzyHost);
    RKLog("Health relay input = '%s'\n", systemPreferences->tweetaHost);

    // Set any radar parameters here:
    updateRadarParameters(systemPreferences);

    // Catch Ctrl-C and exit gracefully
    signal(SIGINT, handleSignals);
    signal(SIGQUIT, handleSignals);

    // Make a command center and add the radar to it
    RKCommandCenter *center = RKCommandCenterInit();
    RKCommandCenterSetVerbose(center, systemPreferences->verbose);
    RKCommandCenterAddRadar(center, myRadar);
    RKCommandCenterStart(center);

    // -------------------------------------------- other threads ------------------------------------------------

    // Copy over some relevant parameters
    RKSetTransceiver(myRadar,
                     (void *)systemPreferences,
                     pentekTransceiverInit,
                     pentekTransceiverExec,
                     pentekTransceiverFree);

    // Build a series of options for pedestal, only pass down the relevant parameters
    if (!strlen(systemPreferences->pedzyHost)) {
        strcpy(systemPreferences->pedzyHost, "localhost");
    }
    RKSetPedestal(myRadar,
                  (void *)systemPreferences->pedzyHost,
                  RKPedestalPedzyInit,
                  RKPedestalPedzyExec,
                  RKPedestalPedzyFree);

    if (!strlen(systemPreferences->tweetaHost)) {
        strcpy(systemPreferences->tweetaHost, "localhost");
    }
    RKSetHealthRelay(myRadar,
                     (void *)systemPreferences->tweetaHost,
                     RKHealthRelayTweetaInit,
                     RKHealthRelayTweetaExec,
                     RKHealthRelayTweetaFree);

    k = RKGoLive(myRadar);

    if (k == RKResultSuccess) {

        RKLog("Radar started.\n");

        RKFileMonitor *preferenceFileMonitor = RKFileMonitorInit(PREFERENCE_FILE, handlePreferenceFileUpdate, systemPreferences);

        // Wait until all connections are established
        while (myRadar->active && (myRadar->healthRelay == NULL || myRadar->pedestal == NULL)) {
            RKLog("Waiting for tweeta and pedzy ...\n");
            usleep(10000);
        }

        pthread_t tid;

        if (systemPreferences->useCPITWT) {
            pthread_create(&tid, NULL, &monitorTWT, systemPreferences);
        }

        RKWaitWhileActive(myRadar);

        RKFileMonitorFree(preferenceFileMonitor);

        if (systemPreferences->useCPITWT) {
            pthread_join(tid, NULL);
        }
    }

    RKCommandCenterRemoveRadar(center, myRadar);
    RKCommandCenterStop(center);
    RKCommandCenterFree(center);

    RKFree(myRadar);

    free(systemPreferences);

    // done
    return EXIT_SUCCESS;
}

                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           
