#include <RadarKit.h>

#include "trxd.c"
#include <getopt.h>

// Global variables
RKRadar *myRadar = NULL;

// Functions
void *exitAfterAWhile(void *s) {
    sleep(10);
    RKLog("Forced exit.\n");
    exit(EXIT_SUCCESS);
}

static void handleSignals(int signal) {
    if (myRadar == NULL) {
        return;
    }
    fprintf(stderr, "\n");
    RKLog("Caught a %s (%d)  radar->state = 0x%x.\n", RKSignalString(signal), signal, myRadar->state);
    myRadar->healthRelayExec(myRadar->healthRelay, "hv off", NULL);
    myRadar->healthRelayExec(myRadar->healthRelay, "led " ORANGE " 2", NULL);
    myRadar->pedestalExec(myRadar->pedestal, "stop", NULL);
    RKStop(myRadar);
    pthread_t t;
    pthread_create(&t, NULL, exitAfterAWhile, NULL);
}

void showHelp() {
    printf("Radar\n\n");
}

void processInput(SystemPreference *systemPreference, int argc, const char **argv) {
    int j, k;
    char keyword[RKNameLength];
    int verb = 0;

    // Read in preference configuration
    RKPreference *userPreference = RKPreferenceInit();
    RKPreferenceObject *object;
    if ((object = RKPreferenceFindKeyword(userPreference, "Name")) != NULL) {
        strcpy(systemPreference->name, object->valueString);
        if (verb) {
            RKLog("Preference.Name: %s\n", systemPreference->name);
        }
    }
    if ((object = RKPreferenceFindKeyword(userPreference, "FilePrefix")) != NULL) {
        strcpy(systemPreference->filePrefix, object->valueString);
        if (verb) {
            RKLog("Preference.FilePrefix: %s\n", systemPreference->filePrefix);
        }
    }
    if ((object = RKPreferenceFindKeyword(userPreference, "Wavelength")) != NULL) {
        systemPreference->wavelength = (float)object->parameters[0];
        if (verb) {
            RKLog("Preference.wavelength: %.4f\n", systemPreference->wavelength);
        }
    }
    if ((object = RKPreferenceFindKeyword(userPreference, "PedzyHost")) != NULL) {
        strcpy(systemPreference->pedzyHost, object->valueString);
        if (verb) {
            RKLog("Preference.PedzyHost: %s\n", systemPreference->pedzyHost);
        }
    }
    if ((object = RKPreferenceFindKeyword(userPreference, "TweetaHost")) != NULL) {
        strcpy(systemPreference->tweetaHost, object->valueString);
        if (verb) {
            RKLog("Preference.TweetaHost: %s\n", systemPreference->tweetaHost);
        }
    }
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerDelay%d", k);
        if ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
            systemPreference->triggerDelay[k] = (unsigned int)object->parameters[0];
            if (verb) {
                RKLog("Preference.%s: %d\n", keyword, systemPreference->triggerDelay[k]);
            }
        }
    }
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerPadding%d", k);
        if ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
            systemPreference->triggerPadding[k] = (unsigned int)object->parameters[0];
            if (verb) {
                RKLog("Preference.%s: %d\n", keyword, systemPreference->triggerDelay[k]);
            }
        }
    }
    k = TRIG_PORT_RX;
    sprintf(keyword, "TriggerDelayRX");
    if ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
        systemPreference->triggerDelay[k] = (unsigned int)object->parameters[0];
        if (verb) {
            RKLog("Preference.%s: %d\n", keyword, systemPreference->triggerDelay[k]);
        }
    }
    //for (k = 0; k < TRIG_COUNT; k++) {
    //    printf("trigger[%d]   delay = %d   padding = %d\n", k, systemPreference->triggerDelay[k], systemPreference->triggerPadding[k]);
    //}
    if ((object = RKPreferenceFindKeyword(userPreference, "PedestalMode")) != NULL) {
        strcpy(systemPreference->pedestalMode, object->valueString);
    } else {
        j = sprintf(systemPreference->pedestalMode, "vol");
        for (k = 0; k < 11; k++) {
            j += sprintf(systemPreference->pedestalMode + j, "p %d 20 180/", k * 2);
        }
        // Erase the last '/'
        systemPreference->pedestalMode[j] = '\0';
    }
    if (verb) {
        RKLog("PedestalMode %s\n", systemPreference->pedestalMode);
    }
    sprintf(keyword, "Noise");
    if ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
        systemPreference->noise[0][0] = object->parameters[0];
        systemPreference->noise[1][0] = object->parameters[1];
        if (verb) {
            RKLog("Preference.%s: %.4f %.4f\n", keyword, systemPreference->noise[0], systemPreference->noise[1]);
        }
    }
    sprintf(keyword, "CalibrationZ");
    if ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
        systemPreference->calibrationZ[0][0] = object->parameters[0];
        systemPreference->calibrationZ[1][0] = object->parameters[1];
        if (verb) {
            RKLog("Preference.%s: %.4f %.4f\n", keyword, systemPreference->calibrationZ[0][0], systemPreference->calibrationZ[1][0]);
        }
    }
    sprintf(keyword, "CalibrationD");
    if ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
        systemPreference->calibrationD[0] = object->parameters[0];
        if (verb) {
            RKLog("Preference.%s: %.4f\n", keyword, systemPreference->calibrationD[0]);
        }
    }
    sprintf(keyword, "CalibrationP");
    if ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
        systemPreference->calibrationP[0] = object->parameters[0];
        if (verb) {
            RKLog("Preference.%s: %.4f\n", keyword, systemPreference->calibrationP[0]);
        }
    }
    sprintf(keyword, "IFtoRFPowerOffsetdB");
    if ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
        systemPreference->IFtoRFPowerOffsetdB = object->parameters[0];
        if (verb) {
            RKLog("Preference.%s: %.4f\n", keyword, systemPreference->IFtoRFPowerOffsetdB);
        }
    }

    RKPreferenceFree(userPreference);

    // A structure unit that encapsulates command line user->parameters
    static struct option long_options[] = {
        {"alarm"                 , no_argument      , NULL, 'A'}, // ASCII 65 - 90 : A - Z
        {"no-color"              , no_argument      , NULL, 'C'},
        {"debug-demo"            , no_argument      , NULL, 'D'},
        {"fs"                    , required_argument, NULL, 'F'},
        {"hp-system"             , no_argument      , NULL, 'H'},
        {"lean-system"           , no_argument      , NULL, 'L'},
        {"medium-system"         , no_argument      , NULL, 'M'},
        {"test-pulse-compression", optional_argument, NULL, 'P'},
        {"test-one-ray"          , no_argument      , NULL, 'R'},
        {"test-processor"        , no_argument      , NULL, 'Q'},
        {"test-simd"             , optional_argument, NULL, 'S'},
        {"show-types"            , no_argument      , NULL, 'T'},
        {"test-parse-values"     , no_argument      , NULL, 'V'},
        {"azimuth"               , required_argument, NULL, 'a'}, // ASCII 97 - 122 : a - z
        {"bandwidth"             , required_argument, NULL, 'b'},
        {"core"                  , required_argument, NULL, 'c'},
        {"prf"                   , required_argument, NULL, 'f'},
        {"gate"                  , required_argument, NULL, 'g'},
        {"help"                  , no_argument      , NULL, 'h'},
        {"loopback"              , no_argument      , NULL, 'l'},
        {"test-mod"              , no_argument      , NULL, 'm'},
        {"pedzy-host"            , required_argument, NULL, 'p'},
        {"quiet"                 , no_argument      , NULL, 'q'},
        {"sim"                   , no_argument      , NULL, 's'},
        {"tweeta-host"           , required_argument, NULL, 't'},
        {"verbose"               , no_argument      , NULL, 'v'},
        {"do-not-write"          , no_argument      , NULL, 'w'},
        {"y"                     , no_argument      , NULL, 'y'},
        {0, 0, 0, 0}
    };

    // Construct short_options from long_options
    char str[1024] = "";
    for (k = 0; k < sizeof(long_options) / sizeof(struct option); k++) {
        struct option *o = &long_options[k];
        snprintf(str + strlen(str), 1024, "%c%s", o->val, o->has_arg == required_argument ? ":" : (o->has_arg == optional_argument ? "::" : ""));
    }
    //printf("str = %s\n", str);
    // Process the input arguments and set the parameters
    int opt, long_index = 0;
    while ((opt = getopt_long(argc, (char **)argv, str, long_options, &long_index)) != -1) {
        switch (opt) {
            case 'C':
                RKSetWantColor(false);
                break;
            case 'D':
                systemPreference->fs = 5000000;
                systemPreference->prf = 6;
                systemPreference->coresForPulseCompression = 2;
                systemPreference->coresForProductGenerator = 2;
                break;
            case 'b':
            case 'F':
                systemPreference->fs = atof(optarg);
                break;
            case 'H':
                systemPreference->fs = 50000000;
                systemPreference->prf = 5000;
                systemPreference->coresForPulseCompression = 10;
                systemPreference->coresForProductGenerator = 4;
                break;
            case 'L':
                systemPreference->fs = 5000000;
                systemPreference->prf = 2000;
                systemPreference->coresForPulseCompression = 2;
                systemPreference->coresForProductGenerator = 2;
                break;
            case 'M':
                systemPreference->fs = 25000000;
                systemPreference->prf = 5000;
                systemPreference->coresForPulseCompression = 6;
                systemPreference->coresForProductGenerator = 4;
                break;
            case 'R':
                RKTestOneRay();
                exit(EXIT_SUCCESS);
                break;
            case 'S':
                // SIMD Tests
                k = RKTestSIMDFlagNull;
                if (optarg) {
                    if (atoi(optarg) > 1) {
                        k |= RKTestSIMDFlagPerformanceTestAll;
                    } else {
                        systemPreference->verbose = MAX(1, systemPreference->verbose);
                    }
                }
                if (systemPreference->verbose) {
                    k |= RKTestSIMDFlagShowNumbers;
                }
                RKTestSIMD(k);
                exit(EXIT_SUCCESS);
                break;
            case 'Q':
                RKTestProcessorSpeed();
                exit(EXIT_SUCCESS);
                break;
            case 'T':
                printf("Option T\n");
                RKShowTypeSizes();
                exit(EXIT_FAILURE);
                break;
            case 'V':
                RKTestParseCommaDelimitedValues();
                exit(EXIT_SUCCESS);
                break;
            case 'c':
                sscanf(optarg, "%d,%d", &systemPreference->coresForPulseCompression, &systemPreference->coresForProductGenerator);
                break;
            case 'f':
                systemPreference->prf = (int)atof(optarg);
                break;
            case 'g':
                systemPreference->gateCount = (int)atof(optarg);
                break;
            case 'h':
                showHelp();
                exit(EXIT_SUCCESS);
                break;
            case 'l':
                systemPreference->useLoopback = true;
                break;
            case 'm':
                // Modulo-math test
                RKTestModuloMath();
                exit(EXIT_SUCCESS);
                break;
            case 'p':
                strncpy(systemPreference->pedzyHost, optarg, sizeof(systemPreference->pedzyHost));
                break;
            case 'q':
                systemPreference->verbose = MAX(systemPreference->verbose - 1, 0);
                break;
            case 't':
                strncpy(systemPreference->tweetaHost, optarg, sizeof(systemPreference->tweetaHost));
                break;
            case 'v':
                systemPreference->verbose++;
                break;
            case 'w':
                systemPreference->doNotWrite = true;
                break;
            case 'y':
                RKTestCacheWrite();
                exit(EXIT_SUCCESS);
                break;
            default:
                exit(EXIT_FAILURE);
                break;
        }
    }
    if (systemPreference->gateCount == 0 && systemPreference->fs > 0) {
        systemPreference->gateCount = 16000;
    }

    return;
}

