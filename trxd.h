#ifndef trxd_h
#define trxd_h

#include <ptk_osdep.h>                             // OS depedency. This should be included first

#include <RadarKit.h>

RKTransceiver pentekTransceiverInit(RKRadar *, void *);
int pentekTransceiverExec(RKTransceiver, const char *, char *);
int pentekTransceiverFree(RKTransceiver);

#endif
