#ifndef trxd_h
#define trxd_h

#include <ptk_osdep.h>                             // OS depedency. This should be included first

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <math.h>

#include <RadarKit.h>

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *userInput);
int pentekTransceiverExec(RKTransceiver transceiver);
int pentekTransceiverFree(RKTransceiver transceiver);

#endif
