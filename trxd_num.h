//
//  trxd_num.h
//
//  Created by Boonleng Cheong on 12/2/15.
//
// 6.1.2  - 8/3/2025
//        - Using RadarKit 6.1.2
//
// 4.1    - 6/12/2023
//        - Incorporated RadarKit 5.4
//        - Incorporated PPC 2.3.2
//
// 4.0    - 6/1/2023
//        - Incorporated RadarKit 5.1
//        - Incorporated PPC 2.2
//
// 3.3    - 5/7/2023
//        - Incorporated RadarKit 4.3
//
// 3.2    - 5/4/2023
//        - Incorporated RadarKit 4.2
//
// 3.1    - 4/15/2023
//        - Incorporated RadarKit 4.1
//
// 3.0    - 4/1/2023
//        - Incorporated RadarKit 4
//
// 2.2    - 6/28/2022
//        - Incoporated RadarKit 3
//
// 2.1    - 12/25/2021
//        - Minor updates on waveform file format
//        - Improved handling of alternate transmission
//        - Improved handling of short waveforms
//
// 2.0.1  - 6/20/2022
//        - Incorporated RadarKit 3.0
//
// 2.0    - 5/6/2021
//        - Incorporated Progressive Pulse Compressive (PPC)
//        - Adopted RadarKit 2.5.1
//        - New waveform file format
//        - New I/Q data file format, build no 6
//
// 1.5    - 5/20/2021
//        - Adopted RadarKit 2.5
//
// 1.4.11 - 8/31/2019
//        - Adopted RadarKit 2.3.1
//        - PX-10k system to operate at 25-MHz at raw pulse level
//        - PX-10k system to operate at 90-m gate spacing at ray level
//        - Increased maximum pulsewidth of PX-10k to 97-us
//        - Added a script to monitor NAS for PX-10k
//        - Added ArchivedFileExtension for file manager cleanup
//        - Added IgnoreGPS along with IgnoreHeading
//        - Added SQI threshold for censoring
//        - Added PRT rounding and setPRTByCount()
//
// 1.4.10 - 7/1/2019
//        - Adopted RadarKit 2.2
//
// 1.4.9 - 4/30/2019
//       - Added MaximumPulsewidth to preference
//       - Added RecorderDataLimitGB to preference
//       - Added core-count option for ring filter engine
//       - Mitigated some odd behavior of long waveforms, e.g., s999
//       - Added log entries for failed waveform change
//
// 1.4.8 - 4/20/2019
//       - Updated XMC 12v thresholds to be +/- 10%, 15% and 20%.
//       - Bug fixes
//
// 1.4.7 - 4/4/2019
//       - Adopted RadarKit 2.1.3
//
// 1.4.6 - 11/30/2018
//       - Bug fixes
//
// 1.4.5 - 10/29/2018
//       - Inversion flags of triggers
//       - Adopted RadarKit 2.0.3
//       - Moment method can be changed on the fly using dm[0-4]
//
// 1.4.4 - 10/01/2018
//       - Adopted RadarKit 2.0.2
//
// 1.4.3 - 8/31/2018
//       - Incorporated RadarKit 2.0.1
//       - Hard coded 12v XMC voltage thresholds
//
// 1.4.2 - 7/27/2018
//       - Updated for ReadyFlow 4.3
//       - Updated for RadarKit 2.0
//       - Removed bandwidth override
//       - Interrupt group size changed to 1/4 buffer depth
//
// 1.4.1 - 7/11/2018
//       - PhiDP in radians
//
// 1.4   - 7/10/2018
//       - Incoporated ring filter from RadarKit 2.0b
//
// 1.3.4 - 5/30/2018
//       - Handling preference file using RadarKit
//       - Values of Shortcut and WaveforCal are updated when pref.conf is changed
//
// 1.3.3 - 1/20/2018
//       - Fixed a bug that latitude & longitude were not ingested properly
//
// 1.3.2 - 1/9/2018
//       - Preference update on the fly with command 'c'
//       - Pulse and position clock parameters
//       - Example configuration file updated
//
// 1.3.1 - New clock tracking from RadarKit
//
// 1.3   - Coordinated TX triggers to include HPA, LNA and RX
//       - Incorporated LFM waveforms generation using qBBNN convention
//       - Incorporated RadarKit LFM digital conversion for match filter
//       - Incorporated system preferences into MOD structure
//       - Improved noise measurements
//       - General bug fixes
//
// 1.2   - Added support for PX-1000
//       - Warn when no 10-MHz clock is present
//       - User changeable FPGA board frequency
//       - User changeable intermediate freqeuncy
//       - User selectable use of DUC
//
// 1.1.7 - Incorporated RadarKit 1.2.1
//       - Demultiplexing I/Q through multiple filters
//       - Along with many general bug fixes
//
// 1.1.6 - Incorporated RadarKit 1.1.2
//       - Relayed communication for remote operations
//       - Currently, display and control streams
//
// 1.1.5 - Resolved the crash that happens ~24 hrs
//       - First 80-hour burn-in test
//
// 1.1.4 - RX burst to restart module
//       - Mutual exclusive access in adcDmaIntHandler()
//       - Command line option -r for raw data recording
//
// 1.1.3 - Heading correction in RadarKit 1.1.1 updated
//       - File removal in health engine corrected
//
// 1.1.2 - Multiple interrupt grouping
//
// 1.1.1 - I/Q recording is off by default
//
// 1.1 - Incoportated RadarKit 1.1
//     - I/Q recording
//     - Health recording
//     - File cleanup
//
// 1.0 - Minimum working
//

#ifndef trxd_num_h
#define trxd_num_h

#ifdef BETA_BRANCH
#define TRXD_BRANCH "b"
#else
#define TRXD_BRANCH ""
#endif

#define TRXD_VERSION                "6.1.2" TRXD_BRANCH

#define TRXD_REF_CLK_FREQ           10.0e6         // This can only be 10.0 MHz or 5.0 MHz for 7x621
#define TRXD_MAX_TX_SAMPLES      20000             // 20k samples = 100 us   (200 Msps). Multiple of 8 (pg 483)
#define TRXD_MAX_RX_SAMPLES      60000             // 100k samples = 1000 us (100 Msps)

#define NUM_RX                       2
#define NUM_RX_DMA_BUFS            256             // Maximum of 256 (256 data + 256 metadata)
#define NUM_TX_DMA_BUFS             32             // Maximum of 512

#define INTR_GROUP                  64             // Receive interrupt grouping.

#endif
