#include <RadarKit.h>

#include "trxd.c"
#include <getopt.h>

// Global variables
RKRadar *myRadar = NULL;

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

void showHelp() {
    printf("Radar\n\n");
}

enum ParameterType {
    ParameterTypeInt,
    ParameterTypeUInt,
    ParameterTypeBool,
    ParameterTypeFloat,
    ParameterTypeDouble,
    ParameterTypeString
};

static void processParameterInput(RKPreference *userPreference, int verb, char *keyword, void *parameter, int ParameterType, int count) {
    RKPreferenceObject *object = RKPreferenceFindKeyword(userPreference, keyword);
    if (object != NULL) {
        char string[RKNameLength];
        int k = snprintf(string, RKNameLength, "Preference.%s", keyword);
        for (int i = 0; i < count; i++) {
            switch (ParameterType) {
                case ParameterTypeInt:
                    ((int *)parameter)[i] =  (int)MIN(MAX(object->doubleValues[i], -1.0e9), 1.0e9);
                    k += snprintf(string + k, RKNameLength - k, " %u", ((int *)parameter)[i]);
                    break;
                case ParameterTypeUInt:
                    ((unsigned int *)parameter)[i] =  (unsigned int)MIN(MAX(object->doubleValues[i], 0.0), 1.0e9);
                    k += snprintf(string + k, RKNameLength - k, " %u", ((unsigned int *)parameter)[i]);
                    break;
                case ParameterTypeBool:
                    ((bool *)parameter)[i] =  object->boolValues[i];
                    k += snprintf(string + k, RKNameLength - k, " %s", ((bool *)parameter)[i] ? "True" : "False");
                    break;
                case ParameterTypeFloat:
                    ((float *)parameter)[i] =  MIN(MAX(object->doubleValues[i], -1.0e9), 1.0e9);
                    k += snprintf(string + k, RKNameLength - k, " %.4f", ((float *)parameter)[i]);
                    break;
                case ParameterTypeDouble:
                    ((double *)parameter)[i] =  MIN(MAX(object->doubleValues[i], -1.0e9), 1.0e9);
                    k += snprintf(string + k, RKNameLength - k, " %.4f", ((double *)parameter)[i]);
                    break;
                case ParameterTypeString:
                    // For string type, count is used as the maximum length, i = count ensure there is only 1 iteration
                    strncpy((char *)parameter, object->valueString, count);
                    k += snprintf(string + k, RKNameLength - k, " %s", (char *)parameter);
                    i = count;
                    break;
                default:
                    break;
            }
        }
        if (verb) {
            RKLog(">%s\n", string);
        }
    }
}

#define processStringInput(u, v, c, p)  processParameterInput(u, v, c, p, ParameterTypeString, sizeof(p))

