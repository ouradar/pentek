/* This is the main script
 *
 * Should have no pentek API calls here.
 *
 */
#include <RadarKit.h>

#include "trxd.h"

// include some outside functions, their corresponding headers are included here as well
#include "trxd_fn.c"
#include "trxd_trig.c"

RKTransceiver pentekTransceiverInit(RKRadar *radar, void *input) {
    MODULE_RESRC *MOD = NULL;

    // ---------------------------------------------- alloc + init -----------------------------------------------
    if (moduleAlloc(&MOD)) {
        RKLog("Error. Unbable to allocate transceiver.\n");
        exit(EXIT_FAILURE);
    }

    // Override other parameters here
    //MOD->verb = 3;
    MOD->radar = radar;

    double prt = 0.0002;
    float fs = 50.0e6;
    
    int capacity = RKGetPulseCapacity(radar);
    int gateCount = capacity;

    // Parse out input parameters
    if (input) {
        RKLog("%s Input = %s\n", MOD->name, (char *)input);
        char *sb = (char *)input, *se = NULL, *sv = NULL;
        while (*sb == ' ') {
            sb++;
        }
        while ((se = strchr(sb, ' ')) != NULL) {
            sv = se + 1;
            switch (*sb) {
                case 'f':
                    prt = 1.0 / (double)atof(sv);
                    if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
                        RKLog(">prf = %s Hz", RKIntegerToCommaStyleString((long)(1.0f / prt)));
                    }
                    break;
                case 'F':
                    fs = atof(sv);
                    if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
                        RKLog(">fs = %s Hz", RKIntegerToCommaStyleString((long)fs));
                    }
                    break;
                case 'g':
                    gateCount = atoi(sv);
                    if (gateCount > capacity) {
                        RKLog("Warning. gateCount %s is clamped to the capacity %s",
                              RKIntegerToCommaStyleString(gateCount), RKIntegerToCommaStyleString(capacity));
                        gateCount = capacity;
                    }
                    if (radar->desc.initFlags & RKInitFlagVeryVeryVerbose) {
                        RKLog(">gateCount = %s", RKIntegerToCommaStyleString((long)gateCount));
                    }
                    break;
            }
            sb = strchr(sv, ' ');
            if (sb == NULL) {
                break;
            } else {
                while (*sb == ' ') {
                    sb++;
                }
            }
        }
    }

    // Change other values of MOD from default
    //MOD->verb = 3;

    // Initialize the hardware module
    if (moduleInit(MOD)) {
        exit(EXIT_FAILURE);
    }

    // Wait for clocks to lock
    DWORD status;
    if ( !MOD->useInternalClock )
    {
        RKLog( "%s Waiting for REF clock to lock ...", MOD->name );
        int s = 0;
        do
        {
            P716x_REG_READ( MOD->p716xRegs.clockControlStatus, status );
            usleep( 10000 );
            if (++s % 100 == 0) {
                RKLog( ">%s sleep %.2f  %x", MOD->name, s * 1.0f, status );
            }
        } while ( ( status & P716x_CLK_CTRL_STAT_CDC_CLKA_LOCK_LOCKED ) == 0 ||
                 ( status & P716x_CLK_CTRL_STAT_CDC_CLKB_LOCK_LOCKED ) == 0 );
        RKLog( "%s Clocks locked.  status = %x", MOD->name, status );
    }

    // -------------------------------------------------- body ---------------------------------------------------


    setPRT(MOD, prt);

    MOD->trig->port[TRIG_PORT_SYNC].delay = 0;
    MOD->trig->port[TRIG_PORT_TX].delay = 800;
    MOD->trig->port[TRIG_PORT_RX].delay = 1120;
    for (int j = 0; j < 8; j++) {
        MOD->trig->port[j].delay = 1026;
    }

    trigModuleUpdate(MOD->trig);

    rxInit(MOD);

    startModule(MOD);

    return (RKTransceiver *)MOD;
}

int pentekTransceiverExec(RKTransceiver transceiver, const char *input, char *response) {
    if (transceiver == NULL) {
        RKLog("Transceiver has not been initialized.\n");
        return -1;
    }
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    if (MOD->verb > 1) {
        RKLog("%s received '%s'", MOD->name, input);
    }
    int k;
    uint32_t u32;
    uint32_t key;
    uint32_t value;

    if ((MOD->state & ModuleStateTransceiverReady) != ModuleStateTransceiverReady) {
        RKLog("%s Not ready yet.\n", MOD->name);
        return -1;
    }

    if (!strcmp(input, "disconnect")) {

        stopModule(MOD);
        RKLog("%s stopped.\n", MOD->name);
        
    } else if (!strcmp(input, "stat")) {

    } else if (input[0] == 't') {
        switch (input[1]) {
            case 'r':
                k = sscanf(input + 2, "%d", &u32);
                if (k == 1) {
                    sprintf(response, "ACK. RX delay -> %d", u32);
                    MOD->trig->port[TRIG_PORT_RX].delay = u32;
                    trigModuleUpdate(MOD->trig);
                } else {
                    sprintf(response, "NAK. Need an integer paramter");
                }
                break;

            case 't':
                k = sscanf(input + 2, "%d %d", &key, &value);
                if (k == 2) {
                    sprintf(response, "ACK. Trig[%d] delay -> %d",key, value);
                    RKLog("%s %s", MOD->name, response);
                    MOD->trig->port[key].delay = value;
                    trigModuleUpdate(MOD->trig);
                }
                break;

            case 'w':
                k = sscanf(input + 2, "%d %d", &key, &value);
                if (k == 2) {
                    sprintf(response, "ACK. Trig[%d] delay -> %d",key, value);
                    RKLog("%s %s", MOD->name, response);
                    MOD->trig->port[key].width = value;
                    trigModuleUpdate(MOD->trig);
                }
                break;

            case 'y':
                trigModuleStart(MOD->trig);
                break;

            case 'z':
                trigModuleStop(MOD->trig);
                break;

            default:
                sprintf(response, "NAK. Unsupported command.");
                break;
        }
        RKLog("%s %s", MOD->name, response);
    }
    return 0;
}

int pentekTransceiverFree(RKTransceiver transceiver) {
    MODULE_RESRC *MOD = (MODULE_RESRC *)transceiver;
    return exitHandler(MOD);
}

/**************************************************************************/