void *monitorTWT(void *in) {
    int s0 = 0;
    int openCount = 0;

    int hv0, hv1 = StatusEnumInvalid;
    int wu0, wu1 = StatusEnumInvalid;
    
    // Turn on TWT
    char response[256];
    myRadar->healthRelayExec(myRadar->healthRelay, "twt on", response);
    myRadar->healthRelayExec(myRadar->healthRelay, "updateled off", response);
    myRadar->healthRelayExec(myRadar->healthRelay, "exint close", response);

    while (true) {
        s0 = RKGetEnumFromLatestHealth(myRadar, "TWT Interlock");
        if (s0 == 1) {
            if (openCount++ > 1) {
                RKLog("Closing interlock ...");
                myRadar->healthRelayExec(myRadar->healthRelay, "exint close", response);
            }
        }
        openCount = 0;
        
        hv0 = RKGetEnumFromLatestHealth(myRadar, "TWT High Voltage");
        if (hv0 == StatusEnumOff) {
            wu0 = RKGetEnumFromLatestHealth(myRadar, "TWT Warmed Up");
            if (wu1 != wu0) {
                if (myRadar->desc.initFlags & RKInitFlagVerbose) {
                    RKLog("TWT Warmed Up state change.  %d -> %d\n", wu1, wu0);
                }
                if (hv0 == StatusEnumOff) {
                    if (wu0 == StatusEnumNormal) {
                        myRadar->healthRelayExec(myRadar->healthRelay, "led " ORANGE " 2", NULL);
                    } else {
                        myRadar->healthRelayExec(myRadar->healthRelay, "led " GREEN " 2", NULL);
                    }
                }
                wu1 = wu0;
            }
        } else {
            if (hv1 != hv0) {
                if (myRadar->desc.initFlags & RKInitFlagVerbose) {
                    RKLog("TWT High Voltage state change.  %d -> %d\n", hv1, hv0);
                }
                if (hv0 == StatusEnumOff) {
                } else {
                    myRadar->healthRelayExec(myRadar->healthRelay, "led " GREEN " 2", NULL);
                }
                hv1 = hv0;
            }
        }
        usleep(500000);
    }
}

