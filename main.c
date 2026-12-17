#include <RadarKit.h>

#include "trxd.c"

#if !defined(__RKVersionNumber__) || (__RKVersionNumber__ < 60500)
#error "RadarKit version 6.5.0 or later is required."
#endif

#pragma mark - Static Functions

// Functions
void *exitAfterAWhile(void *s) {
    sleep(5);
    RKLog("Forced exit.\n");
    exit(EXIT_SUCCESS);
}

// Ctrl-C or SIGKILL
static void handleSignals(int sig) {
    if (myRadar == NULL) {
        return;
    }
    fprintf(stderr, "\n");
    RKLog("Caught a %s (%d)  radar->state = 0x%x.\n", RKSignalString(sig), sig, myRadar->state);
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
           "     All options can be set through the configuration file " UNDERLINE("pref.conf") ", which is\n"
           "     stored in the folder where the transceiver program resides. These options\n"
           "     are provided as a means to quickly override some of them for quick tests.\n"
           "\n"
           "  -c (--core) " UNDERLINE("P,M,F") " (no space before or after ,)\n"
           "         Sets the number of threads for pulse compression to " UNDERLINE("P") ", the number of\n"
           "         threads for moment product generator to " UNDERLINE("M") ", and the number of threads.\n"
           "         for ring filter to F."
           "\n"
           "  -f (--prf) " UNDERLINE("value") "\n"
           "         Sets the default PRF to " UNDERLINE("value") "\n"
           "         This argument has no effect if it comes before -s option.\n"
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
           "  -l (--loopback)\n"
           "         Sets the digital transceiver to use a loopback operation. In this mode, the\n"
           "         software is expecting a direct IF connection from TX Ch2 to RX Ch3.\n"
           "\n"
           "  -p (--pedzy-host)\n"
           "         Sets the host of pedzy pedestal controller.\n"
           "         This option overrids the host specified in configuration file.\n"
           "\n"
           "  -t (--tweeta-host)\n"
           "         Sets the host of tweeta health relay.\n"
           "         This option overrids the host specified in configuration file.\n"
           "\n"
           "  -s (--ssetsystem) " UNDERLINE("level") "\n"
           "         Overrides the system to one of the following levels:\n"
           "          1 - 5-MHz 4,000 pulse gates, 2,000 ray gates (x2)\n"
           "          2 - 10-MHz 10,000 pulse gates, 2,500 ray gates (x4)\n"
           "          3 - 20-MHz 20,000 pulse gates, 2,500 ray gates (x8)\n"
           "          4 - 50-MHz 50,000 pulse gates, 3,125 ray gates (x16)\n"
           "          5 - 100-MHz 100,000 pulse gates, 3,125 ray gates (x32)\n"
           "\n"
           "  -v (--verbose)\n"
           "         Increases verbosity level, which can be specified multiple times.\n"
           "\n"
           ENGINE_VERBOSE_HELP_STRING
           "trxd v" TRXD_VERSION "\n\n"
           );
}

#pragma region TWT Monitor

#define TWT_STATE(s)  \
(s == RKStatusEnumInvalid ? "(NULL)" : \
(s == RKStatusEnumNotOperational ? "Off" : \
(s == RKStatusEnumActive ? "On" : \
(s == RKStatusEnumStandby ? "Standby" : "Other"))))

