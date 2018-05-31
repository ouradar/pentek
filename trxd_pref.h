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
    float                    IFtoRFPowerOffsetdB;
    float                    noise[2];
    float                    systemZCal[2];
    float                    systemDCal;
    float                    systemPCal;
    float                    SNRThreshold;
    bool                     useDigitalUpConverter;
    float                    intermediateFrequencyMHz;
    float                    maximumDutyCycle;
    bool                     useLEDButton;
    bool                     useCPITWT;
    char                     momentMethod[RKNameLength];
    bool                     useXLNPowerSupply;
    float                    FPGAFrequencyMHz;
    float                    loopbackOffsetNs;
    unsigned int             ddcDecimation;
    unsigned int             triggerDelay[TRIG_COUNT];
    unsigned int             triggerPadding[TRIG_COUNT];
    unsigned int             triggerRXSwitchMask;
    unsigned int             triggerHPASwitchMask;
    unsigned int             triggerLNASwitchMask;
    char                     defaultWaveform[RKNameLength];
    char                     defaultPedestalMode[RKNameLength];
    RKControl                controls[RKMaximumControlCount];
    int                      controlCount;
    RKWaveformCalibration    calibrations[RKMaximumWaveformCalibrationCount];
    int                      calibrationCount;
    uint8_t                  engineVerbose[256];
    int                      coresForPulseCompression;
    int                      coresForProductGenerator;
    int                      prf;
    int                      fs;
    int                      gateCount;
    int                      verbose;
    bool                     doNotWrite;
    bool                     useLoopback;
    bool                     useInternalClock;
    bool                     recordRawData;
    bool                     showHelp;
} SystemPreferences;

SystemPreferences *systemPreferencesInit(void);
void systemPreferencesFree(SystemPreferences *);
void updateSystemPreferencesFromControlFile(SystemPreferences *);
void updateSystemPreferencesFromCommandLine(SystemPreferences *, int, const char **, const bool);

#endif
