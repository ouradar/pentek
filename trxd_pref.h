#ifndef trxd_pref_h
#define trxd_pref_h

#include <stdio.h>
#include <getopt.h>
#include <RadarKit.h>

#include "trxd_num.h"
#include "trxd_trig.h"

#define PREFERENCE_FILE             "pref.conf"

// User parameters in a struct
typedef struct system_preferences {
    RKRadarDesc              desc;
    RKName                   pedzyHost;
    RKName                   tweetaHost;
    RKName                   radarHubHost;
    RKName                   radarHubPathway;
    RKName                   userDevices[RKHealthNodeCount];
    RKName                   ringFilter;
    RKName                   momentMethod;
    RKName                   defaultWaveform;
    RKName                   owmTemplateDir;
    RKName                   defaultPedestalMode;
    RKName                   shellScriptAtEndOfSweep;
    bool                     shellScriptProducesZip;
    bool                     shellScriptProducesTgz;
    bool                     shellScriptProducesTxz;
    bool                     shellScriptProducesTarXz;
    bool                     shellScriptRemovesNCFiles;
    RKScriptProperty         shellScriptProperties;
    float                    IFtoRFPowerOffsetdBm[2];
    float                    expectedTXPowerdBm[2];
    float                    noise[2];
    float                    systemZCal[2];
    float                    systemDCal;
    float                    systemPCal;
    float                    SNRThreshold;
    float                    SQIThreshold;
    bool                     useDigitalUpConverter;
    float                    intermediateFrequencyMHz;
    float                    maximumDutyCycle;
    float                    maximumPulsewidth;
    bool                     useCPITWT;
    bool                     useXLNPowerSupply;
    float                    FPGAFrequencyMHz;
    float                    loopbackOffsetNs;
    float                    defaultPRF;
    unsigned int             useLEDButton;
    unsigned int             recorderDataLimitGB;
    unsigned int             recorderRawDataLimitGB;
    unsigned int             recorderMomentDataLimitGB;
    unsigned int             recorderHealthDataLimitGB;
    unsigned int             ddcDecimation;
    unsigned int             rangeGateCapacity;
    unsigned int             coresForPulseCompression;
    unsigned int             coresForPulseRingFilter;
    unsigned int             coresForMomentProcessor;
    unsigned int             triggerDelay[TRIG_COUNT];
    unsigned int             triggerPadding[TRIG_COUNT];
    bool                     triggerInverse[TRIG_COUNT];
    unsigned int             triggerRXSwitchMask;
    unsigned int             triggerHPASwitchMask;
    unsigned int             triggerLNASwitchMask;
    unsigned int             ringFilterGateCount;
    unsigned int             transitionGateCount;
    RKControl                controls[RKMaximumControlCount];
    RKWaveformCalibration    calibrations[RKMaximumWaveformCalibrationCount];
    uint8_t                  engineVerbose[256];
    int                      verbose;
    bool                     doNotWrite;
    bool                     useLoopback;
    bool                     useInternalClock;
    bool                     recordRawData;
    bool                     showHelp;
    bool                     ignoreGPS;
    bool                     ignoreHeading;
    bool                     usePPC;
    bool                     useOWM;
} SystemPreferences;

SystemPreferences *systemPreferencesInit(void);
void systemPreferencesFree(SystemPreferences *);
void updateSystemPreferencesFromControlFile(SystemPreferences *);
void updateSystemPreferencesFromCommandLine(SystemPreferences *, int, const char **, const bool);

#endif