#define SSPA_STATE(s) \
(s == RKStatusEnumOff ? "Off" : \
(s == RKStatusEnumCritical ? "Critical" : \
(s == RKStatusEnumStandby ? "Standby" : \
(s == RKStatusEnumNormal ? "Normal" : "Other"))))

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

    int tic = 0;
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
        //printf("w0 = %d   hv0 = %d   tic = %d\n", wu0, hv0, tic);

        if (hv0 == RKStatusEnumOff || hv0 == RKStatusEnumStandby) {
            if (wu1 != wu0 || tic % 10 == 0) {
                if (wu1 != wu0 && myRadar->desc.initFlags & RKInitFlagVerbose) {
                    RKLog("TWT Warmed Up state update: %d (%s) -> %d (%s)\n",
                    wu1, TWT_STATE(wu1), wu0, TWT_STATE(wu0));
                }
                if (systemPreferences->useLEDButton) {
                    //printf("w0 = %d\n", wu0);
                    if (wu0 == RKStatusEnumNotOperational) {
                        myRadar->healthRelayExec(myRadar->healthRelay, "led " RED " 0", NULL);
                    } else if (wu0 == RKStatusEnumNormal) {
                        myRadar->healthRelayExec(myRadar->healthRelay, "led " ORANGE " 2", NULL);
                    }
                }
                wu1 = wu0;
            }
        } else {
            if (hv1 != hv0 || tx1 != tx0) {
                if (tx1 != tx0) {
                    if (myRadar->desc.initFlags & RKInitFlagVeryVerbose) {
                        RKLog("PRF state update: %s -> %s\n", PRF_STATE(tx1), PRF_STATE(tx0));
                    }
                    tx1 = tx0;
                }
                if (hv1 != hv0 || tic % 10 == 0) {
                    hv1 = hv0;
                    if (myRadar->desc.initFlags & RKInitFlagVerbose) {
                        RKLog("TWT High Voltage state update: %s -> %s\n", TWT_STATE(hv1), TWT_STATE(hv0));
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
            } else if (tic % 10 == 0 && systemPreferences->useLEDButton && hv0 == RKStatusEnumNormal) {
                myRadar->healthRelayExec(myRadar->healthRelay, "led " GREEN " 0", NULL);
            }
        }
        usleep(500000);
        tic++;
    }
}

#pragma region SSPA Monitor

void *monitorSSPA(void *in) {
    SystemPreferences *systemPreferences = (SystemPreferences *)in;

    int p0, p1;
    int v0, v1;
    int t0, t1;
    RKClientState c0, c1;
    RKUserDevice *led = NULL;
    RKHealthRelayTweeta *ledDevice = NULL;

    if (systemPreferences->useLEDButton >=0 && systemPreferences->useLEDButton <= 2) {
        led = &myRadar->userDevices[systemPreferences->useLEDButton];
        ledDevice = (RKHealthRelayTweeta *)led->device;
        RKLog("SSPA monitor started for LED at RKHealthNodeUser%u.\n", systemPreferences->useLEDButton);
    }

    p1 = RKStatusEnumNormal;
    v1 = RKStatusEnumStandby;
    t1 = RKStatusEnumStandby;
    c1 = RKClientStateConnected;
    bool changeLed = false;
    while (myRadar->active) {
        p0 = RKGetEnumFromLatestHealth(myRadar, "TX1 Power");
        v0 = RKGetEnumFromLatestHealth(myRadar, "TX 50V1");
        t0 = RKGetEnumFromLatestHealth(myRadar, "Transmit H");
        c0 = ledDevice->client->state;
        if (p1 != p0) {
            RKLog("SSPA TX1 Power state update: %s -> %s\n", SSPA_STATE(p1), SSPA_STATE(p0));
            changeLed = true;
            p1 = p0;
        }
        if (t1 != t0) {
            RKLog("SSPA Transmit H state update: %s -> %s\n", SSPA_STATE(t1), SSPA_STATE(t0));
            changeLed = true;
            t1 = t0;
        }
        if (v1 != v0) {
            RKLog("SSPA TX 50V1 state update: %s -> %s\n", SSPA_STATE(v1), SSPA_STATE(v0));
            changeLed = true;
            v1 = v0;
        }
        if (c1 != c0) {
            RKLog("LED device client state update: %d -> %d\n", c1, c0);
            changeLed = true;
            c1 = c0;
        }
        if (led != NULL && changeLed) {
            if (p0 == RKStatusEnumNormal) {
                if (t0 == RKStatusEnumNormal) {
                    led->exec(led->device, "led " GREEN " 0", NULL);
                } else if (v0 == RKStatusEnumNormal) {
                   led->exec(led->device, "led " ORANGE " 2", NULL);
                } else if (v0 == RKStatusEnumOff || t0 == RKStatusEnumOff) {
                    led->exec(led->device, "led " ORANGE " 0", NULL);
                } else {
                    led->exec(led->device, "led " BLUE " 1", NULL);
                }
            } else if (p0 == RKStatusEnumOff) {
                led->exec(led->device, "led " RED " 0", NULL);
            } else {
                led->exec(led->device, "led " BLUE " 1", NULL);
            }
            changeLed = false;
        }
        usleep(500000);
    }
}

