//
//  devinfo.h
//  PX-10,000
//
//  I didn't write any of these. These functions are direct copy from the show_info.c example included along with the Pentek transceiver driver.
//
//  The function static int PTKHLL_DeviceInit (MODULE_RESRC *moduleResrc) must be defined prior to this point
//
//  Created by Boon Leng Cheong on 8/17/15.
//
//

#ifndef devinfo_c
#define devinfo_c

#include "ptk_osdep.h"                 /* This should be included first */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "716x.h"                       /* 716x-family general header */

/*
#ifndef MODULE_RESRC

struct MODULE_RESRC
{
    DWORD                 moduleId;
    DWORD                 family;
    PVOID                 hDev;
    DWORD                 slot;
    BAR_ADDR              BAR0Base;
    BAR_ADDR              BAR2Base;
    BAR_ADDR              BAR4Base;
    P716x_REG_ADDR        p716xRegs;
    P716x_BOARD_RESOURCE  p716xBrdResrc;
    DWORD                 geoAddr;
    
    P716x_GLOBAL_PARAMS   p716xGlobalParams;
    P716x_DAC_CHAN_PARAMS p716xDacParams[P716x_MAX_DAC_CHANS];
    DAC5681_PARAMS        dac5681Params;
    DAC5688_PARAMS        dac5688Params;
    
    void                 *nextDev;
} MODULE_RESRC;

#endif
*/

#define PTK_MOD_TYPE_COBALT            1
#define PTK_MOD_TYPE_ONYX              2

void displayPcieLinkStatus (MODULE_RESRC *moduleResrc);
static void displayBoardInfo (MODULE_RESRC *moduleResrc);
static DWORD displayChannels (MODULE_RESRC *moduleResrc);
static void displayEEPromValues (MODULE_RESRC *moduleResrc);

/**************************************************************************
 Function: displayPcieLinkStatus
 
 Description:  Routine to output the PCIe interface link status.
 
 Inputs:       moduleResrc - pointer to module resource structure
 
 Return:       none
 **************************************************************************/
