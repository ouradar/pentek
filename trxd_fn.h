//
//  trxd_fn.h
//
//  Created by Boon Leng Cheong on 11/4/15.
//
//

#ifndef trxd_fn_h
#define trxd_fn_h

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>

#include <716x.h>                                  // 716x-family general header
#include <716xddc.h>                               // DDC header file
//#include <716xregdump.h>                           // Register dump

#include <RadarKit.h>

#include "trxd_num.h"
#include "trxd_trig.h"

#ifndef max
#define max(a, b)  ((a) > (b) ? (a) : (b))
#endif

#ifndef min
#define min(a, b)  ((a) < (b) ? (a) : (b))
#endif

#define timeval_delta(T_begin, T_end)  ((double)(T_end.tv_sec - T_begin.tv_sec) + 1.0e-6 * (double)(T_end.tv_usec - T_begin.tv_usec))

#define HIGHLIGHT_GREEN(x)     "\033[1;92m" x "\033[0m"
#define HIGHLIGHT_YELLOW(x)    "\033[1;93m" x "\033[0m"
#define HIGHLIGHT_RED(x)       "\033[1;91m" x "\033[0m"
#define UNDERLINE(x)           "\033[4m" x "\033[24m"

typedef uint32_t ModuleState;
enum ModuleState {
    ModuleStateNull,
    ModuleStateInitializing            = 1,
    ModuleStateDMAAllocated            = (1 << 1),
    ModuleStateRefClockLocked          = (1 << 2),
    ModuleStatePhaseLockLoopLocked     = (1 << 3),
    ModuleStateTriggerInitialized      = (1 << 4),
    ModuleStateReceiverInitialized     = (1 << 5),
    ModuleStateTransmitterInitialized  = (1 << 6),
    //ModuleStateTransceiverReady        = 0xFF,
    ModuleStateDataCollectorReady      = (1 << 8),
    ModuleStateBoardMonitorReady       = (1 << 9),
    ModuleStateBoardMonitorActive      = (1 << 10),
    ModuleStatePulseMonitorActive      = (1 << 11),
    ModuleStateTransceiverReady        = (ModuleStateDataCollectorReady |
                                          ModuleStateBoardMonitorReady |
                                          ModuleStateBoardMonitorActive |
                                          ModuleStatePulseMonitorActive),
    ModuleStatePulsing                 = (1 << 15),
    ModuleStateStayDeactivated         = (1 << 28),
    ModuleStateDeactivating            = (1 << 29),
    ModuleStateWantInitialization      = (1 << 30),
    ModuleStateActive                  = (1 << 31)
};

typedef struct WaveformCal {
	char    name[RKNameLength];
	RKFloat zcal[2];
} WaveformCal;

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
} SystemPreferences;

// Some notes for convenient reference:
// MODULE_RESOURCES - structure type defination; contains module ID, BAR addresses, etc., as follows:
// #define DWORD              unsigned long (32-bit)
// #define BAR_ADDR           DWORD

