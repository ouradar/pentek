//
//  trxd_pref.c
//
//  Created by Boon Leng Cheong on 5/31/18.
//
//

#include "trxd_pref.h"

#pragma mark - Static Functions

static void setSystemLevel(SystemPreferences *systemPreferences, const int level) {
    switch (level) {
        case 0:
            // Debug: 5 MHz
            systemPreferences->FPGAFrequencyMHz = 160.0f;
            systemPreferences->ddcDecimation = 32;
            systemPreferences->rangeGateCapacity = 60;
            systemPreferences->coresForPulseCompression = 2;
            systemPreferences->coresForPulseRingFilter = 2;
            systemPreferences->coresForMomentProcessor = 2;
            systemPreferences->desc.pulseBufferDepth = 20;
            systemPreferences->desc.rayBufferDepth = 20;
            systemPreferences->desc.pulseToRayRatio = 2;
            systemPreferences->defaultPRF = 10;
            break;
        case 1:
            // Minimum: 5-MHz
            systemPreferences->FPGAFrequencyMHz = 160.0f;
            systemPreferences->ddcDecimation = 32;
            systemPreferences->rangeGateCapacity = 4000;
            systemPreferences->coresForPulseCompression = 2;
            systemPreferences->coresForPulseRingFilter = 2;
            systemPreferences->coresForMomentProcessor = 2;
            systemPreferences->desc.pulseToRayRatio = 2;
            systemPreferences->defaultPRF = 2000;
            break;
        case 2:
            // Low: 10-MHz
            systemPreferences->FPGAFrequencyMHz = 160.0f;
            systemPreferences->ddcDecimation = 16;
            systemPreferences->rangeGateCapacity = 10000;
            systemPreferences->coresForPulseCompression = 2;
            systemPreferences->coresForPulseRingFilter = 2;
            systemPreferences->coresForMomentProcessor = 2;
            systemPreferences->desc.pulseToRayRatio = 4;
            systemPreferences->defaultPRF = 2000;
            break;
        case 3:
            // Intermediate: 20-MHz
            systemPreferences->FPGAFrequencyMHz = 160.0f;
            systemPreferences->ddcDecimation = 8;
            systemPreferences->rangeGateCapacity = 20000;
            systemPreferences->coresForPulseCompression = 4;
            systemPreferences->coresForPulseRingFilter = 2;
            systemPreferences->coresForMomentProcessor = 2;
            systemPreferences->desc.pulseToRayRatio = 8;
            systemPreferences->defaultPRF = 2000;
            break;
        case 4:
            // High: 50-MHz
            systemPreferences->FPGAFrequencyMHz = 200.0f;
            systemPreferences->ddcDecimation = 4;
            systemPreferences->rangeGateCapacity = 50000;
            systemPreferences->coresForPulseCompression = 6;
            systemPreferences->coresForPulseRingFilter = 2;
            systemPreferences->coresForMomentProcessor = 4;
            systemPreferences->desc.pulseToRayRatio = 16;
            systemPreferences->defaultPRF = 5000;
            break;
        case 5:
            // Full: 100-MHz
            systemPreferences->FPGAFrequencyMHz = 200.0f;
            systemPreferences->ddcDecimation = 2;
            systemPreferences->rangeGateCapacity = 100000;
            systemPreferences->coresForPulseCompression = 12;
            systemPreferences->coresForPulseRingFilter = 3;
            systemPreferences->coresForMomentProcessor = 4;
            systemPreferences->desc.pulseToRayRatio = 32;
            systemPreferences->defaultPRF = 5000;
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
    systemPreferences->desc.initFlags = RKInitFlagAllocStartEverythingQuiet;
    systemPreferences->desc.pulseBufferDepth = 10000;
    systemPreferences->desc.rayBufferDepth = 3600;
    systemPreferences->desc.latitude = 35.181251;
    systemPreferences->desc.longitude = -97.436752;
    systemPreferences->desc.radarHeight = 2.5f;
    systemPreferences->desc.wavelength = 0.03f;
    systemPreferences->desc.pulseToRayRatio = 8;
    systemPreferences->coresForPulseCompression = 6;
    systemPreferences->coresForMomentProcessor = 4;
    systemPreferences->rangeGateCapacity = 16000;
    systemPreferences->defaultPRF = 2000;
    systemPreferences->useLEDButton = (unsigned int)-1;
    systemPreferences->noise[0] = 0.1f;
    systemPreferences->noise[1] = 0.1f;
    systemPreferences->systemZCal[0] = -50.0f;
    systemPreferences->systemZCal[1] = -50.0f;
    systemPreferences->SNRThreshold = 0.0;
    systemPreferences->SQIThreshold = 0.2;
    systemPreferences->useDigitalUpConverter = true;
    systemPreferences->intermediateFrequencyMHz = 250.0f;
    systemPreferences->maximumDutyCycle = 0.01;
    systemPreferences->maximumPulsewidth = 10.0e-6;
    systemPreferences->FPGAFrequencyMHz = 160.0f;
    systemPreferences->ddcDecimation = 32;
    systemPreferences->loopbackOffsetNs = 90.0f;
    systemPreferences->recorderDataLimitGB = 1024;
    // Trigger Ports; external IO pins to have default delay
    for (k = 0; k < 8; k++) {
        systemPreferences->triggerDelay[k] = 0;
        systemPreferences->triggerPadding[k] = 0;
    }
    systemPreferences->triggerDelay[TRIG_PORT_TX] = TRIG_DEFAULT_DELAY;
    systemPreferences->triggerDelay[TRIG_PORT_RX] = TRIG_DEFAULT_DELAY;
    sprintf(systemPreferences->defaultWaveform, "s01");
    sprintf(systemPreferences->owmTemplateDir, "templates");
    systemPreferences->useOWM = true;
    // k = sprintf(systemPreferences->defaultPedestalMode, "vol");
    // for (k = 0; k < 11; k++) {
    //     k += sprintf(systemPreferences->defaultPedestalMode + k, "p %d 20 180/", k * 2);
    // }
    // // Erase the last '/'
    // systemPreferences->defaultPedestalMode[k] = '\0';
    sprintf(systemPreferences->defaultPedestalMode, "pp 2,4,6,8,10,12 40 18");

    return systemPreferences;
}

void systemPreferencesFree(SystemPreferences *systemPreferences) {
    free(systemPreferences);
}

void updateSystemPreferencesFromControlFile(SystemPreferences *systemPreferences) {
    int j, k, s;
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
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Name",                       systemPreferences->desc.name,                    RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "FilePrefix",                 systemPreferences->desc.filePrefix,              RKParameterTypeString, RKMaximumPrefixLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DataPath",                   systemPreferences->desc.dataPath,                RKParameterTypeString, RKMaximumPathLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PedzyHost",                  systemPreferences->pedzyHost,                    RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TweetaHost",                 systemPreferences->tweetaHost,                   RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "RadarHubHost",               systemPreferences->radarHubHost,                 RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "MomentMethod",               systemPreferences->momentMethod,                 RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "RingFilter",                 systemPreferences->ringFilter,                   RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "RingFilterGateCount",       &systemPreferences->ringFilterGateCount,          RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TransitionGateCount",       &systemPreferences->transitionGateCount,          RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PulseToRayRatio",           &systemPreferences->desc.pulseToRayRatio,         RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "IgnoreGPS",                 &systemPreferences->ignoreGPS,                    RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "IgnoreHeading",             &systemPreferences->ignoreHeading,                RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Latitude",                  &systemPreferences->desc.latitude,                RKParameterTypeDouble, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Longitude",                 &systemPreferences->desc.longitude,               RKParameterTypeDouble, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Heading",                   &systemPreferences->desc.heading,                 RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Wavelength",                &systemPreferences->desc.wavelength,              RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PulseToRayRatio",           &systemPreferences->desc.pulseToRayRatio,         RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PulseSmoothFactor",         &systemPreferences->desc.pulseSmoothFactor,       RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PulseTicsPerSecond",        &systemPreferences->desc.pulseTicsPerSecond,      RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PositionSmoothFactor",      &systemPreferences->desc.positionSmoothFactor,    RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PositionTicsPerSecond",     &systemPreferences->desc.positionTicsPerSecond,   RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "PositionLatency",           &systemPreferences->desc.positionLatency,         RKParameterTypeDouble, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "IFtoRFPowerOffsetdBm",      &systemPreferences->IFtoRFPowerOffsetdBm,         RKParameterTypeFloat,  2);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "ExpectedTXPowerdBm",        &systemPreferences->expectedTXPowerdBm,           RKParameterTypeFloat,  2);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "Noise",                      systemPreferences->noise,                        RKParameterTypeFloat,  2);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SystemZCal",                 systemPreferences->systemZCal,                   RKParameterTypeFloat,  2);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SystemDCal",                &systemPreferences->systemDCal,                   RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SystemPCal",                &systemPreferences->systemPCal,                   RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SNRThreshold",              &systemPreferences->SNRThreshold,                 RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "SQIThreshold",              &systemPreferences->SQIThreshold,                 RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseDigitalUpConverter",     &systemPreferences->useDigitalUpConverter,        RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "IntermediateFrequencyMHz",  &systemPreferences->intermediateFrequencyMHz,     RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "MaximumDutyCycle",          &systemPreferences->maximumDutyCycle,             RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "MaximumPulsewidth",         &systemPreferences->maximumPulsewidth,            RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseCPITWT",                 &systemPreferences->useCPITWT,                    RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseXLNPowerSupply",         &systemPreferences->useXLNPowerSupply,            RKParameterTypeBool,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "FPGAFrequencyMHz",          &systemPreferences->FPGAFrequencyMHz,             RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "LoopbackOffsetNs",          &systemPreferences->loopbackOffsetNs,             RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "RecorderDataLimitGB",       &systemPreferences->recorderDataLimitGB,          RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "RecorderRawDataLimitGB",    &systemPreferences->recorderRawDataLimitGB,       RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "RecorderMomentDataLimitGB", &systemPreferences->recorderMomentDataLimitGB,    RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "RecorderHealthDataLimitGB", &systemPreferences->recorderHealthDataLimitGB,    RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DDCDecimation",             &systemPreferences->ddcDecimation,                RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "RangeGateCapacity",         &systemPreferences->rangeGateCapacity,            RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DefaultPRF",                &systemPreferences->defaultPRF,                   RKParameterTypeFloat,  1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseLEDButton",              &systemPreferences->useLEDButton,                 RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "CoresForPulseCompression",  &systemPreferences->coresForPulseCompression,     RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "CoresForProductGenerator",  &systemPreferences->coresForMomentProcessor,      RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerDelayRX",            &systemPreferences->triggerDelay[TRIG_PORT_RX],   RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerDelayTX",            &systemPreferences->triggerDelay[TRIG_PORT_TX],   RKParameterTypeUInt,   1);
    // Convert PhiDP calibration into radians as RadarKit prefers it
    systemPreferences->systemPCal *= M_PI / 180.0f;
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerDelay%d", k);
        RKPreferenceGetValueOfKeyword(filePreferences, verb, keyword, &systemPreferences->triggerDelay[k], RKParameterTypeUInt, 1);
    }
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerPadding%d", k);
        RKPreferenceGetValueOfKeyword(filePreferences, verb, keyword, &systemPreferences->triggerPadding[k], RKParameterTypeUInt, 1);
    }
    for (k = 0; k < 8; k++) {
        sprintf(keyword, "TriggerInverse%d", k);
        RKPreferenceGetValueOfKeyword(filePreferences, verb, keyword, &systemPreferences->triggerInverse[k], RKParameterTypeBool, 1);
    }
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerRXSwitchMask",       &systemPreferences->triggerRXSwitchMask,          RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerHPASwitchMask",      &systemPreferences->triggerHPASwitchMask,         RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "TriggerLNASwitchMask",      &systemPreferences->triggerLNASwitchMask,         RKParameterTypeUInt,   1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DefaultWaveform",            systemPreferences->defaultWaveform,              RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "DefaultPedestalMode",        systemPreferences->defaultPedestalMode,          RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "ShellScriptAtEndOfSweep",    systemPreferences->shellScriptAtEndOfSweep,      RKParameterTypeString, RKNameLength);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "ShellScriptProducesZip",    &systemPreferences->shellScriptProducesZip,       RKParameterTypeBool, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "ShellScriptProducesTgz",    &systemPreferences->shellScriptProducesTgz,       RKParameterTypeBool, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "ShellScriptProducesTxz",    &systemPreferences->shellScriptProducesTxz,       RKParameterTypeBool, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "ShellScriptProducesTarXz",  &systemPreferences->shellScriptProducesTarXz,     RKParameterTypeBool, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "ShellScriptRemovesNCFiles", &systemPreferences->shellScriptRemovesNCFiles,    RKParameterTypeBool, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UsePPC",                    &systemPreferences->usePPC,                       RKParameterTypeBool, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "UseOWM",                    &systemPreferences->useOWM,                       RKParameterTypeBool, 1);
    RKPreferenceGetValueOfKeyword(filePreferences, verb, "OWMTemplateDir",             systemPreferences->owmTemplateDir,               RKParameterTypeString, RKNameLength);

    // Consolidate the shell script properties
    systemPreferences->shellScriptProperties = RKScriptPropertyNull;
    if (systemPreferences->shellScriptProducesZip) {
        systemPreferences->shellScriptProperties |= RKScriptPropertyProduceZip;
    }
    if (systemPreferences->shellScriptProducesTgz) {
        systemPreferences->shellScriptProperties |= RKScriptPropertyProduceTgz;
    }
    if (systemPreferences->shellScriptProducesTxz) {
        systemPreferences->shellScriptProperties |= RKScriptPropertyProduceTxz;
    }
    if (systemPreferences->shellScriptProducesTarXz) {
        systemPreferences->shellScriptProperties |= RKScriptPropertyProduceTarXz;
    }
    if (systemPreferences->shellScriptRemovesNCFiles) {
        systemPreferences->shellScriptProperties |= RKScriptPropertyRemoveNCFiles;
    }

    // User devices
    k = 0;
    memset(systemPreferences->userDevices, 0, RKHealthNodeCount * sizeof(RKNameLength));
    do {
        s = RKPreferenceGetValueOfKeyword(filePreferences, verb, "UserDevice", systemPreferences->userDevices[k++], RKParameterTypeString, RKNameLength);
    } while (s == RKResultSuccess);

    // Shortcuts
    k = 0;
    while ((object = RKPreferenceFindKeyword(filePreferences, "Shortcut")) != NULL && k < RKMaximumControlCount) {
        RKControlFromPreferenceObject(&systemPreferences->controls[k], object);
        if (verb) {
            RKLog(">Control '%s' '%s'\n", systemPreferences->controls[k].label, systemPreferences->controls[k].command);
        }
        k++;
    }
    while (k < RKMaximumControlCount) {
        memset(systemPreferences->controls[k].label, 0, RKNameLength);
        memset(systemPreferences->controls[k].command, 0, RKMaximumCommandLength);
        k++;
    }

    // Waveform calibrations
    k = 0;
    while ((object = RKPreferenceFindKeyword(filePreferences, "WaveformCal")) != NULL && k < RKMaximumWaveformCalibrationCount) {
        RWaveformCalibrationFromPreferenceObject(&systemPreferences->calibrations[k], object);
        if (verb) {
            s = snprintf(string, RKNameLength, "WaveformCal '%s' (%d)", systemPreferences->calibrations[k].name, systemPreferences->calibrations[k].count);
            for (j = 0; j < MIN(RKMaximumFilterCount, systemPreferences->calibrations[k].count); j++) {
                s += snprintf(string + s, RKNameLength - s, "   %d:(%.2f %.2f %.2f %.2f)", j,
                              systemPreferences->calibrations[k].ZCal[j][0],
                              systemPreferences->calibrations[k].ZCal[j][1],
                              systemPreferences->calibrations[k].DCal[j],
                              systemPreferences->calibrations[k].PCal[j]);
            }
            RKLog(">%s\n", string);
        }
        // Convert PhiDP calibration into radians as RadarKit prefers it
        for (j = 0; j < MIN(RKMaximumFilterCount, systemPreferences->calibrations[k].count); j++) {
            systemPreferences->calibrations[k].PCal[j] *= M_PI / 180.0f;
        }
        k++;
    }

    RKPreferenceFree(filePreferences);
}

