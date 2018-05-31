#include <RadarKit.h>

#include "trxd.c"
#include <getopt.h>

#define PREFERENCE_FILE             "pref.conf"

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

static void showHelp() {
    printf("Radar Digital Transceiver\n\n"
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
           "  -h (--help)\n"
           "         Shows this help text.\n"
           "\n"
           "  -p (--pedzy-host)\n"
           "         Sets the host of pedzy pedestal controller.\n"
           "\n"
           "  -t (--tweeta-host)\n"
           "         Sets the host of tweeta health relay.\n"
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

static void setSystemLevel(SystemPreferences *systemPreferences, const int level) {
    switch (level) {
        case 0:
            // Debug
            systemPreferences->fs = 5000000;
            systemPreferences->gateCount = 60;
            systemPreferences->coresForPulseCompression = 2;
            systemPreferences->coresForProductGenerator = 2;
            systemPreferences->desc.pulseBufferDepth = 20;
            systemPreferences->desc.rayBufferDepth = 20;
            systemPreferences->desc.pulseToRayRatio = 2;
            systemPreferences->prf = 10;
            break;
        case 1:
            // Minimum: 5-MHz
            systemPreferences->fs = 5000000;
            systemPreferences->gateCount = 4000;
            systemPreferences->coresForPulseCompression = 2;
            systemPreferences->coresForProductGenerator = 2;
            systemPreferences->desc.pulseToRayRatio = 2;
            break;
        case 2:
            // Low: 10-MHz
            systemPreferences->fs = 10000000;
            systemPreferences->gateCount = 10000;
            systemPreferences->coresForPulseCompression = 2;
            systemPreferences->coresForProductGenerator = 2;
            systemPreferences->desc.pulseToRayRatio = 4;
            break;
        case 3:
            // Intermediate: 20-MHz
            systemPreferences->fs = 20000000;
            systemPreferences->gateCount = 20000;
            systemPreferences->coresForPulseCompression = 4;
            systemPreferences->coresForProductGenerator = 2;
            systemPreferences->desc.pulseToRayRatio = 8;
            break;
        case 4:
            // High: 50-MHz
            systemPreferences->fs = 50000000;
            systemPreferences->gateCount = 50000;
            systemPreferences->coresForPulseCompression = 4;
            systemPreferences->coresForProductGenerator = 4;
            systemPreferences->desc.pulseToRayRatio = 16;
            break;
        case 5:
            // Full: 100-MHz
            systemPreferences->fs = 100000000;
            systemPreferences->gateCount = 100000;
            systemPreferences->coresForPulseCompression = 8;
            systemPreferences->coresForProductGenerator = 4;
            systemPreferences->desc.pulseToRayRatio = 32;
            break;
        case 6:
            // Secret: 200-MHz
            systemPreferences->fs = 200000000;
            systemPreferences->gateCount = 200000;
            systemPreferences->coresForPulseCompression = 10;
            systemPreferences->coresForProductGenerator = 4;
            systemPreferences->desc.pulseToRayRatio = 64;
            break;
        default:
            // Default
            RKLog("Error. There is no level %d.\n", level);
            exit(EXIT_FAILURE);
            break;
    }
}

#pragma mark - System Preferences

SystemPreferences *systemPreferencesInit(void) {
    int k;

    SystemPreferences *systemPreferences = (SystemPreferences *)malloc(sizeof(SystemPreferences));
    if (systemPreferences == NULL) {
        RKLog("Error. Unable to allocate system preferences.\n");
        return NULL;
    }
    memset(systemPreferences, 0, sizeof(SystemPreferences));

    // Set some initial values that aren't 0 or False
    systemPreferences->desc.initFlags = RKInitFlagAllocEverythingQuiet;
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
    systemPreferences->noise[0] = 0.1f;
    systemPreferences->noise[1] = 0.1f;
    systemPreferences->systemZCal[0] = -50.0f;
    systemPreferences->systemZCal[1] = -50.0f;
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
    k = sprintf(systemPreferences->defaultPedestalMode, "vol");
    for (k = 0; k < 11; k++) {
        k += sprintf(systemPreferences->defaultPedestalMode + k, "p %d 20 180/", k * 2);
    }
    // Erase the last '/'
    systemPreferences->defaultPedestalMode[k] = '\0';

    return systemPreferences;
}

void systemPreferencesFree(SystemPreferences *systemPreferences) {
    free(systemPreferences);
}

static void updateSystemPreferencesFromControlFile(SystemPreferences *systemPreferences) {
    int k, s;
    char keyword[RKNameLength];
    char string[1024];

    // Read in preference configuration
    RKPreference *filePreferences = RKPreferenceInitWithFile(PREFERENCE_FILE);
    RKPreferenceObject *object;

    // Only show the inner working if verbosity level > 1 (1 -> 0, 2+ -> 1)
    const int verb = systemPreferences->verbose > 1 ? 1 : 0;
    if (verb) {
        RKLog("Reading user preferences ...\n");
    }
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Name",                      systemPreferences->desc.name,                  RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "FilePrefix",                systemPreferences->desc.filePrefix,            RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DataPath",                  systemPreferences->desc.dataPath,              RKParameterTypeString, RKMaximumPathLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PedzyHost",                 systemPreferences->pedzyHost,                  RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TweetaHost",                systemPreferences->tweetaHost,                 RKParameterTypeString, RKNameLength);
	RKPreferenceGetValueOfKeyword(filePreferences, verb, "MomentMethod",              systemPreferences->momentMethod,               RKParameterTypeString, RKNameLength);
	RKPreferenceGetValueOfKeyword(filePreferences, verb, "PulseToRayRatio",          &systemPreferences->desc.pulseToRayRatio,       RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Latitude",                 &systemPreferences->desc.latitude,              RKParameterTypeDouble, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Longitude",                &systemPreferences->desc.longitude,             RKParameterTypeDouble, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Heading",                  &systemPreferences->desc.heading,               RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Wavelength",               &systemPreferences->desc.wavelength,            RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PulseSmoothFactor",        &systemPreferences->desc.pulseSmoothFactor,     RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PulseTicsPerSecond",       &systemPreferences->desc.pulseTicsPerSecond,    RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PositionSmoothFactor",     &systemPreferences->desc.positionSmoothFactor,  RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PositionTicsPerSecond",    &systemPreferences->desc.positionTicsPerSecond, RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PositionLatency",          &systemPreferences->desc.positionLatency,       RKParameterTypeDouble, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "IFtoRFPowerOffsetdB",      &systemPreferences->IFtoRFPowerOffsetdB,        RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Noise",                     systemPreferences->noise,                      RKParameterTypeFloat,  2);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SystemZCal",                systemPreferences->systemZCal,                 RKParameterTypeFloat,  2);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SystemDCal",               &systemPreferences->systemDCal,                 RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SystemPCal",               &systemPreferences->systemPCal,                 RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SNRThreshold",             &systemPreferences->SNRThreshold,               RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseDigitalUpConverter",    &systemPreferences->useDigitalUpConverter,      RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "IntermediateFrequencyMHz", &systemPreferences->intermediateFrequencyMHz,   RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "MaximumDutyCycle",         &systemPreferences->maximumDutyCycle,           RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseLEDButton",             &systemPreferences->useLEDButton,               RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseCPITWT",                &systemPreferences->useCPITWT,                  RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseXLNPowerSupply",        &systemPreferences->useXLNPowerSupply,          RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "FPGAFrequencyMHz",         &systemPreferences->FPGAFrequencyMHz,           RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "LoopbackOffsetNs",         &systemPreferences->loopbackOffsetNs,           RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DDCDecimation",            &systemPreferences->ddcDecimation,              RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerDelayRX",           &systemPreferences->triggerDelay[TRIG_PORT_RX], RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerDelayTX",           &systemPreferences->triggerDelay[TRIG_PORT_TX], RKParameterTypeUInt,   1);
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerDelay%d", k);
        RKPreferenceGetValueOfKeyword(filePreferences, verb, keyword, &systemPreferences->triggerDelay[k], RKParameterTypeUInt, 1);
    }
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerPadding%d", k);
        RKPreferenceGetValueOfKeyword(filePreferences, verb, keyword, &systemPreferences->triggerPadding[k], RKParameterTypeUInt, 1);
    }
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerRXSwitchMask",      &systemPreferences->triggerRXSwitchMask,        RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerHPASwitchMask",     &systemPreferences->triggerHPASwitchMask,       RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerLNASwitchMask",     &systemPreferences->triggerLNASwitchMask,       RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DefaultWaveform",           systemPreferences->defaultWaveform,            RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DefaultPedestalMode",       systemPreferences->defaultPedestalMode,        RKParameterTypeString, RKNameLength);

    // Shortcuts
    k = 0;
    while ((object = RKPreferenceFindKeyword(filePreferences, "Shortcut")) != NULL && k < RKMaximumControlCount) {
        RKControlFromPreferenceObject(&systemPreferences->controls[k], object);
        if (verb) {
            RKLog(">Control '%s' '%s'\n", systemPreferences->controls[k].label, systemPreferences->controls[k].command);
        }
        k++;
    }
    systemPreferences->controlCount = k;

    // Waveform calibrations
    k = 0;
    while ((object = RKPreferenceFindKeyword(filePreferences, "WaveformCal")) != NULL && k < RKMaximumWaveformCalibrationCount) {
        RWaveformCalibrationFromPreferenceObject(&systemPreferences->calibrations[k], object);
        if (verb) {
            s = snprintf(string, RKNameLength, "WaveformCal '%s' (%d)", systemPreferences->calibrations[k].name, systemPreferences->calibrations[k].count);
            for (int i = 0; i < MIN(RKMaxFilterCount, systemPreferences->calibrations[k].count); i++) {
                s += snprintf(string + s, RKNameLength - s, "   %d:(%.2f %.2f %.2f %.2f)", i,
                              systemPreferences->calibrations[k].ZCal[i][0],
                              systemPreferences->calibrations[k].ZCal[i][1],
                              systemPreferences->calibrations[k].DCal[i],
                              systemPreferences->calibrations[k].PCal[i]);
            }
            RKLog(">%s\n", string);
        }
        k++;
    }
    systemPreferences->calibrationCount = k;

    RKPreferenceFree(filePreferences);
}