typedef struct MODULE_RESRC
{
    char                   name [ 64 ];
    ModuleState            state;

    // Board Parameters: Addresses
    DWORD                  moduleId;
    DWORD                  family;
    PVOID                  hDev;
    DWORD                  slot;
    BAR_ADDR               BAR0Base;
    BAR_ADDR               BAR2Base;
    BAR_ADDR               BAR4Base;
    P716x_BOARD_RESOURCE   p716xBrdResrc;
    P716x_REG_ADDR         p716xRegs;
    P716x_DDC_REG_ADDR     p716xDdcRegs;
    P716x_BFORM_REG_ADDR   p716xBFormRegs;
    P716x_GLOBAL_PARAMS    p716xGlobalParams;
    TRIG_REG_ADDR          trig;
    void                  *nextDev;

    // Board Parameters: Transmit Parameters
    P716x_DAC_CHAN_PARAMS  p716xDacParams;
    DAC5688_PARAMS         dac5688Params;
    PTK716X_DMA_HANDLE    *txDmaHandle;
    PTK716X_DMA_BUFFER     txDmaBuf [ NUM_TX_DMA_BUFS ];
    unsigned int           txBufSize;
    unsigned long          txTic;
    unsigned int           expectedTxCaptureCount;
    unsigned int           txDmaCount;

    // Board Parameters: Receive Parameters
    P716x_ADC_CHAN_PARAMS  p716xAdcParams [ NUM_RX ];
    P716x_DDC_CHAN_PARAMS  p716xDdcParams [ NUM_RX ];
    PTK716X_DMA_HANDLE    *rxDmaHandle [ NUM_RX ];
    PTK716X_DMA_BUFFER     rxDmaBuf [ NUM_RX ] [ NUM_RX_DMA_BUFS ];   // Buffers for receive sample
    PTK716X_DMA_BUFFER     mdDmaBuf [ NUM_RX ] [ NUM_RX_DMA_BUFS ];   // Buffers for meta data
    bool                   wrDmaBuf [ NUM_RX ] [ NUM_RX_DMA_BUFS ];   // Write ready flag of the DMAs
    unsigned int           ddcDecimation;
    unsigned int           rxBufSize;
    unsigned int           dmaIndices [ NUM_RX ];
    unsigned long          rxTic [ NUM_RX ] [ NUM_RX_DMA_BUFS ];
    unsigned long          rxLost [ NUM_RX ];
    unsigned long          rxOverrunCount;
    unsigned long          rxUnderrunCount;

    // Board Parameters: Health
    P716x_SYS_MON_VALUES   sysMonValues;

    // System preference
    SystemPreferences      systemPreferences;

    // User Space
    double                 fs_adc;
    double                 fs_dac;
    double                 prt_1;
    double                 prt_2;
    double                 measuredPRF;
    int                    operate;
    unsigned int           txGateCount;       // Transmit sample count in DAC clock
    unsigned int           rxTxGateCount;     // Transmit sample count after DDC (include decimation)
    unsigned int           rxGateCount;       // Receive sample count of each pulse
    unsigned int           maxRxGateCount;
    bool                   showSemaphoreTic;
    bool                   expectPulses;
    int                    exitCode;
    sem_t                  semHead;
    sem_t                  *semRx;
    unsigned int           triggerPadding [ TRIG_COUNT ];
    char                   command [ RKMaximumStringLength ];
    char                   response [ RKMaximumStringLength ];
    char                   waveform [ RKNameLength ];
    pthread_mutex_t        rxMutex [ NUM_RX ];
    int                    rxBurstCount;

    // Built-in trigCounter only goes to 65536, use another higher-order counter here to increase the bit count
    unsigned long          triggerCounterOffset;
    unsigned long          triggerCounter;
    unsigned long          sampleCounter;
    unsigned long          tic;

    pthread_t              tidInit;
    pthread_t              tidPulseMonitor;
    pthread_t              tidBoardMonitor;
    pthread_t              tidDataCollector;
    pthread_mutex_t        mutex;
    FILE                  *fid;
    RKRadar               *radar;
} MODULE_RESRC;

