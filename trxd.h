#ifndef trxd_h
#define trxd_h

#include <ptk_osdep.h>                             // OS depedency. This should be included first
#include <RadarKit.h>
#include <ppc.h>
#include "trxd_fn.h"

#define RED     "ff0000"
#define ORANGE  "ff9900"
#define GREEN   "00ff00"
#define BLUE    "0099ff"

#define MAX_NOISE_POW 100.0f

void updateRadarParameters(SystemPreferences *);

RKTransceiver pentekTransceiverInit(RKRadar *, void *);
int pentekTransceiverExec(RKTransceiver, const char *, char *);
int pentekTransceiverFree(RKTransceiver);

#endif