void processInput(SystemPreference *systemPreference, int argc, const char **argv) {
    int k;
    double values[4];
    char keyword[RKNameLength];
	int verb = systemPreference->verbose;

    // Read in preference configuration
    RKPreference *userPreference = RKPreferenceInit();
    RKPreferenceObject *object;

    processStringInput(userPreference, verb, "Name",       systemPreference->name);
    processStringInput(userPreference, verb, "FilePrefix", systemPreference->filePrefix);
    processStringInput(userPreference, verb, "DataPath",   systemPreference->dataPath);
    processStringInput(userPreference, verb, "PedzyHost",  systemPreference->pedzyHost);
    processStringInput(userPreference, verb, "TweetaHost", systemPreference->tweetaHost);
    processParameterInput(userPreference, verb, "Wavelength", &systemPreference->wavelength, ParameterTypeDouble, 1);
    processParameterInput(userPreference, verb, "Noise", values, ParameterTypeFloat, 2);
    systemPreference->noise[0][0] = values[0];
    systemPreference->noise[1][0] = values[1];
    processParameterInput(userPreference, verb, "CalibrationZ", values, ParameterTypeDouble, 2);
    systemPreference->calibrationZ[0][0] = values[0];
    systemPreference->calibrationZ[1][0] = values[1];
    processParameterInput(userPreference, verb, "CalibrationD",             systemPreference->calibrationD,                ParameterTypeFloat, 1);
    processParameterInput(userPreference, verb, "CalibrationP",             systemPreference->calibrationP,                ParameterTypeFloat, 1);
    processParameterInput(userPreference, verb, "SNRThreshold",             &systemPreference->SNRThreshold,               ParameterTypeFloat, 1);
    processParameterInput(userPreference, verb, "IFtoRFPowerOffsetdB",      &systemPreference->IFtoRFPowerOffsetdB,        ParameterTypeFloat, 1);
    processParameterInput(userPreference, verb, "MaximumDutyCycle",         &systemPreference->maximumDutyCycle,           ParameterTypeFloat, 1);
    processParameterInput(userPreference, verb, "UseLEDButton",             &systemPreference->useLEDButton,               ParameterTypeBool,  1);
    processParameterInput(userPreference, verb, "UseCPITWT",                &systemPreference->useCPITWT,                  ParameterTypeBool,  1);
    processParameterInput(userPreference, verb, "UseXLNPowerSupply",        &systemPreference->useXLNPowerSupply,          ParameterTypeBool,  1);
    processParameterInput(userPreference, verb, "UseDigitalUpConverter",    &systemPreference->useDigitalUpConverter,      ParameterTypeBool,  1);
	processParameterInput(userPreference, verb, "IntermediateFrequencyMHz", &systemPreference->intermediateFrequencyMHz,   ParameterTypeFloat, 1);
    processParameterInput(userPreference, verb, "FPGAFrequencyMHz",         &systemPreference->FPGAFrequencyMHz,           ParameterTypeFloat, 1);
	processParameterInput(userPreference, verb, "FPGAFrequencyMHz",         &systemPreference->FPGAFrequencyMHz,           ParameterTypeFloat, 1);
    processParameterInput(userPreference, verb, "DDCDecimation",            &systemPreference->ddcDecimation,              ParameterTypeUInt,  1);
    processParameterInput(userPreference, verb, "TriggerDelayRX",           &systemPreference->triggerDelay[TRIG_PORT_RX], ParameterTypeUInt,  1);
    processParameterInput(userPreference, verb, "TriggerDelayTX",           &systemPreference->triggerDelay[TRIG_PORT_TX], ParameterTypeUInt,  1);
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerDelay%d", k);
        processParameterInput(userPreference, verb, keyword, &systemPreference->triggerDelay[k], ParameterTypeUInt, 1);
    }
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerPadding%d", k);
        processParameterInput(userPreference, verb, keyword, &systemPreference->triggerPadding[k], ParameterTypeUInt, 1);
    }
    processStringInput(userPreference, verb, "DefaultWaveform",     systemPreference->defaultWaveform);
    processStringInput(userPreference, verb, "DefaultPedestalMode", systemPreference->defaultPedestalMode);

    k = 0;
    sprintf(keyword, "Shortcut");
    while ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
        RKParseQuotedStrings(object->valueString, systemPreference->controls[k].label, systemPreference->controls[k].command, NULL);
        k++;
    }

    RKPreferenceFree(userPreference);

    // A structure unit that encapsulates command line user->doubleValues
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
        {"test-parse-values"     , no_argument      , NULL, 'U'},
		{"show-preferences"      , no_argument      , NULL, 'X'},
        {"azimuth"               , required_argument, NULL, 'a'}, // ASCII 97 - 122 : a - z
        {"bandwidth"             , required_argument, NULL, 'b'},
        {"core"                  , required_argument, NULL, 'c'},
        {"prf"                   , required_argument, NULL, 'f'},
        {"gate"                  , required_argument, NULL, 'g'},
        {"help"                  , no_argument      , NULL, 'h'},
        {"internal-clock"        , no_argument      , NULL, 'i'},
        {"loopback"              , no_argument      , NULL, 'l'},
        {"test-mod"              , no_argument      , NULL, 'm'},
        {"pedzy-host"            , required_argument, NULL, 'p'},
        {"quiet"                 , no_argument      , NULL, 'q'},
        {"record-iq"             , no_argument      , NULL, 'r'},
        {"sim"                   , no_argument      , NULL, 's'},
        {"tweeta-host"           , required_argument, NULL, 't'},
        {"verbose"               , no_argument      , NULL, 'v'},
        {"version"               , no_argument      , NULL, 'V'},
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
				systemPreference->gateCount = 8000;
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
            case 'U':
                RKTestParseCommaDelimitedValues();
                exit(EXIT_SUCCESS);
                break;
			case 'X':
				systemPreference->verbose = 1;
				processInput(systemPreference, argc, argv);
				free(systemPreference);
				exit(EXIT_SUCCESS);
				break;
            case 'V':
                printf("%s\n", TRXD_VERSION);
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
            case 'i':
                systemPreference->useInternalClock = true;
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
            case 'r':
                systemPreference->recordRawData = true;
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
        systemPreference->gateCount = 30000;
    }

    return;
}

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

	SystemPreference *systemPreferences = (SystemPreference *)in;
    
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

    // Turn off TWT
    myRadar->healthRelayExec(myRadar->healthRelay, "hv off", NULL);
    if (systemPreferences->useLEDButton) {
        myRadar->healthRelayExec(myRadar->healthRelay, "led " ORANGE " 2", NULL);
    }
}