//
//  M A I N
//
int main(int argc, const char **argv) {

    int j, k;

    // Allocate a system preference struct
    SystemPreference *systemPreference = (SystemPreference *)malloc(sizeof(SystemPreference));
    memset(systemPreference, 0, sizeof(SystemPreference));
    // External IO pins to have default delay
    for (k = 0; k < 8; k++) {
        systemPreference->triggerDelay[k] = TRIG_DEFAULT_DELAY;
        systemPreference->triggerPadding[k] = TRIG_DEFAULT_PADDING;
    }
    systemPreference->fs = 50000000;
    systemPreference->prf = 5000;
    systemPreference->coresForPulseCompression = 6;
    systemPreference->coresForProductGenerator = 4;
    systemPreference->noise[0][0] = 1.0f;
    systemPreference->noise[1][0] = 1.0f;
    systemPreference->calibrationZ[0][0] = -80.0f;
    systemPreference->calibrationZ[1][0] = -80.0f;
    systemPreference->calibrationD[0] = 0.0f;
    systemPreference->calibrationP[0] = 0.0f;
    systemPreference->latitude = 35.181251;
    systemPreference->longitude = -97.436752;

    RKSetProgramName("iRadar");
    RKSetWantScreenOutput(true);

    // Override with command line input arguments
    processInput(systemPreference, argc, argv);

    // Build an initialization description
    RKRadarDesc desc;
    memset(&desc, 0, sizeof(RKRadarDesc));
    desc.initFlags = RKInitFlagAllocEverything;
    desc.pulseCapacity = (uint32_t)ceilf((float)systemPreference->gateCount * sizeof(RKFloat) / RKSIMDAlignSize) / sizeof(RKFloat) * RKSIMDAlignSize;
    if (systemPreference->gateCount >= 4000) {
        desc.pulseToRayRatio = ceilf((float)systemPreference->gateCount / 1600);
        desc.pulseBufferDepth = RKBuffer0SlotCount;
    } else {
        desc.pulseToRayRatio = 1;
        desc.pulseBufferDepth = 10000;
    }
    desc.rayBufferDepth = 3600;
    desc.latitude = systemPreference->latitude;
    desc.longitude = systemPreference->longitude;
    desc.radarHeight = 2.5f;
    desc.wavelength = systemPreference->wavelength;
    strcpy(desc.name, systemPreference->name);
    strcpy(desc.filePrefix, systemPreference->filePrefix);
    myRadar = RKInitWithDesc(desc);

    if (myRadar == NULL) {
        RKLog("Error. Could not allocate radar.\n");
        exit(EXIT_FAILURE);
    }

    RKAddConfig(myRadar,
                RKConfigKeyPRF, systemPreference->prf,
                RKConfigKeyNoise, systemPreference->noise[0][0], systemPreference->noise[1][0],
                RKConfigKeyZCal, systemPreference->calibrationZ[0][0], systemPreference->calibrationZ[1][0],
                RKConfigKeyDCal, systemPreference->calibrationD[0],
                RKConfigKeyPCal, systemPreference->calibrationP[0] * M_PI / 180.0f,
                RKConfigKeyNull);

    RKSetVerbose(myRadar, systemPreference->verbose);

    RKCommandCenter *center = RKCommandCenterInit();
    RKCommandCenterSetVerbose(center, systemPreference->verbose);
    RKCommandCenterAddRadar(center, myRadar);
    RKCommandCenterStart(center);

    // Catch Ctrl-C and exit gracefully
    signal(SIGINT, handleSignals);
    signal(SIGQUIT, handleSignals);

    // Set any parameters here:
    RKSetProcessingCoreCounts(myRadar, systemPreference->coresForPulseCompression, systemPreference->coresForProductGenerator);
    RKSetDoNotWrite(myRadar, systemPreference->doNotWrite);
    RKFileEngineSetDoNotWrite(myRadar->fileEngine, true);

    RKLog("Radar started.\n");

    // -------------------------------------------- other threads ------------------------------------------------

    // Copy over some relevant parameters
    RKSetTransceiver(myRadar,
                     (void *)systemPreference,
                     pentekTransceiverInit,
                     pentekTransceiverExec,
                     pentekTransceiverFree);

    // Build a series of options for pedestal, only pass down the relevant parameters
    if (!strlen(systemPreference->pedzyHost)) {
        strcpy(systemPreference->pedzyHost, "localhost");
    }
    RKLog("Pedestal input = '%s'", systemPreference->pedzyHost);
    RKSetPedestal(myRadar,
                  (void *)systemPreference->pedzyHost,
                  RKPedestalPedzyInit,
                  RKPedestalPedzyExec,
                  RKPedestalPedzyFree);

    if (!strlen(systemPreference->tweetaHost)) {
        strcpy(systemPreference->tweetaHost, "localhost");
    }
    RKLog("Health relay input = '%s'", systemPreference->tweetaHost);
    RKSetHealthRelay(myRadar,
                     (void *)systemPreference->tweetaHost,
                     RKHealthRelayTweetaInit,
                     RKHealthRelayTweetaExec,
                     RKHealthRelayTweetaFree);

    RKGoLive(myRadar);

    // Wait until all connections are established
    while (myRadar->healthRelay == NULL || myRadar->pedestal == NULL) {
        RKLog("Waiting for tweeta and pedzy ...\n");
        usleep(10000);
    }
    
    pthread_t tid;
    pthread_create(&tid, NULL, &monitorTWT, NULL);

    RKWaitWhileActive(myRadar);

    RKCommandCenterRemoveRadar(center, myRadar);
    RKCommandCenterStop(center);
    RKCommandCenterFree(center);

    RKFree(myRadar);

    free(systemPreference);

    // done
    return EXIT_SUCCESS;
}

