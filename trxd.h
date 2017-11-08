#ifndef trxd_h
#define trxd_h

#include <ptk_osdep.h>                             // OS depedency. This should be included first
#include <RadarKit.h>
#include "trxd_fn.h"

#define ORANGE  "ff9900"
#define GREEN   "00ff00"

// User parameters in a struct
typedef struct system_preference {
    char           name[RKNameLength];
    char           filePrefix[RKNameLength];
    char           dataPath[RKNameLength];
    float          wavelength;
    double         latitude;
    double         longitude;
    float          heading;
    char           pedzyHost[RKNameLength];
    char           tweetaHost[RKNameLength];
    float          noise[2][RKMaxFilterCount];
    float          calibrationZ[2][RKMaxFilterCount];
    float          calibrationD[RKMaxFilterCount];
    float          calibrationP[RKMaxFilterCount];
    float          SNRThreshold;
    float          IFtoRFPowerOffsetdB;
    float          maximumDutyCycle;
    bool           useLEDButton;
    bool           useCPITWT;
    bool           useXLNPowerSupply;
    bool           useDigitalUpConverter;
    float          intermediateFrequencyMHz;
    float          FPGAFrequencyMHz;
	unsigned int   ddcDecimation;
    unsigned int   triggerDelayRX;
    unsigned int   triggerDelay[TRIG_COUNT];
    unsigned int   triggerPadding[TRIG_COUNT];
    char           defaultWaveform[RKNameLength];
    char           defaultPedestalMode[RKNameLength];
    RKControl      controls[64];
    int            coresForPulseCompression;
    int            coresForProductGenerator;
    int            prf;
    int            fs;
    int            gateCount;
    int            verbose;
    bool           doNotWrite;
    bool           useLoopback;
    bool           useInternalClock;
    bool           recordRawData;
} SystemPreference;

RKTransceiver pentekTransceiverInit(RKRadar *, void *);
int pentekTransceiverExec(RKTransceiver, const char *, char *);
int pentekTransceiverFree(RKTransceiver);

#endif