//
//  M A I N
//
int main(int argc, const char **argv) {

	int j;
    int k;

    // Allocate a system preference struct
    SystemPreference *systemPreferences = (SystemPreference *)malloc(sizeof(SystemPreference));
    memset(systemPreferences, 0, sizeof(SystemPreference));
    // External IO pins to have default delay
    for (k = 0; k < TRIG_COUNT; k++) {
        systemPreferences->triggerDelay[k] = TRIG_DEFAULT_DELAY;
        systemPreferences->triggerPadding[k] = TRIG_DEFAULT_PADDING;
    }
    systemPreferences->triggerDelay[TRIG_PORT_SYNC] = 0;
    systemPreferences->triggerPadding[TRIG_PORT_SYNC] = 0;
    systemPreferences->triggerPadding[TRIG_PORT_TX] = 0;
    systemPreferences->triggerPadding[TRIG_PORT_RX] = 0;
    systemPreferences->fs = 50000000;
    systemPreferences->prf = 5000;
    systemPreferences->coresForPulseCompression = 6;
    systemPreferences->coresForProductGenerator = 4;
    systemPreferences->noise[0][0] = 1.0f;
    systemPreferences->noise[1][0] = 1.0f;
    systemPreferences->calibrationZ[0][0] = -50.0f;
    systemPreferences->calibrationZ[1][0] = -50.0f;
    systemPreferences->latitude = 35.181251;
    systemPreferences->longitude = -97.436752;
	systemPreferences->FPGAFrequencyMHz = 200.0;
	systemPreferences->ddcDecimation = 2;
	systemPreferences->intermediateFrequencyMHz = 250.0;
	systemPreferences->useDigitalUpConverter = true;
	sprintf(systemPreferences->defaultWaveform, "s01");
	j = sprintf(systemPreferences->defaultPedestalMode, "vol");
	for (k = 0; k < 11; k++) {
		j += sprintf(systemPreferences->defaultPedestalMode + j, "p %d 20 180/", k * 2);
	}
	// Erase the last '/'
	systemPreferences->defaultPedestalMode[j] = '\0';

	// Override with command line input arguments
    processInput(systemPreferences, argc, argv);

    // Logging parameters
    RKSetProgramName("trxd");
    RKSetWantScreenOutput(true);
    RKSetUseDailyLog(true);
    if (strlen(systemPreferences->dataPath)) {
        RKSetRootFolder(systemPreferences->dataPath);
    }
    RKLog("Version %s\n", TRXD_VERSION);

    // Build an initialization description
    RKRadarDesc desc;
    memset(&desc, 0, sizeof(RKRadarDesc));
    desc.initFlags = RKInitFlagAllocEverything;
    desc.pulseCapacity = (uint32_t)ceilf((float)systemPreferences->gateCount * sizeof(RKFloat) / RKSIMDAlignSize) * RKSIMDAlignSize / sizeof(RKFloat);
    desc.pulseToRayRatio = 10;
    desc.pulseBufferDepth = 10000;
    desc.rayBufferDepth = 3600;
    desc.latitude = systemPreferences->latitude;
    desc.longitude = systemPreferences->longitude;
    desc.radarHeight = 2.5f;
    desc.wavelength = systemPreferences->wavelength;
    strcpy(desc.name, systemPreferences->name);
    strcpy(desc.filePrefix, systemPreferences->filePrefix);
    strcpy(desc.dataPath, systemPreferences->dataPath);
    myRadar = RKInitWithDesc(desc);

    if (myRadar == NULL) {
        RKLog("Error. Could not allocate radar.\n");
        exit(EXIT_FAILURE);
    }

    RKAddConfig(myRadar,
                RKConfigKeyPRF, systemPreferences->prf,
                RKConfigKeyNoise, systemPreferences->noise[0][0], systemPreferences->noise[1][0],
                RKConfigKeyZCal, systemPreferences->calibrationZ[0][0], systemPreferences->calibrationZ[1][0],
                RKConfigKeyDCal, systemPreferences->calibrationD[0],
                RKConfigKeyPCal, systemPreferences->calibrationP[0] * M_PI / 180.0f,
                RKConfigKeySNRThreshold, systemPreferences->SNRThreshold,
                RKConfigKeyNull);

    RKSetVerbose(myRadar, systemPreferences->verbose);
    k = 0;
    while (systemPreferences->controls[k].label[0] != 0) {
        RKAddControl(myRadar, systemPreferences->controls[k].label, systemPreferences->controls[k].command);
        k++;
    }

    // Catch Ctrl-C and exit gracefully
    signal(SIGINT, handleSignals);
    signal(SIGQUIT, handleSignals);

    // Set any parameters here:
    RKSetProcessingCoreCounts(myRadar, systemPreferences->coresForPulseCompression, systemPreferences->coresForProductGenerator);
    if (!systemPreferences->recordRawData) {
        RKDataRecorderSetDoNotWrite(myRadar->dataRecorder, true);
    }
    if (systemPreferences->doNotWrite) {
        RKSetDoNotWrite(myRadar, true);
        RKDataRecorderSetDoNotWrite(myRadar->dataRecorder, true);
    }

    RKSweepEngineSetHandleFilesScript(myRadar->sweepEngine, "scripts/handlefiles.sh", true);

    RKLog("Radar started.\n");
    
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
    RKLog("Pedestal input = '%s'", systemPreferences->pedzyHost);
    RKSetPedestal(myRadar,
                  (void *)systemPreferences->pedzyHost,
                  RKPedestalPedzyInit,
                  RKPedestalPedzyExec,
                  RKPedestalPedzyFree);

    if (!strlen(systemPreferences->tweetaHost)) {
        strcpy(systemPreferences->tweetaHost, "localhost");
    }
    RKLog("Health relay input = '%s'", systemPreferences->tweetaHost);
    RKSetHealthRelay(myRadar,
                     (void *)systemPreferences->tweetaHost,
                     RKHealthRelayTweetaInit,
                     RKHealthRelayTweetaExec,
                     RKHealthRelayTweetaFree);

    RKGoLive(myRadar);

    RKCommandCenter *center = RKCommandCenterInit();
    RKCommandCenterSetVerbose(center, systemPreferences->verbose);
    RKCommandCenterAddRadar(center, myRadar);
    RKCommandCenterStart(center);

    // Wait until all connections are established
    while (myRadar->healthRelay == NULL || myRadar->pedestal == NULL) {
        RKLog("Waiting for tweeta and pedzy ...\n");
        usleep(10000);
    }

	pthread_t tid;

	if (systemPreferences->useCPITWT) {
		pthread_create(&tid, NULL, &monitorTWT, systemPreferences);
	}

    RKWaitWhileActive(myRadar);

	if (systemPreferences->useCPITWT) {
		pthread_join(tid, NULL);
	}

    RKCommandCenterRemoveRadar(center, myRadar);
    RKCommandCenterStop(center);
    RKCommandCenterFree(center);

    RKFree(myRadar);

    free(systemPreferences);

    // done
    return EXIT_SUCCESS;
}