static void handlePreferenceFileUpdate(void *in) {
    RKFileMonitor *engine = (RKFileMonitor *)in;
    SystemPreferences *systemPreferences = (SystemPreferences *)engine->userResource;

    RKLog("%s Preference file '%s' update detected.  radar->state = %x.\n", engine->name, engine->filename, myRadar->state);

    // Update user parameters from preference file
    updateSystemPreferencesFromControlFile(systemPreferences);

    updateRadarParameters(systemPreferences);
}

#pragma region Main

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
    RKSetRootDataFolder(systemPreferences->desc.dataPath);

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
    systemPreferences->desc.pulseCapacity = (uint32_t)ceilf((float)systemPreferences->rangeGateCapacity * sizeof(RKFloat) / RKMemoryAlignSize) * RKMemoryAlignSize / sizeof(RKFloat);

    // Initialize a radar
    myRadar = RKInitWithDesc(systemPreferences->desc);
    if (myRadar == NULL) {
        RKLog("Error. Could not allocate radar.\n");
        exit(EXIT_FAILURE);
    }

    // Verbosity
    RKSetVerbosity(myRadar, systemPreferences->verbose);
    RKSetVerbosityUsingArray(myRadar, systemPreferences->engineVerbose);

    // Show some info
    RKLog("Pedestal input = '%s'\n", systemPreferences->pedzyHost);
    RKLog("Health relay input = '%s'\n", systemPreferences->tweetaHost);

    // Set any radar parameters here:
    updateRadarParameters(systemPreferences);

    // Catch Ctrl-C and exit gracefully
    signal(SIGINT, handleSignals);
    signal(SIGQUIT, handleSignals);
    signal(SIGUSR1, handleSignals);

    // Make a command center and add the radar to it
    RKCommandCenter *center = RKCommandCenterInit();
    RKCommandCenterSetVerbose(center, systemPreferences->verbose);
    RKCommandCenterAddRadar(center, myRadar);
    RKCommandCenterStart(center);

    // Make a reporter and have it call a RadarHub
    RKReporter *reporter = NULL;
    if (strlen(systemPreferences->radarHubHost)) {
        RKLog("systemPreferences->radarHubHost = '%s'\n", systemPreferences->radarHubHost);
        reporter = RKReporterInitWithRadarAndHostPathway(myRadar, systemPreferences->radarHubHost);
        if (reporter == NULL) {
            RKLog("Error. Unable to initiate reporter\n");
        } else {
            int v = MAX(systemPreferences->verbose, systemPreferences->engineVerbose['w']);
            RKReporterSetVerbose(reporter, v);
            RKReporterStart(reporter);
        }
    }

    // -------------------------------------------- other threads ------------------------------------------------

    // Copy over some relevant parameters
    RKSetTransceiver(myRadar,
                     (void *)systemPreferences,
                     pentekTransceiverInit,
                     pentekTransceiverExec,
                     pentekTransceiverFree);

    // Build a series of options for pedestal, only pass down the relevant parameters
    if (strlen(systemPreferences->pedzyHost)) {
        RKSetPedestal(myRadar,
                      (void *)systemPreferences->pedzyHost,
                      RKPedestalPedzyInit,
                      RKPedestalPedzyExec,
                      RKPedestalPedzyFree);
    } else {
        RKSetPedestal(myRadar,
                      NULL,
                      RKTestPedestalInit,
                      RKTestPedestalExec,
                      RKTestPedestalFree);
    }

    if (strlen(systemPreferences->tweetaHost)) {
        RKSetHealthRelay(myRadar,
                         (void *)systemPreferences->tweetaHost,
                         RKHealthRelayTweetaInit,
                         RKHealthRelayTweetaExec,
                         RKHealthRelayTweetaFree);
    }

    for (k = 0; k < 8; k++) {
        if (strlen(systemPreferences->userDevices[k])) {
            char *space = strrchr(systemPreferences->userDevices[k], ' ');
            if (space) {
                *space++ = '\0';
                if (!strcmp("NMEA", space)) {
                    RKSetUserDevice(myRadar, k,
                                    (void *)systemPreferences->userDevices[k],
                                    RKHealthRelayNaveenInit,
                                    RKHealthRelayNaveenExec,
                                    RKHealthRelayNaveenFree);
                } else if (!strcmp("RKHealth", space)) {
                    RKSetUserDevice(myRadar, k,
                                    (void *)systemPreferences->userDevices[k],
                                    RKHealthRelayTweetaInit,
                                    RKHealthRelayTweetaExec,
                                    RKHealthRelayTweetaFree);
                } else {
                    RKLog("Warning. Unrecognized user device type '%s' for device '%s'. Ignoring ...\n", space + 1, systemPreferences->userDevices[k]);
                }
            } else {
                RKSetUserDevice(myRadar, k,
                                (void *)systemPreferences->userDevices[k],
                                RKHealthRelayTweetaInit,
                                RKHealthRelayTweetaExec,
                                RKHealthRelayTweetaFree);
            }
        }
    }

    // Register pulse compressor / calibrator module once before RKGoLive()
    // When OWM is enabled, RKOWMResource acts as a unified module that handles both
    // OWM waveforms and standard (PPC / built-in) waveforms without runtime RKSetUserModule() swaps.
    #if defined(TRXD_USE_OWM)
    if (systemPreferences->useOWM) {
        RKOWMSetUnifiedMode(true, systemPreferences->usePPC);
        if (myRadar->userModuleInit != &RKOWMResourceInit) {
            RKSetUserModule(myRadar, &RKOWMResourceInit, &RKOWMResourceFree, &RKOWMCompressor, &RKOWMCalibrator);
        }
    } else if (systemPreferences->usePPC) {
        RKSetUserModule(myRadar, &PPCInit, &PPCFree, &PPCCompressor, &PPCCalibrator);
    }
    #else
    if (systemPreferences->usePPC) {
        RKSetUserModule(myRadar, &PPCInit, &PPCFree, &PPCCompressor, &PPCCalibrator);
    }
    #endif

    k = RKGoLive(myRadar);

    if (k == RKResultSuccess) {

        RKFileMonitor *preferenceFileMonitor = RKFileMonitorInit(PREFERENCE_FILE, handlePreferenceFileUpdate, systemPreferences);

        // Wait until all connections are established
        while (!myRadar->active) {
            RKLog("Waiting for tweeta and pedzy ...\n");
            usleep(50000);
        }

        pthread_t tid = (pthread_t)0;

        // Launch a TWT monitor if tweeta health relay is connected
        if (myRadar->healthRelay != NULL) {
            if (systemPreferences->useCPITWT == true) {
                pthread_create(&tid, NULL, &monitorTWT, systemPreferences);
            } else if (systemPreferences->useLEDButton >=0 && systemPreferences->useLEDButton <= 2) {
                pthread_create(&tid, NULL, &monitorSSPA, systemPreferences);
            }
        }

        RKWaitWhileActive(myRadar);

        RKFileMonitorFree(preferenceFileMonitor);

        if (tid) {
            pthread_join(tid, NULL);
        }
    }

    // Clean up
    RKCommandCenterRemoveRadar(center, myRadar);
    RKCommandCenterStop(center);
    RKCommandCenterFree(center);
    if (reporter) {
        RKReporterStop(reporter);
        RKReporterFree(reporter);
    }
    RKFree(myRadar);
    free(systemPreferences);

    // done
    return EXIT_SUCCESS;
}