void updateSystemPreferencesFromCommandLine(SystemPreferences *systemPreferences, int argc, const char **argv, const bool firstPassOnly) {
    int k;
    char *c;

    // A structure unit that encapsulates command line user->doubleValues
    static struct option long_options[] = {
        {"alarm"                 , no_argument      , NULL, 'A'}, // ASCII 65 - 90 : A - Z
        {"clock"                 , no_argument      , NULL, 'C'},
        {"fs"                    , required_argument, NULL, 'F'},
        {"timing-check"          , no_argument      , NULL, 'T'},
        {"engine-verbose"        , required_argument, NULL, 'V'},
        {"show-preferences"      , no_argument      , NULL, 'X'},
        {"bandwidth"             , required_argument, NULL, 'b'}, // ASCII 97 - 122 : a - z
        {"core"                  , required_argument, NULL, 'c'},
        {"prf"                   , required_argument, NULL, 'f'},
        {"gate"                  , required_argument, NULL, 'g'},
        {"help"                  , no_argument      , NULL, 'h'},
        {"internal-clock"        , no_argument      , NULL, 'i'},
        {"loopback"              , no_argument      , NULL, 'l'},
        {"pedzy-host"            , required_argument, NULL, 'p'},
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
            case 'T':
                systemPreferences->desc.initFlags |= RKInitFlagShowClockOffset;
                break;
            case 'V':
                c = optarg;
                do {
                    systemPreferences->engineVerbose[(int)*c]++;
                } while (*++c != '\0');
                break;
            case 'X':
                systemPreferences->verbose = 2;
                updateSystemPreferencesFromControlFile(systemPreferences);
                free(systemPreferences);
                exit(EXIT_SUCCESS);
                break;
            case 'c':
                sscanf(optarg, "%d,%d,%d",
                       &systemPreferences->coresForPulseCompression,
                       &systemPreferences->coresForMomentProcessor,
                       &systemPreferences->coresForPulseRingFilter);
                break;
            case 'f':
                systemPreferences->defaultPRF = atof(optarg);
                break;
            case 'g':
                systemPreferences->rangeGateCapacity = (int)atof(optarg);
                break;
            case 'h':
                systemPreferences->showHelp = true;
                break;
            case 'i':
                systemPreferences->useInternalClock = true;
                break;
            case 'l':
                systemPreferences->useLoopback = true;
                break;
            case 'p':
                strncpy(systemPreferences->pedzyHost, optarg, sizeof(systemPreferences->pedzyHost));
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
            case 'u':
                printf("%s\n", TRXD_VERSION);
                exit(EXIT_SUCCESS);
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
    if (systemPreferences->rangeGateCapacity == 0) {
        systemPreferences->rangeGateCapacity = 8000;
    }

    return;
}
