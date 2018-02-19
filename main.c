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
					k += snprintf(string + k, RKNameLength - k, " %.7f", ((double *)parameter)[i]);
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

void processInput(SystemPreferences *systemPreferences, int argc, const char **argv) {
    int k;
    double values[4];
    char keyword[RKNameLength];
    int verb = systemPreferences->verbose;

    // Read in preference configuration
    RKPreference *userPreference = RKPreferenceInit();
    RKPreferenceObject *object;

    processStringInput(userPreference, verb, "Name",          systemPreferences->desc.name);
    processStringInput(userPreference, verb, "FilePrefix",    systemPreferences->desc.filePrefix);
    processStringInput(userPreference, verb, "DataPath",      systemPreferences->desc.dataPath);
    processStringInput(userPreference, verb, "PedzyHost",     systemPreferences->pedzyHost);
    processStringInput(userPreference, verb, "TweetaHost",    systemPreferences->tweetaHost);
	processStringInput(userPreference, verb, "MomentMethod",  systemPreferences->momentMethod);

	processParameterInput(userPreference, verb, "PulseToRayRatio",          &systemPreferences->desc.pulseToRayRatio,       ParameterTypeUInt,   1);
    processParameterInput(userPreference, verb, "Latitude",                 &systemPreferences->desc.latitude,              ParameterTypeDouble, 1);
    processParameterInput(userPreference, verb, "Longitude",                &systemPreferences->desc.longitude,             ParameterTypeDouble, 1);
    processParameterInput(userPreference, verb, "Heading",                  &systemPreferences->desc.heading,               ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "Wavelength",               &systemPreferences->desc.wavelength,            ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "PulseSmoothFactor",        &systemPreferences->desc.pulseSmoothFactor,     ParameterTypeUInt,   1);
    processParameterInput(userPreference, verb, "PulseTicsPerSecond",       &systemPreferences->desc.pulseTicsPerSecond,    ParameterTypeUInt,   1);
    processParameterInput(userPreference, verb, "PositionSmoothFactor",     &systemPreferences->desc.positionSmoothFactor,  ParameterTypeUInt,   1);
    processParameterInput(userPreference, verb, "PositionTicsPerSecond",    &systemPreferences->desc.positionTicsPerSecond, ParameterTypeUInt,   1);
    processParameterInput(userPreference, verb, "PositionLatency",          &systemPreferences->desc.positionLatency,       ParameterTypeDouble, 1);
    processParameterInput(userPreference, verb, "IFtoRFPowerOffsetdB",      &systemPreferences->IFtoRFPowerOffsetdB,        ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "Noise", values, ParameterTypeFloat, 2);
    systemPreferences->noise[0][0] = values[0];
    systemPreferences->noise[1][0] = values[1];
    processParameterInput(userPreference, verb, "CalibrationZ", values, ParameterTypeDouble, 2);
    systemPreferences->calibrationZ[0][0] = values[0];
    systemPreferences->calibrationZ[1][0] = values[1];
    processParameterInput(userPreference, verb, "CalibrationD",             systemPreferences->calibrationD,                ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "CalibrationP",             systemPreferences->calibrationP,                ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "SNRThreshold",             &systemPreferences->SNRThreshold,               ParameterTypeFloat,  1);

	k = 0;
	sprintf(keyword, "WaveformZCal");
	while ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
		sscanf(object->valueString, "%s %f %f", systemPreferences->waveformCal[k].name, &systemPreferences->waveformCal[k].zcal[0], &systemPreferences->waveformCal[k].zcal[1]);
		if (verb) {
			RKLog(">Preference.WaveformZCal %s %.2f %.2f\n", systemPreferences->waveformCal[k].name, systemPreferences->waveformCal[k].zcal[0], systemPreferences->waveformCal[k].zcal[1]);
		}
		k++;
	}

    processParameterInput(userPreference, verb, "UseDigitalUpConverter",    &systemPreferences->useDigitalUpConverter,      ParameterTypeBool,   1);
    processParameterInput(userPreference, verb, "IntermediateFrequencyMHz", &systemPreferences->intermediateFrequencyMHz,   ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "MaximumDutyCycle",         &systemPreferences->maximumDutyCycle,           ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "UseLEDButton",             &systemPreferences->useLEDButton,               ParameterTypeBool,   1);
    processParameterInput(userPreference, verb, "UseCPITWT",                &systemPreferences->useCPITWT,                  ParameterTypeBool,   1);
    processParameterInput(userPreference, verb, "UseXLNPowerSupply",        &systemPreferences->useXLNPowerSupply,          ParameterTypeBool,   1);
    processParameterInput(userPreference, verb, "FPGAFrequencyMHz",         &systemPreferences->FPGAFrequencyMHz,           ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "LoopbackOffsetNs",         &systemPreferences->loopbackOffsetNs,           ParameterTypeFloat,  1);
    processParameterInput(userPreference, verb, "DDCDecimation",            &systemPreferences->ddcDecimation,              ParameterTypeUInt,   1);
    processParameterInput(userPreference, verb, "TriggerDelayRX",           &systemPreferences->triggerDelay[TRIG_PORT_RX], ParameterTypeUInt,   1);
    processParameterInput(userPreference, verb, "TriggerDelayTX",           &systemPreferences->triggerDelay[TRIG_PORT_TX], ParameterTypeUInt,   1);
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerDelay%d", k);
        processParameterInput(userPreference, verb, keyword, &systemPreferences->triggerDelay[k], ParameterTypeUInt, 1);
    }
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerPadding%d", k);
        processParameterInput(userPreference, verb, keyword, &systemPreferences->triggerPadding[k], ParameterTypeUInt, 1);
    }
    processParameterInput(userPreference, verb, "TriggerRXSwitchMask",  &systemPreferences->triggerRXSwitchMask, ParameterTypeUInt, 1);
    processParameterInput(userPreference, verb, "TriggerHPASwitchMask", &systemPreferences->triggerHPASwitchMask, ParameterTypeUInt, 1);
    processParameterInput(userPreference, verb, "TriggerLNASwitchMask", &systemPreferences->triggerLNASwitchMask, ParameterTypeUInt, 1);
    processStringInput(userPreference, verb, "DefaultWaveform",      systemPreferences->defaultWaveform);
    processStringInput(userPreference, verb, "DefaultPedestalMode",  systemPreferences->defaultPedestalMode);

    k = 0;
    sprintf(keyword, "Shortcut");
    while ((object = RKPreferenceFindKeyword(userPreference, keyword)) != NULL) {
        RKParseQuotedStrings(object->valueString, systemPreferences->controls[k].label, systemPreferences->controls[k].command, NULL);
        k++;
    }

    RKPreferenceFree(userPreference);

    // A structure unit that encapsulates command line user->doubleValues
    static struct option long_options[] = {
        {"alarm"                 , no_argument      , NULL, 'A'}, // ASCII 65 - 90 : A - Z
        {"clock"                 , no_argument      , NULL, 'C'},
        {"debug-demo"            , no_argument      , NULL, 'D'},
        {"fs"                    , required_argument, NULL, 'F'},
        {"hp-system"             , no_argument      , NULL, 'H'},
        {"lean-system"           , no_argument      , NULL, 'L'},
        {"medium-system"         , no_argument      , NULL, 'M'},
        {"test-pulse-compression", optional_argument, NULL, 'P'},
        {"test-simd"             , optional_argument, NULL, 'S'},
        {"timing-check"          , no_argument      , NULL, 'T'},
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
                systemPreferences->desc.initFlags |= RKInitFlagShowClockOffset;
                break;
            case 'D':
                systemPreferences->fs = 5000000;
                systemPreferences->prf = 6;
                systemPreferences->coresForPulseCompression = 2;
                systemPreferences->coresForProductGenerator = 2;
                systemPreferences->desc.pulseToRayRatio = 1;
                break;
            case 'b':
            case 'F':
                systemPreferences->fs = atof(optarg);
                break;
            case 'H':
                systemPreferences->fs = 50000000;
                systemPreferences->prf = 5000;
                systemPreferences->coresForPulseCompression = 10;
                systemPreferences->coresForProductGenerator = 4;
                systemPreferences->desc.pulseToRayRatio = 10;
                break;
            case 'L':
                systemPreferences->fs = 5000000;
                systemPreferences->prf = 2000;
                systemPreferences->coresForPulseCompression = 2;
                systemPreferences->coresForProductGenerator = 2;
                systemPreferences->gateCount = 8000;
                systemPreferences->desc.pulseToRayRatio = 4;
                break;
            case 'M':
                systemPreferences->fs = 25000000;
                systemPreferences->prf = 5000;
                systemPreferences->coresForPulseCompression = 6;
                systemPreferences->coresForProductGenerator = 4;
                systemPreferences->desc.pulseToRayRatio = 4;
                break;
            case 'S':
                // SIMD Tests
                k = RKTestSIMDFlagNull;
                if (optarg) {
                    if (atoi(optarg) > 1) {
                        k |= RKTestSIMDFlagPerformanceTestAll;
                    } else {
                        systemPreferences->verbose = MAX(1, systemPreferences->verbose);
                    }
                }
                if (systemPreferences->verbose) {
                    k |= RKTestSIMDFlagShowNumbers;
                }
                RKTestSIMD(k);
                exit(EXIT_SUCCESS);
                break;
            case 'T':
                systemPreferences->desc.initFlags |= RKInitFlagShowClockOffset;
                break;
            case 'U':
                RKTestParseCommaDelimitedValues();
                exit(EXIT_SUCCESS);
                break;
            case 'X':
                systemPreferences->verbose = 1;
                processInput(systemPreferences, argc, argv);
                free(systemPreferences);
                exit(EXIT_SUCCESS);
                break;
            case 'V':
                printf("%s\n", TRXD_VERSION);
                exit(EXIT_SUCCESS);
                break;
            case 'c':
                sscanf(optarg, "%d,%d", &systemPreferences->coresForPulseCompression, &systemPreferences->coresForProductGenerator);
                break;
            case 'f':
                systemPreferences->prf = (int)atof(optarg);
                break;
            case 'g':
                systemPreferences->gateCount = (int)atof(optarg);
                break;
            case 'h':
                showHelp();
                exit(EXIT_SUCCESS);
                break;
            case 'i':
                systemPreferences->useInternalClock = true;
                break;
            case 'l':
                systemPreferences->useLoopback = true;
                break;
            case 'm':
                // Modulo-math test
                RKTestModuloMath();
                exit(EXIT_SUCCESS);
                break;
            case 'p':
                strncpy(systemPreferences->pedzyHost, optarg, sizeof(systemPreferences->pedzyHost));
                break;
            case 'q':
                systemPreferences->verbose = MAX(systemPreferences->verbose - 1, 0);
                break;
            case 'r':
                systemPreferences->recordRawData = true;
                break;
            case 't':
                strncpy(systemPreferences->tweetaHost, optarg, sizeof(systemPreferences->tweetaHost));
                break;
            case 'v':
                systemPreferences->verbose++;
                break;
            case 'w':
                systemPreferences->doNotWrite = true;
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
    if (systemPreferences->gateCount == 0 && systemPreferences->fs > 0) {
        systemPreferences->gateCount = 30000;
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

//
//  M A I N
//
int main(int argc, const char **argv) {

    int j;
    int k;

    // Logging parameters
    RKSetProgramName("trxd");
    RKSetWantScreenOutput(true);

    // Allocate a system preference struct
    SystemPreferences *systemPreferences = (SystemPreferences *)malloc(sizeof(SystemPreferences));
    memset(systemPreferences, 0, sizeof(SystemPreferences));

    // Set some initial values that aren't 0 or False
    systemPreferences->desc.initFlags = RKInitFlagAllocEverything;
    systemPreferences->desc.pulseToRayRatio = 10;
    systemPreferences->desc.pulseBufferDepth = 10000;
    systemPreferences->desc.rayBufferDepth = 3600;
    systemPreferences->desc.latitude = 35.181251;
    systemPreferences->desc.longitude = -97.436752;
    systemPreferences->desc.radarHeight = 2.5f;
    systemPreferences->desc.wavelength = 0.03f;
    systemPreferences->fs = 50000000;
    systemPreferences->prf = 5000;
    systemPreferences->coresForPulseCompression = 6;
    systemPreferences->coresForProductGenerator = 4;
    systemPreferences->noise[0][0] = 1.0f;
    systemPreferences->noise[1][0] = 1.0f;
    systemPreferences->calibrationZ[0][0] = -50.0f;
    systemPreferences->calibrationZ[1][0] = -50.0f;
    systemPreferences->useDigitalUpConverter = true;
    systemPreferences->intermediateFrequencyMHz = 250.0f;
    systemPreferences->maximumDutyCycle = 0.01;
    systemPreferences->FPGAFrequencyMHz = 200.0f;
    systemPreferences->ddcDecimation = 4;
    systemPreferences->loopbackOffsetNs = 90.0f;
    // Trigger Ports; external IO pins to have default delay
    systemPreferences->triggerDelay[TRIG_PORT_RX] = TRIG_DEFAULT_DELAY;
    for (k = 0; k < 8; k++) {
        systemPreferences->triggerDelay[k] = TRIG_DEFAULT_DELAY;
        systemPreferences->triggerPadding[k] = TRIG_DEFAULT_PADDING;
    }
    systemPreferences->triggerDelay[TRIG_PORT_TX] = TRIG_DEFAULT_DELAY;
    systemPreferences->triggerDelay[TRIG_PORT_RX] = TRIG_DEFAULT_DELAY;
    sprintf(systemPreferences->defaultWaveform, "s01");
    j = sprintf(systemPreferences->defaultPedestalMode, "vol");
    for (k = 0; k < 11; k++) {
        j += sprintf(systemPreferences->defaultPedestalMode + j, "p %d 20 180/", k * 2);
    }
    // Erase the last '/'
    systemPreferences->defaultPedestalMode[j] = '\0';

    // Override with command line input arguments
    processInput(systemPreferences, argc, argv);
    
    // Set the root folder for raw data, moment, health log, etc.
    RKSetUseDailyLog(true);
    RKSetRootFolder(systemPreferences->desc.dataPath);
    printf("\n");
    RKLog("Version %s\n", TRXD_VERSION);

    // Do certain condition check to ensure successful operations
    if (systemPreferences->FPGAFrequencyMHz / systemPreferences->ddcDecimation > 80.0f) {
        RKLog("Error. Effective fs = %.2f MHz > 50.0 MHz.\n", systemPreferences->FPGAFrequencyMHz / systemPreferences->ddcDecimation);
        free(systemPreferences);
        return EXIT_FAILURE;
    }

    // Adjust RX trigger delay when we are in loopback mode
    if (systemPreferences->useLoopback) {
        systemPreferences->triggerDelay[TRIG_PORT_RX] -= (unsigned int)((float)systemPreferences->FPGAFrequencyMHz * systemPreferences->loopbackOffsetNs * 1.0e-3f);
        if (systemPreferences->verbose) {
            RKLog("RX Trigger adjusted by -%.2f ns to %d for loopback mode.\n", systemPreferences->loopbackOffsetNs, systemPreferences->triggerDelay[TRIG_PORT_RX]);
        }
    }

    // Condition / derive some other variables in RadarDesc
    systemPreferences->desc.pulseCapacity = (uint32_t)ceilf((float)systemPreferences->gateCount * sizeof(RKFloat) / RKSIMDAlignSize) * RKSIMDAlignSize / sizeof(RKFloat);

    // Initialize a radar
    myRadar = RKInitWithDesc(systemPreferences->desc);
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

    if (!strcasecmp(systemPreferences->momentMethod, "MultiLag")) {
        int lagChoice = atoi(systemPreferences->momentMethod + 8);
        RKSetMomentProcessorToMultiLag(myRadar, lagChoice);
        if (systemPreferences->verbose) {
            RKLog("Moment Processor = Multilag %d\n", lagChoice);
        }
    } else {
        RKSetMomentProcessorToPulsePairHop(myRadar);
        if (systemPreferences->verbose) {
            RKLog("Moment Processor = Pulse Pair for Frequency Hopping\n");
        }
    }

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

    k = RKGoLive(myRadar);
    if (k != RKResultSuccess) {
        RKFree(myRadar);
        return EXIT_FAILURE;
    }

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