void displayPcieLinkStatus (MODULE_RESRC *moduleResrc)
{
    DWORD retVal;
    
    
    printf ("\n[%s] PCIe Link Status\n", PROGRAM_ID);
    
    /* Link Status Register, D02-D00 - Cobalt and Onyx */
    printf ("            Link Width:                ");
    retVal = P716xGetPcieLinkStatus(
                                    moduleResrc->p716xRegs.pcieLinkStatus,
                                    P716x_PCIE_LINK_STAT_INIT_LINK_WIDTH);
    switch (retVal)
    {
        case P716x_PCIE_LINK_STAT_INIT_LINK_WIDTH_UNTRAINED:
            puts ("untrained");
            break;
            
        case P716x_PCIE_LINK_STAT_INIT_LINK_WIDTH_1_LANE:
            puts ("1 lane");
            break;
            
        case P716x_PCIE_LINK_STAT_INIT_LINK_WIDTH_2_LANE:
            puts ("2 lanes");
            break;
            
        case P716x_PCIE_LINK_STAT_INIT_LINK_WIDTH_4_LANE:
            puts ("4 lanes");
            break;
            
        case P716x_PCIE_LINK_STAT_INIT_LINK_WIDTH_8_LANE:
            puts ("8 lanes");
            break;
            
        default:
            puts ("?");
            break;
    }
    
    
    /* Link Status Register, D05-D04 - Cobalt ONLY */
    if ((moduleResrc->moduleId & 0x000FFF00) != 0x71700)
    {
        printf ("            Lane Reversal Mode:        ");
        retVal = P716xGetPcieLinkStatus(
                                        moduleResrc->p716xRegs.pcieLinkStatus,
                                        P716x_PCIE_LINK_STAT_LANE_RVRSL_MODE);
        switch (retVal)
        {
            case P716x_PCIE_LINK_STAT_LANE_RVRSL_NONE:
                puts ("no reversal");
                break;
                
            case P716x_PCIE_LINK_STAT_LANE_RVRSL_1_TO_0_REVERSED:
                puts ("lanes 1:0 reversed");
                break;
                
            case P716x_PCIE_LINK_STAT_LANE_RVRSL_3_TO_0_REVERSED:
                puts ("lanes 3:0 reversed");
                break;
                
            case P716x_PCIE_LINK_STAT_LANE_RVRSL_7_TO_0_REVERSED:
                puts ("lanes 7:0 reversed");
                break;
                
            default:
                puts ("?");
                break;
        }
    }
    
    /* Link Status Register, D06 - Cobalt ONLY */
    if ((moduleResrc->moduleId & 0x000FFF00) != 0x71700)
    {
        printf ("            Link Gen2 capable:         ");
        retVal = P716xGetPcieLinkStatus(
                                        moduleResrc->p716xRegs.pcieLinkStatus,
                                        P716x_PCIE_LINK_STAT_LINK_GEN2_CAPABLE);
        if (retVal)
            puts ("true");
        else
            puts ("false");
    }
    
    /* Link Status Register, D07 - Cobalt ONLY */
    if ((moduleResrc->moduleId & 0x000FFF00) != 0x71700)
    {
        printf ("            Link Partner Gen2 capable: ");
        retVal = P716xGetPcieLinkStatus(
                                        moduleResrc->p716xRegs.pcieLinkStatus,
                                        P716x_PCIE_LINK_STAT_PARTNER_GEN2_SUPPORT);
        if (retVal)
            puts ("true");
        else
            puts ("false");
    }
    
    /* Link Status Register, D08 - Cobalt ONLY */
    if ((moduleResrc->moduleId & 0x000FFF00) != 0x71700)
    {
        printf ("            Link Upconfigure Capable:  ");
        retVal = P716xGetPcieLinkStatus(
                                        moduleResrc->p716xRegs.pcieLinkStatus,
                                        P716x_PCIE_LINK_STAT_LINK_UPCFG_CAPABLE);
        if (retVal)
            puts ("true");
        else
            puts ("false");
    }
    
    /* Link Status Register, Cobalt uses D10, Onyx uses D10 plus D25 */
    if ((moduleResrc->moduleId & 0x000FFF00) != 0x71700)
    {
        printf ("            Core Nominal Mode:         ");
        retVal = P716xGetPcieLinkStatus(
                                        moduleResrc->p716xRegs.pcieLinkStatus,
                                        P716x_PCIE_LINK_STAT_CORE_NOM_SPEED);
        if (retVal)
        {
            if ( (moduleResrc->moduleId == P71620_MODULE_ID) ||
                (moduleResrc->moduleId == P71660_MODULE_ID)    )
                puts ("Gen2 x4");
            else
                puts ("Gen2 x8");
        }
        else
            puts ("Gen1 x8");
    }
    else
    {
        printf ("            Nominal Mode:              ");
        retVal = P716xGetPcieLinkStatus(
                                        moduleResrc->p716xRegs.pcieLinkStatus,
                                        P716x_PCIE_LINK_STAT_CORE_NOM_SPEED);
        if (retVal)            /* D10 = 1 */
        {
            retVal = P716xGetPcieLinkStatus(
                                            moduleResrc->p716xRegs.pcieLinkStatus,
                                            P716x_PCIE_LINK_STAT_ONYX_NOM_SPEED);
            if (retVal)        /* D25 = 1 */
                puts ("Gen3 (8 GB/sec)");
            else               /* D25 = 0 */
                puts ("Gen2 (4 GB/sec)");
        }
        else                   /* D10 = 0 */
        {
            retVal = P716xGetPcieLinkStatus(
                                            moduleResrc->p716xRegs.pcieLinkStatus,
                                            P716x_PCIE_LINK_STAT_ONYX_NOM_SPEED);
            if (retVal)        /* D25 = 1 */
                puts ("invalid");
            else               /* D25 = 0 */
                puts ("Gen1 (2 GB/sec)");
        }
    }
    
    /* Link Status Register, Cobalt uses D11, Onyx uses D11 plus D26 */
    if ((moduleResrc->moduleId & 0x000FFF00) != 0x71700)
    {
        printf ("            Current Link Rate:         ");
        retVal = P716xGetPcieLinkStatus(
                                        moduleResrc->p716xRegs.pcieLinkStatus,
                                        P716x_PCIE_LINK_STAT_SEL_LINK_RATE);
        if (retVal)
            puts ("5.0GT/s");
        else
            puts ("2.5GT/s");
    }
    else
    {
        printf ("            Actual Rate:               ");
        retVal = P716xGetPcieLinkStatus(
                                        moduleResrc->p716xRegs.pcieLinkStatus,
                                        P716x_PCIE_LINK_STAT_SEL_LINK_RATE);
        if (retVal)            /* D11 = 1 */
        {
            retVal = P716xGetPcieLinkStatus(
                                            moduleResrc->p716xRegs.pcieLinkStatus,
                                            P716x_PCIE_LINK_STAT_ONYX_ACT_SPEED);
            if (retVal)        /* D26 = 1 */
                puts ("Gen3 (8 GB/sec)");
            else               /* D26 = 0 */
                puts ("Gen2 (4 GB/sec)");
        }
        else                   /* D11 = 0 */
        {
            retVal = P716xGetPcieLinkStatus(
                                            moduleResrc->p716xRegs.pcieLinkStatus,
                                            P716x_PCIE_LINK_STAT_ONYX_ACT_SPEED);
            if (retVal)        /* D26 = 1 */
                puts ("invalid");
            else               /* D26 = 0 */
                puts ("Gen1 (2 GB/sec)");
        }
    }
    
    /* Link Status Register, D13-D12 - Cobalt and Onyx */
    printf ("            Core Nominal Link Width:   ");
    retVal = P716xGetPcieLinkStatus(
                                    moduleResrc->p716xRegs.pcieLinkStatus,
                                    P716x_PCIE_LINK_STAT_CORE_NOM_WIDTH);
    switch (retVal)
    {
        case P716x_PCIE_LINK_STAT_CORE_NOM_WIDTH_X1:
            puts ("x1");
            break;
            
        case P716x_PCIE_LINK_STAT_CORE_NOM_WIDTH_X2:
            puts ("x2");
            break;
            
        case P716x_PCIE_LINK_STAT_CORE_NOM_WIDTH_X4:
            puts ("x4");
            break;
            
        case P716x_PCIE_LINK_STAT_CORE_NOM_WIDTH_X8:
            puts ("x8");
            break;
            
        default:
            puts ("?");
            break;
    }
    
    /* Link Status Register, D15-D14 - Cobalt and Onyx */
    printf ("            Current Link Width:        ");
    retVal = P716xGetPcieLinkStatus(
                                    moduleResrc->p716xRegs.pcieLinkStatus,
                                    P716x_PCIE_LINK_STAT_SEL_LINK_WIDTH);
    switch (retVal)
    {
        case P716x_PCIE_LINK_STAT_SEL_LINK_WIDTH_X1:
            puts ("x1");
            break;
            
        case P716x_PCIE_LINK_STAT_SEL_LINK_WIDTH_X2:
            puts ("x2");
            break;
            
        case P716x_PCIE_LINK_STAT_SEL_LINK_WIDTH_X4:
            puts ("x4");
            break;
            
        case P716x_PCIE_LINK_STAT_SEL_LINK_WIDTH_X8:
            puts ("x8");
            break;
            
        default:
            puts ("?");
            break;
    }
    
    /* Link Status Register, D18-D16 - Cobalt and Onyx */
    printf ("            Maximum Payload Size:      ");
    retVal = P716xGetPcieLinkStatus(
                                    moduleResrc->p716xRegs.pcieLinkStatus,
                                    P716x_PCIE_LINK_STAT_MAX_PAYLOAD);
    switch (retVal)
    {
        case P716x_PCIE_LINK_STAT_MAX_PAYLOAD_128_BYTES:
            puts ("128 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_PAYLOAD_256_BYTES :
            puts ("256 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_PAYLOAD_512_BYTES :
            puts ("512 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_PAYLOAD_1024_BYTES:
            puts ("1024 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_PAYLOAD_2046_BYTES:
            puts ("2046 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_PAYLOAD_4096_BYTES:
            puts ("4096 bytes");
            break;
            
        default:
            puts ("?");
            break;
    }
    
    /* Link Status Register, D22-D20 - Cobalt and Onyx */
    printf ("            Maximum Read Request Size: ");
    retVal = P716xGetPcieLinkStatus(
                                    moduleResrc->p716xRegs.pcieLinkStatus,
                                    P716x_PCIE_LINK_STAT_MAX_RD_RQST);
    switch (retVal)
    {
        case P716x_PCIE_LINK_STAT_MAX_RD_RQST_128_BYTES :
            puts ("128 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_RD_RQST_256_BYTES :
            puts ("256 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_RD_RQST_512_BYTES :
            puts ("512 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_RD_RQST_1024_BYTES:
            puts ("1024 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_RD_RQST_2046_BYTES:
            puts ("2048 bytes");
            break;
            
        case P716x_PCIE_LINK_STAT_MAX_RD_RQST_4096_BYTES:
            puts ("4096 bytes");
            break;
            
        default:
            puts ("?");
            break;
    }
    
    /* Link Status Register, D24 - Cobalt and Onyx */
    printf ("            MSI Interrupts:            ");
    retVal = P716xGetPcieLinkStatus(
                                    moduleResrc->p716xRegs.pcieLinkStatus,
                                    P716x_PCIE_LINK_STAT_MSI_ENABLED);
    if (retVal)
        puts ("disabled");
    else
        puts ("enabled");
}


/**************************************************************************
 Function: displayBoardInfo
 
 Description:  Routine to output the board information.  This information
 is obtained from the board information registers:
 Board ID register
 Daughter Board ID register
 FPGA Code Type register
 FPGA Code Revision register
 FPGA Date Code register
 The routine uses ReadyFlow inline functions to read this
 information.
 
 Inputs:       moduleResrc - pointer to module resource structure
 
 Return:       none
 **************************************************************************/
static void displayBoardInfo (MODULE_RESRC *moduleResrc)
{
    DWORD temp;
    DWORD month;
    DWORD day;
    DWORD year;
    
    
    /* display board ID  */
    printf ("\n[%s] Board Information\n", PROGRAM_ID);
    
    temp = P716xGetModuleId(moduleResrc->p716xRegs.boardId);
    printf ("            Board ID:                  %x\n", temp);
    
    /* display FPGA type, from Daughter Board ID register */
    temp = P716xGetDaughterBoardFPGAType( \
                                         moduleResrc->p716xRegs.daughterBoardId);
    if (moduleResrc->family == PTK_MOD_TYPE_ONYX)
    {
        printf ("            FPGA Type:                 ");
        switch (temp)
        {
            case P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_VX330T:
                puts ("VX330T");
                break;
                
            case P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_VX485T:
                puts ("VX485T");
                break;
                
            case P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_VX690T:
                puts ("VX690T");
                break;
                
            default:
                puts ("INVALID");
                break;
        }
    }
    else                       /* COBALT or other module */
    {
        printf ("            FPGA Type:                 ");
        switch (temp)
        {
            case P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_LX130T:
                puts ("LX130T");
                break;
                
            case P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_LX240T:
                puts ("LX240T");
                break;
                
            case P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_LX365T:
                puts ("LX365T");
                break;
                
            case P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_SX315T:
                puts ("SX315T");
                break;
                
            case P716x_DAUGHTER_BOARD_ID_FPGA_TYPE_SX475T:
                puts ("SX475T");
                break;
                
            default:
                puts ("INVALID");
                break;
        }
    }
    
    /* display front panel I/O type, from Daughter Board ID register */
    temp = P716xGetDaughterBoardFPIOType( \
                                         moduleResrc->p716xRegs.daughterBoardId);
    printf ("            Front Panel:               ");
    printf ("Type %d\n", (temp >> 8));
    
    
    /* display memory type, from Daughter Board ID register  */
    temp = P716xGetDaughterBoardMemoryType( \
                                           moduleResrc->p716xRegs.daughterBoardId,
                                           P716x_MEM_BANK_AB);
    printf ("            Channel A/B Memory Type:   ");
    switch (temp)
    {
        case P716x_DAUGHTER_BOARD_ID_MEM_AB_TYPE_QDR_16MB:
            puts ("16MB QDR");
            break;
            
        case P716x_DAUGHTER_BOARD_ID_MEM_AB_TYPE_DDR_512MB:
            puts ("512MB DDR");
            break;
            
        case P716x_DAUGHTER_BOARD_ID_MEM_AB_TYPE_DDR_1GB:
            puts ("1GB DDR");
            break;
            
        case P716x_DAUGHTER_BOARD_ID_MEM_AB_TYPE_NONE:
            puts ("none");
            break;
    }
    
    temp = P716xGetDaughterBoardMemoryType( \
                                           moduleResrc->p716xRegs.daughterBoardId,
                                           P716x_MEM_BANK_CD);
    printf ("            Channel C/D Memory Type:   ");
    switch (temp)
    {
        case P716x_DAUGHTER_BOARD_ID_MEM_CD_TYPE_QDR_16MB:
            puts ("16MB QDR");
            break;
            
        case P716x_DAUGHTER_BOARD_ID_MEM_CD_TYPE_DDR_512MB:
            puts ("512MB DDR");
            break;
            
        case P716x_DAUGHTER_BOARD_ID_MEM_CD_TYPE_DDR_1GB:
            puts ("1GB DDR");
            break;
            
        case P716x_DAUGHTER_BOARD_ID_MEM_CD_TYPE_NONE:
            puts ("none");
            break;
    }
    
    /* display FPGA type, from Code Type register */
    temp = P716xGetFPGACodeTypeCodeType( \
                                        moduleResrc->p716xRegs.FPGACodeType);
    printf ("            FPGA Code Type:            ");
    switch (temp)
    {
        case P716x_FPGA_CODE_TYPE_FPGA_CODE_TYPE_STD:
            puts ("standard");
            break;
            
        case P716x_FPGA_CODE_TYPE_FPGA_CODE_TYPE_WBDDC:
            puts ("wideband DDC");
            break;
            
        case P716x_FPGA_CODE_TYPE_FPGA_CODE_TYPE_NBDDC:
            puts ("narrow band DDC");
            break;
            
        default:
            puts ("INVALID");
            break;
    }
    
    /* display FPGA code ID, from Code Type register */
    temp = P716xGetFPGACodeTypeFPGAModuleId( \
                                            moduleResrc->p716xRegs.FPGACodeType);
    printf ("            FPGA Code ID:              %x\n", temp);
    
    /* display FPGA code example (memory), from Code Type register */
    temp = P716xGetFPGACodeTypeExample( \
                                       moduleResrc->p716xRegs.FPGACodeType);
    printf ("            FPGA Code Example:         ");
    switch (temp)
    {
        case P716x_FPGA_CODE_TYPE_FPGA_CODE_EXPL_UNAVAILABLE:
        case P716x_FPGA_CODE_TYPE_FPGA_CODE_EXPL_NO_MEM:
            puts ("no memory");
            break;
            
        case P716x_FPGA_CODE_TYPE_FPGA_CODE_EXPL_QDR_MEM:
            puts ("QDR memory");
            break;
            
        case P716x_FPGA_CODE_TYPE_FPGA_CODE_EXPL_DDR_MEM:
            puts ("DDR memory");
            break;
            
        case P716x_FPGA_CODE_TYPE_FPGA_CODE_EXPL_MIXED_MEM:
            puts ("Mixed QDR/DDR memory");
            break;
            
        default:
            puts ("INVALID");
            break;
    }
    
    /* display FPGA type memory, from Code Type register */
    temp = P716xGetFPGACodeTypeMemCode(
                                       moduleResrc->p716xRegs.FPGACodeType,
                                       P716x_MEM_BANK_AB);
    printf ("            Memory A/B Code Type:      ");
    switch (temp)
    {
        case P716x_FPGA_CODE_TYPE_MEM_AB_CODE_QDR:
            puts ("QDR");
            break;
            
        case P716x_FPGA_CODE_TYPE_MEM_AB_CODE_DDR:
            puts ("DDR");
            break;
            
        case P716x_FPGA_CODE_TYPE_MEM_AB_CODE_NONE:
            puts ("none");
            break;
            
        default:
            puts ("INVALID");
            break;
    }
    
    temp = P716xGetFPGACodeTypeMemCode( \
                                       moduleResrc->p716xRegs.FPGACodeType,
                                       P716x_MEM_BANK_CD);
    printf ("            Memory C/D Code Type:      ");
    switch (temp)
    {
        case P716x_FPGA_CODE_TYPE_MEM_CD_CODE_QDR:
            puts ("QDR");
            break;
            
        case P716x_FPGA_CODE_TYPE_MEM_CD_CODE_DDR:
            puts ("DDR");
            break;
            
        case P716x_FPGA_CODE_TYPE_MEM_CD_CODE_NONE:
            puts ("none");
            break;
            
        default:
            puts ("INVALID");
            break;
    }
    
    /* display FPGA Code Revision */
    temp = P716xGetFPGACodeRevision( \
                                    moduleResrc->p716xRegs.FPGACodeRevision);
    printf ("            FPGA Code Revision:        %d\n", temp);
    
    /* display FPGA Code Date */
    printf ("            FPGA Date Code (mm-dd-yy): ");
    month = P716xGetFPGADateCode(moduleResrc->p716xRegs.FPGACodeDate,
                                 P716x_FPGA_DATE_CODE_MONTH);
    if (month < 10)
        printf ("0%x-", month);
    else
        printf ("%x-", month);
    
    day = P716xGetFPGADateCode(moduleResrc->p716xRegs.FPGACodeDate,
                               P716x_FPGA_DATE_CODE_DAY);
    if (day < 10)
        printf ("0%x-", day);
    else
        printf ("%x-", day);
    
    year = P716xGetFPGADateCode(moduleResrc->p716xRegs.FPGACodeDate,
                                P716x_FPGA_DATE_CODE_YEAR);
    if (year < 10)
        printf ("0%x\n", year);
    else
        printf ("%x\n", year);
}


/**************************************************************************
 Function: displayChannels
 
 Description:  Routine to check for and display available ADC, DAC , RX or
 TX channels.
 
 There can be up to four ADC and/or DAC channels or up to 8
 RX and TX channels in a module.  The board resource table
 is used to determine the number of each type of channel.
 The base register of a channel is the Channel Status / Power
 Management register.  It is set to NULL if a channel is not
 supported on the module.  If it is supported, bit D00 of
 this register indicates if the channel is available.
 
 All three channel availability verification methods are used
 in this routine, to show usage.
 
 Inputs:       moduleResrc - pointer to module resource structure
 
 Return:       number of channels found
 **************************************************************************/
static DWORD displayChannels (MODULE_RESRC *moduleResrc)
{
    int   totChans = 0;
    int   numChans = 0;
    DWORD maxChans;
    DWORD cntr;
    DWORD regVal;
    
    
    /* scan for ADC channels */
    printf ("\n[%s] Available ADC channels:\n", PROGRAM_ID);
    numChans = 0;
    maxChans = moduleResrc->p716xRegs.brdResrc->numADC;
    for (cntr = P716x_ADC1; cntr <= maxChans; cntr++)
    {
        if (moduleResrc->p716xRegs.adcRegs[cntr].chanStatPowerMgmnt != NULL)
        {
            P716x_REG_READ(\
                           moduleResrc->p716xRegs.adcRegs[cntr].chanStatPowerMgmnt,\
                           regVal);
            if (regVal & 0x01)
            {
                printf ("                ADC%d\n", (cntr + 1));
                numChans++;
                totChans++;
            }
        }
    }
    if (numChans == 0)
    {
        puts ("                none");
    }
    
    /* scan for DAC channels */
    printf ("\n[%s] Available DAC channels:\n", PROGRAM_ID);
    numChans = 0;
    maxChans = moduleResrc->p716xRegs.brdResrc->numDAC;
    for (cntr = P716x_DAC1; cntr <= maxChans; cntr++)
    {
        if (moduleResrc->p716xRegs.dacRegs[cntr].chanStatPowerMgmnt != NULL)
        {
            P716x_REG_READ(\
                           moduleResrc->p716xRegs.dacRegs[cntr].chanStatPowerMgmnt,\
                           regVal);
            if (regVal & 0x01)
            {
                printf ("                DAC%d\n", (cntr + 1));
                numChans++;
                totChans++;
            }
        }
    }
    if (numChans == 0)
    {
        puts ("                none");
    }
    
    /* scan for RX channels */
    printf ("\n[%s] Available RX channels:\n", PROGRAM_ID);
    numChans = 0;
    maxChans = moduleResrc->p716xRegs.brdResrc->numRX;
    for (cntr = P716x_RX1; cntr < maxChans; cntr++)
    {
        if (moduleResrc->p716xRegs.rxRegs[cntr].chanStatPowerMgmnt != NULL)
        {
            P716x_REG_READ(\
                           moduleResrc->p716xRegs.rxRegs[cntr].chanStatPowerMgmnt,\
                           regVal);
            if (regVal & 0x01)
            {
                printf ("                RX%d\n", (cntr + 1));
                numChans++;
                totChans++;
            }
        }
    }
    if (numChans == 0)
    {
        puts ("                none");
    }
    
    /* scan for TX channels */
    printf ("\n[%s] Available TX channels:\n", PROGRAM_ID);
    numChans = 0;
    maxChans = moduleResrc->p716xRegs.brdResrc->numTX;
    for (cntr = P716x_TX1; cntr < maxChans; cntr++)
    {
        if (moduleResrc->p716xRegs.txRegs[cntr].chanStatPowerMgmnt != NULL)
        {
            P716x_REG_READ(\
                           moduleResrc->p716xRegs.txRegs[cntr].chanStatPowerMgmnt,\
                           regVal);
            if (regVal & 0x01)
            {
                printf ("                TX%d\n", (cntr + 1));
                numChans++;
                totChans++;
            }
        }
    }
    if (numChans == 0)
    {
        puts ("                none");
    }
    
    return (totChans);
}


/**************************************************************************
 Function: displayEEPromValues
 
 Description:  Routine to check for and display EEPROM values.  It displays
 PCB and Revision numbers and options for the 716x board.
 
 Inputs:       moduleResrc - pointer to module resource structure
 
 Return:       none
 **************************************************************************/
static void displayEEPromValues (MODULE_RESRC *moduleResrc)
{
    if (moduleResrc->p716xRegs.brdResrc->eepromParams.ptkTable.hwConfData.modId !=
        EEPROM_UNSUPPORTED)
    {
        /* Display PCB and Revision numbers, options of the 716x board */
        if (moduleResrc->p716xRegs.brdResrc->eepromParams.ptkTable.hwConfData.modId ==
            P716x_INVALID_ID)
        {
            printf("\n[%s] EEPROM initialization error\n", PROGRAM_ID);
        }
        else
        {
            printf ("\n[show_info] ");
            EEpromPrintValues(
                              &(moduleResrc->p716xRegs.brdResrc->eepromParams.ptkTable.hwConfData));
        }
    }
}


/************************************************************************
 Function: dmaIntHandler
 
 Description: This routine serves as the User Mode interrupt handler
 for this example.
 
 Inputs:      hDev        - 716x Device Handle
 intSource   - Local interrupt source generating the
 interrupt (0-21).  In this example, this
 corresponds with dmaChannel.
 pData       - Pointer to user defined data; here it points
 to the exit handler structure
 pIntResults - Pointer to the interrupt results structure
 
 Returns:     none
 
 Notes:       DMA interrupts are cleared by the Kernel Device Driver.
 DMA interrupts are enabled when this routine is executed.
 
 Notes:       1. End of Link interrupts are cleared by the Kernel Device
 Driver.
 2. End of Link interrupts are enabled when this routine is
 executed.
 ************************************************************************/
/*
static void dmaIntHandler(PVOID               hDev,
                          LONG                intSource,
                          PVOID               pData,
                          PTK716X_INT_RESULT *pIntResult)
{
    EXIT_HANDLE_RESRC *ehResrc = (EXIT_HANDLE_RESRC *)pData;
    
    // Confirm interrupt
    if ((pIntResult->intFlag & P716x_DAC_INTR_LINK_END) ==
        P716x_DAC_INTR_LINK_END )
    {
        PTKIFC_SemaphorePost(ehResrc->ifcArgs, *(ehResrc->channelPtr));
    }
}
*/

#endif /* devinfo */