static void updateSystemPreferencesFromCommandLine(SystemPreferences *systemPreferences, int argc, const char **argv, const bool firstPassOnly) {
    int k;
    char *c;

    // A structure unit that encapsulates command line user->doubleValues
    static struct option long_options[] = {
        {"alarm"                 , no_argument      , NULL, 'A'}, // ASCII 65 - 90 : A - Z
        {"clock"                 , no_argument      , NULL, 'C'},
        {"fs"                    , required_argument, NULL, 'F'},
        {"test-pulse-compression", optional_argument, NULL, 'P'},
        {"timing-check"          , no_argument      , NULL, 'T'},
        {"test-parse-values"     , no_argument      , NULL, 'U'},
        {"engine-verbose"        , required_argument, NULL, 'V'},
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
        {"system"                , optional_argument, NULL, 's'},
        {"tweeta-host"           , required_argument, NULL, 't'},
        {"version"               , no_argument      , NULL, 'u'},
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
    #if defined(DEBUG)
    printf("str = %s\n", str);
    #endif

    // First pass: now we go through the rest of them (all of them except doing nothing for 'v')
    int opt, long_index = 0;
    while ((opt = getopt_long(argc, (char **)argv, str, long_options, &long_index)) != -1) {
        switch (opt) {
            case 'v':
                systemPreferences->verbose++;
                break;
            default:
                break;
        }
    }

    // Going from systemPreferences->verbose to RKInitFlag
    if (systemPreferences->verbose == 1) {
        systemPreferences->desc.initFlags |= RKInitFlagVerbose;
    } else if (systemPreferences->verbose == 2) {
        systemPreferences->desc.initFlags |= RKInitFlagVeryVerbose;
    } else if (systemPreferences->verbose >= 3) {
        systemPreferences->desc.initFlags |= RKInitFlagVeryVeryVerbose;
    }

    // Early return if we are only interested in setting the verbosity flag
    if (firstPassOnly) {
        return;
    }

    // Second pass: now we go through the rest of them (all of them except doing nothing for 'v')
    optind = 1;
    long_index = 0;
    while ((opt = getopt_long(argc, (char **)argv, str, long_options, &long_index)) != -1) {
        switch (opt) {
            case 'C':
                systemPreferences->desc.initFlags |= RKInitFlagShowClockOffset;
                break;
            case 'b':
            case 'F':
                systemPreferences->fs = atof(optarg);
                break;
            case 'T':
                systemPreferences->desc.initFlags |= RKInitFlagShowClockOffset;
                break;
            case 'U':
                RKTestParseCommaDelimitedValues();
                exit(EXIT_SUCCESS);
                break;
            case 'V':
                c = optarg;
                do {
                    //printf("-> %c\n", *c);
                    systemPreferences->engineVerbose[(int)*c]++;
                } while (*++c != '\0');
                break;
            case 'X':
                systemPreferences->verbose = 1;
                updateSystemPreferencesFromControlFile(systemPreferences);
                free(systemPreferences);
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
            case 's':
                if (optarg) {
                    setSystemLevel(systemPreferences, atoi(optarg));
                } else {
                    setSystemLevel(systemPreferences, 1);
                }
                break;
            case 't':
                strncpy(systemPreferences->tweetaHost, optarg, sizeof(systemPreferences->tweetaHost));
                break;
            case 'v':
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
    for (k = 0; k < systemPreferences->controlCount; k++) {
        RKAddControl(myRadar, &systemPreferences->controls[k]);
    }
    RKConcludeControls(myRadar);

    // Always refresh waveform calibrations
    RKClearWaveformCalibrations(myRadar);
    for (k = 0; k < systemPreferences->calibrationCount; k++) {
        RKAddWaveformCalibration(myRadar, &systemPreferences->calibrations[k]);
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

