#include <RadarKit.h>

#include "trxd.c"
#include <getopt.h>

// User parameters in a struct
typedef struct user_params {
    int   coresForPulseCompression;
    int   coresForProductGenerator;
    int   prf;
    int   fs;
    int   gateCount;
    int   verbose;
    int   testPulseCompression;
    int   sleepInterval;
    bool  simulate;
    bool  doNotWrite;
    char  pedzyHost[256];
    char  tweetaHost[256];
} UserParams;

// Global variables
RKRadar *myRadar = NULL;

// Functions
void *exitAfterAWhile(void *s) {
    sleep(3);
    RKLog("Forced exit.\n");
    exit(EXIT_SUCCESS);
}

static void handleSignals(int signal) {
    if (myRadar == NULL) {
        return;
    }
    fprintf(stderr, "\n");
    RKLog("Caught a %s (%d)  radar->state = 0x%x.\n", RKSignalString(signal), signal, myRadar->state);
    RKStop(myRadar);
    pthread_t t;
    pthread_create(&t, NULL, exitAfterAWhile, NULL);
}

void showHelp() {
    printf("Radar\n\n");
}

UserParams processInput(int argc, char **argv) {
    int k;

    // A structure unit that encapsulates command line user parameters
    UserParams user;
    memset(&user, 0, sizeof(UserParams));
    user.fs = 5000000;
    user.coresForPulseCompression = 4;
    user.coresForProductGenerator = 2;

    static struct option long_options[] = {
        {"alarm"                 , no_argument      , NULL, 'A'}, // ASCII 65 - 90 : A - Z
        {"no-color"              , no_argument      , NULL, 'C'},
        {"debug-demo"            , no_argument      , NULL, 'D'},
        {"fs"                    , required_argument, NULL, 'F'},
        {"lean-system-test"      , no_argument      , NULL, 'L'},
        {"medium-system-test"    , no_argument      , NULL, 'M'},
        {"test-pulse-compression", optional_argument, NULL, 'P'},
        {"test-one-ray"          , no_argument      , NULL, 'R'},
        {"test-processor"        , no_argument      , NULL, 'Q'},
        {"test-simd"             , optional_argument, NULL, 'S'},
        {"show-types"            , no_argument      , NULL, 'T'},
        {"test-parse-values"     , no_argument      , NULL, 'V'},
        {"azimuth"               , required_argument, NULL, 'a'}, // ASCII 97 - 122 : a - z
        {"bandwidth"             , required_argument, NULL, 'b'},
        {"core"                  , required_argument, NULL, 'c'},
        {"prf"                   , required_argument, NULL, 'f'},
        {"gate"                  , required_argument, NULL, 'g'},
        {"help"                  , no_argument      , NULL, 'h'},
        {"test-mod"              , no_argument      , NULL, 'm'},
        {"pedzy-host"            , required_argument, NULL, 'p'},
        {"quiet"                 , no_argument      , NULL, 'q'},
        {"sim"                   , no_argument      , NULL, 's'},
        {"tweeta-host"           , required_argument, NULL, 't'},
        {"verbose"               , no_argument      , NULL, 'v'},
        {"do-not-write"          , no_argument      , NULL, 'w'},
        {"y"                     , no_argument      , NULL, 'y'},
        {"simulate-sleep"        , required_argument, NULL, 'z'},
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
    while ((opt = getopt_long(argc, argv, str, long_options, &long_index)) != -1) {
        switch (opt) {
            case 'C':
                RKSetWantColor(false);
                break;
            case 'D':
                user.simulate = true;
                user.fs = 5000000;
                user.prf = 6;
                user.coresForPulseCompression = 2;
                user.coresForProductGenerator = 2;
                break;
            case 'b':
            case 'F':
                user.fs = atof(optarg);
                break;
            case 'L':
                user.simulate = true;
                user.fs = 5000000;
                user.prf = 2000;
                user.coresForPulseCompression = 2;
                user.coresForProductGenerator = 2;
                break;
            case 'M':
                user.simulate = true;
                user.fs = 20000000;
                user.prf = 5000;
                user.coresForPulseCompression = 4;
                user.coresForProductGenerator = 2;
                break;
            case 'R':
                RKTestOneRay();
                exit(EXIT_SUCCESS);
                break;
            case 'S':
                // SIMD Tests
                k = RKTestSIMDFlagNull;
                if (optarg) {
                    if (atoi(optarg) > 1) {
                        k |= RKTestSIMDFlagPerformanceTestAll;
                    } else {
                        user.verbose = MAX(1, user.verbose);
                    }
                }
                if (user.verbose) {
                    k |= RKTestSIMDFlagShowNumbers;
                }
                RKTestSIMD(k);
                exit(EXIT_SUCCESS);
                break;
            case 'Q':
                RKTestProcessorSpeed();
                exit(EXIT_SUCCESS);
                break;
            case 'T':
                printf("Option T\n");
                RKShowTypeSizes();
                exit(EXIT_FAILURE);
                break;
            case 'V':
                RKTestParseCommaDelimitedValues();
                exit(EXIT_SUCCESS);
                break;
            case 'P':
                if (optarg) {
                    user.testPulseCompression = atoi(optarg);
                } else {
                    user.testPulseCompression = 1;
                }
                break;
            case 'c':
                sscanf(optarg, "%d,%d", &user.coresForPulseCompression, &user.coresForProductGenerator);
                break;
            case 'f':
                user.prf = (int)atof(optarg);
                break;
            case 'g':
                user.gateCount = (int)atof(optarg);
                break;
            case 'h':
                showHelp();
                exit(EXIT_SUCCESS);
                break;
            case 'm':
                // Modulo-math test
                RKTestModuloMath();
                exit(EXIT_SUCCESS);
                break;
            case 'p':
                strncpy(user.pedzyHost, optarg, sizeof(user.pedzyHost));
                break;
            case 'q':
                user.verbose = MAX(user.verbose - 1, 0);
                break;
            case 's':
                user.simulate = true;
                break;
            case 't':
                strncpy(user.tweetaHost, optarg, sizeof(user.tweetaHost));
                break;
            case 'v':
                user.verbose++;
                break;
            case 'w':
                user.doNotWrite = true;
                break;
            case 'y':
                RKTestCacheWrite();
                exit(EXIT_SUCCESS);
                break;
            case 'z':
                if (optarg) {
                    user.sleepInterval = atoi(optarg);
                } else {
                    user.sleepInterval = 1000;
                }
                break;
            default:
                exit(EXIT_FAILURE);
                break;
        }
    }
    if (user.prf > 0 && user.simulate == false) {
        RKLog("Warning. PRF has no effects without simulation.\n");
    }
    if (user.gateCount == 0 && user.fs > 0) {
        user.gateCount = (int)(2.0 * 60.0e3 * (float)user.fs / 3.0e8);
    }

    return user;
}



//
//  M A I N
//
int main(int argc, const char **argv) {

    RKSetProgramName("iRadar");
    RKSetWantScreenOutput(true);

    UserParams user = processInput(argc, argv);

    // Build an initialization description
    RKRadarDesc desc;
    memset(&desc, 0, sizeof(RKRadarDesc));
    desc.initFlags = RKInitFlagAllocEverything;
    desc.pulseCapacity = 1 << (int)ceilf(log2f(user.gateCount));
    if (user.fs >= 20000000) {
        desc.pulseToRayRatio = 2;
        desc.pulseBufferDepth = RKBuffer0SlotCount;
    } else {
        desc.pulseToRayRatio = 1;
        desc.pulseBufferDepth = 10000;
    }
    desc.rayBufferDepth = 1440;
    desc.latitude = 35.181251;
    desc.longitude = -97.436752;
    desc.radarHeight = 2.5f;
    myRadar = RKInitWithDesc(desc);

    if (myRadar == NULL) {
        RKLog("Error. Could not allocate radar.\n");
        exit(EXIT_FAILURE);
    }

    RKSetVerbose(myRadar, user.verbose);

    RKCommandCenter *center = RKCommandCenterInit();
    RKCommandCenterSetVerbose(center, user.verbose);
    RKCommandCenterAddRadar(center, myRadar);
    RKCommandCenterStart(center);

    // Catch Ctrl-C and exit gracefully
    signal(SIGINT, handleSignals);
    signal(SIGQUIT, handleSignals);

    // Set any parameters here:
    RKSetProcessingCoreCounts(myRadar, user.coresForPulseCompression, user.coresForProductGenerator);
    if (user.doNotWrite) {
        RKSweepEngineSetDoNotWrite(myRadar->sweepEngine, true);
    }

    RKLog("Radar started.\n");

    // -------------------------------------------- other threads ------------------------------------------------

    // Build a series of options for transceiver, only pass down the relevant parameters
    int i = 0;
    char cmd[64] = "";
    if (user.prf) {
        i += sprintf(cmd + i, " f %d", user.prf);
    }
    if (user.gateCount) {
        i += sprintf(cmd + i, " g %d", user.gateCount);
    }
    if (user.fs) {
        i += sprintf(cmd + i, " F %d", user.fs);
    }
    RKLog("Transceiver input = '%s' (%d / %s)", cmd + 1, i, RKIntegerToCommaStyleString(RKMaximumStringLength));

    RKSetTransceiver(myRadar,
                     cmd,
                     pentekTransceiverInit,
                     pentekTransceiverExec,
                     pentekTransceiverFree);

    // Build a series of options for pedestal, only pass down the relevant parameters
    if (!strlen(user.pedzyHost)) {
        strcpy(user.pedzyHost, "localhost");
    }
    RKLog("Pedestal input = '%s'", user.pedzyHost);
    RKSetPedestal(myRadar,
                  (void *)user.pedzyHost,
                  RKPedestalPedzyInit,
                  RKPedestalPedzyExec,
                  RKPedestalPedzyFree);
//
//    if (!strlen(user.tweetaHost)) {
//        strcpy(user.tweetaHost, "localhost");
//    }
//    RKLog("Health relay input = '%s'", user.tweetaHost);
//    RKSetHealthRelay(myRadar,
//                     (void *)user.tweetaHost,
//                     RKHealthRelayTweetaInit,
//                     RKHealthRelayTweetaExec,
//                     RKHealthRelayTweetaFree);

    RKGoLive(myRadar);

    RKWaitWhileActive(myRadar);

    RKCommandCenterRemoveRadar(center, myRadar);
    RKCommandCenterStop(center);
    RKCommandCenterFree(center);

    RKFree(myRadar);

    // done
    return EXIT_SUCCESS;
}