enum TRXD_EXIT_CODE {
    TRXD_EXIT_CODE_NO_ERROR,
	TRXD_EXIT_CODE_BOARD_NOT_SUPPORTED,
	TRXD_EXIT_CODE_FPGA_NOT_SUPPORTED,
	TRXD_EXIT_CODE_CODE_REVISION_TOO_OLD,
    TRXD_EXIT_CODE_INVALID_PREPROCESSOR,
    TRXD_EXIT_CODE_DMA_DATA_ALLOCATION,
    TRXD_EXIT_CODE_CDC_CALC,
    TRXD_EXIT_CODE_NO_CLOCKS,
    TRXD_EXIT_CODE_ERROR_OPENING_DMA_CHANNEL,
    TRXD_EXIT_CODE_ERROR_INITIALIZING_DAC,
    TRXD_EXIT_CODE_ERROR_ENABLING_INTERRUPT,
    TRXD_EXIT_CODE_SEMAPHORE_ALLOCATION,
    TRXD_EXIT_CODE_SEMAPHORE_TIMEOUT,
    TRXD_EXIT_CODE_MUTEX_ALLOCATION,
    TRXD_EXIT_CODE_BAD_CDC_PARAMS_FOR_REF_CLK,
    TRXD_EXIT_CODE_DAC0_DMA_ALLOCATION,
    TRXD_EXIT_CODE_ADC0_DMA_ALLOCATION,
    TRXD_EXIT_CODE_ADC1_DMA_ALLOCATION,
    TRXD_EXIT_CODE_ADC2_DMA_ALLOCATION,
    TRXD_EXIT_CODE_ADC3_DMA_ALLOCATION,
    TRXD_EXIT_CODE_ADC0_META_DATA_ALLOCATION,
    TRXD_EXIT_CODE_ADC1_META_DATA_ALLOCATION,
    TRXD_EXIT_CODE_ADC2_META_DATA_ALLOCATION,
    TRXD_EXIT_CODE_ADC3_META_DATA_ALLOCATION,
    TRXD_EXIT_CODE_ADC_PARAMS,
    TRXD_EXIT_CODE_DDC_PARAMS,
    TRXD_EXIT_CODE_DDC_FILTER_STAGE1,
    TRXD_EXIT_CODE_DDC_FILTER_STAGE2,
    TRXD_EXIT_CODE_DAC_SET_TOO_EARLY,
    TRXD_EXIT_CODE_TOO_MANY_WAVEFORMS,
    TRXD_EXIT_CODE_TOO_MANY_HOPS,
    TRXD_EXIT_CODE_UNKNOWN
};

// Surrogate workers
void *dataCollector ( void *input );
void *boardBusMonitor ( void *input );

// Transceiver module
int PTKHLL_DeviceInit ( MODULE_RESRC * );
int verifyModule ( MODULE_RESRC *, const int );
int moduleAlloc ( MODULE_RESRC **MOD, const int );
int moduleInit ( MODULE_RESRC *MOD );
int moduleFree ( MODULE_RESRC *moduleResrc );

int rxInit ( MODULE_RESRC *MOD );
int txInit ( MODULE_RESRC *MOD );
int upload ( MODULE_RESRC *MOD );
int txInitWithRetry ( MODULE_RESRC *MOD );

void startModule ( MODULE_RESRC *MOD );
void stopModule ( MODULE_RESRC *MOD );
void waitUntilModuleEnded ( MODULE_RESRC *MOD );

// Debugging
void regDump ( MODULE_RESRC *MOD );

// Trigger module
void setPRT ( MODULE_RESRC *MOD, const double period );
void setDualPRT ( MODULE_RESRC *MOD, const double period1, const double period2 );
void startPulsing ( MODULE_RESRC *MOD );
void stopPulsing ( MODULE_RESRC *MOD );
void disableTransmitTrigger ( MODULE_RESRC *MOD );
void enableTransmitTrigger ( MODULE_RESRC *MOD );
void toggleTransmitTrigger ( MODULE_RESRC *MOD );
void disableTransmitTriggersExceptHPA ( MODULE_RESRC *MOD );
void enableDAC ( MODULE_RESRC *MOD );
void disableDAC ( MODULE_RESRC *MOD );
bool isTransmitTriggerEnabled ( MODULE_RESRC *MOD );

// Waveforms
int loadWaveform ( MODULE_RESRC *MOD, RKWaveform *waveform );
int makeHops ( MODULE_RESRC *MOD, const double bandwidth, const double pulsewidth, const int count );
int transmitWaveform ( MODULE_RESRC *MOD, const char *name );

#endif // trxd_fn_h
