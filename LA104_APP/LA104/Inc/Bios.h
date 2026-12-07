#ifndef __BIOS_H
#define __BIOS_H

#include "STM32F10x.h"

typedef struct
{
    u16  n;
    u8  *pBuf;
}SPI_ParamDef;

typedef struct
{
    u8 flag;
    u8 total;
    u8 index;
}MENU_Struct;

typedef struct
{
    u8 flag;
    u8 total;
    u8 index;
}ITEM_Struct;

typedef struct
{
    u8 flag;
    u8 total;
    u8 index;
}SUBITEM_Struct;

#define OFF             0
#define ON              1
#define SUCC            0
#define FAIL            1
#define HIGH            1
#define LOW             0
#define NONE            0
#define ENBL            1
#define DSBL            0
#define INIT            0xFFFF0000
#define STRING          0xFFFE0000
#define VALUE           0xFFFD0000

//----------------------Display device macros ---------------------------
#define MCU_DRV         0xFFFB0000
#define FPGA_DRV        0xFFFA0000
#define XWDTH           280
#define YHIGH           154
#define X0              40
#define Y0              66

//--------------------- Extension test signal port macros -------------
#define PWM1_PSC        0xFFFC0000
#define PWM1_ARR        0xFFFB0000
#define PWM1_DUTY1      0xFFFA0000
#define PWM1_DUTY2      0xFFF90000
#define PWM1_CTRL       0xFFF80000
#define PWM2_PSC        0xFFF60000
#define PWM2_ARR        0xFFF50000
#define PWM2_DUTY1      0xFFF40000
#define PWM2_DUTY2      0xFFF30000
#define PWM2_CTRL       0xFFF20000

//----------------------Power control and measurement macros -----------
#define VIN_ST          0xFFFC0000
#define VBTYmV          0xFFFB0000

//----------------------Key device macros -------------------------
#define BITMAP          0xFFFC0000
#define ENC1a           0x1000
#define ENC1b           0x2000
#define ENC2a           0x4000
#define ENC2b           0x8000
#define K1_HOLD         0x0001
#define K2_HOLD         0x0002
#define K3_HOLD         0x0004
#define K4_HOLD         0x0008
#define K1_ACTn         0x0010 /*Down*/
#define K2_ACTn         0x0020
#define K3_ACTn         0x0040
#define K4_ACTn         0x0080
#define K1_ACTp         0x0100 /*Up*/
#define K2_ACTp         0x0200
#define K3_ACTp         0x0400
#define K4_ACTp         0x0800
#define Kn_ACTn         0x00F0
#define Kn_ACTp         0x0F00
#define KEYSBIT         0x000F
#define ENCD_1p         0x1000
#define ENCD_1n         0x2000
#define ENCD_2p         0x4000
#define ENCD_2n         0x8000
#define ENCDBIT         0xF000
#define READ_RUN_ST     (((~GPIOC->IDR) & K1_PIN)? 1:0)
#define READ_KEY        (~__Bios(KEYnDEV, BITMAP) & KEYSBIT)

//----------------------Display device macros ---------------------------
#define SIZE            0xFFFC0000
#define MCU_WR          0xFFFB0000
#define MCU_RD          0xFFFA0000
#define FPGA_MOD        0xFFF90000
#define LCDCOL          320
#define LCDROW          240
#define LOGO_X          4*8
#define LOGO_Y          160

//----------------------FPGA Control macros --------------------------
#define CNFG            0xFFFC0000
#define DONE            0xFFFA0000
#define VREF            3000
#define FPGA_BUSY       0x01
#define FPGA_FULL       0x02
#define FPGA_EMPTY      0x04
#define FPGA_PRES       0x08
#define FPGA_TRI        0x10

#define RECORD_DEPTH    3584   // valid transitions 3584
#define CNTx4K          4
#define PSMP_NUM        2
//----------------------USB DISK related macros --------------------------

#define PAGE            0xFFFC0000
#define SECTOR          0xFFFB0000
#define AMOUNT          0xFFFA0000

extern MENU_Struct Menu;
extern ITEM_Struct Item;
extern SUBITEM_Struct SubItem;

extern u8  gSamplBuf[], gLCD_Buf[], gLCD_Backup[];
extern u8  gBeepFlag, gStandByFlag;
extern u16 gSysCnt, gFullmS, gStandbyCnt, gAutoPwrCnt;
extern u8  gRateN;                             // sample counts per 60 ns: 3 = 50M, 6 = 100M, 8 = 133M
u32 NsOf(u32 c);
#define RX(u)    (((u) * gRateN + 3) / 6)      // 10 ns units to sample counts
#define NSEC(c)  NsOf(c)                       // sample counts to ns
extern u16 gTimeBase, gBatVol, gUSB_Vol;

u32  __Bios(u8 Item, u32 Var);
u8   FPGA_LCD_RW(u8 Cmd, u16 Cnt, u8 *Buf);
u16  FPGA_ReadWrite(u8 Cmd, u16 Cnt, u16 Data);
u16  FPGA_Read(u8 Cmd, u16 Cnt, u16 Data);
u32  FPGA_RW_4Byte(u8 Cmd, u16 Cnt, u32 Data);
void DiskConfig(void);
void Delay_mS(vu32 mS);
void Delay_uS(vu32 uS);
void FpgaRW(u8 Cmd, u16 n, u8 *pBuf);
void ExtFlash_CS_LOW(void);
void ExtFlash_CS_HIGH(void);
void ProgmIO_SPIWr(u16 n, u8 *pBuf);
void ProgmIO_UARTTx(u8 Data);
void ProgmIO_I2CWr(u8 DevID, u8 Reg, u8 Data);

enum
{
    SYSINFO, // System info      Var: PRDT_SN  serial number  Rtn: (u16)serial number
             //                   Var: PRODUCT  Product model  Rtn: model string pointer
             //                   Var: PRDTNUM  Product number  Rtn: (u16)product number
             //                   Var: SCH_VER  Hardware version  Rtn: version string pointer
             //                   Var: MCU_TYP  MCU Model  Rtn: model string pointer
             //                   Var: DFU_VER  DFU Version  Rtn: version string pointer
             //                   Var: OEM_NUM  OEM Number  Rtn: number string pointer
             //                   Var: MANUFAC Vendor info Rtn: info string pointer
             //                   Var: LICENCE License state Rtn: SUCC/FAIL
             // System control
    NIVCPTR, // Vector base setup  Var: (u16)   vector base  Rtn: SUCC/FAIL
    SYSTICK, // System tick interrupt setup  Var: (u16)uS interval  Rtn: SUCC/FAIL
    AF_RMAP, // Device IO remap  Var: (u32)   AF REMAP  Rtn: SUCC/FAIL
    PWRCTRL, // Power control          Var: INIT  init setting  Rtn: SUCC/FAIL
             //                   Var: VIN_ST  External power  Rtn: ENBL/DSBL
             //                   Var: VBAT    Battery voltage  Rtn: (u16)mV
             //                   Var: DSBL    Power off  Rtn: SUCC/FAIL
    BUZZDEV, // Buzzer interface        Var: INIT  init setting  Rtn: SUCC/FAIL
             //                   Var: (MUTE~100)  Volume  Rtn: SUCC/FAIL
    KEYnDEV, // Key input device    Var: INIT  init setting  Rtn: SUCC/FAIL
             //                   Var: BITMAP  Read key bits  Rtn: (u16)key state
    DELAYuS, // Microsecond delay          Var: (u32)uS delay  Rtn: SUCC/FAIL
             // Display control
    DISPDEV, // LCD Display device      Var: STRING  module model  Rtn: model string pointer
             //                   Var: INIT  Init setting  Rtn: SUCC/FAIL
             //                   Var: VALUE   Screen size  Rtn: (MaxX<<16+MaxY)
             //                   Var: (0~100) Backlight level  Rtn: SUCC/FAIL
             //                   Var: (MCU/FPGA)Drive source  Rtn: SUCC/FAIL
    BLOCK_X, // Display block x range   Var: (x1 << 16)+x2)    Rtn: SUCC/FAIL
    BLOCK_Y, // Display block y range   Var: (y1 << 16)+y2)    Rtn: SUCC/FAIL
    PIXEL_X, // Pixel x position       Var: (u16)position         Rtn: SUCC/FAIL
    PIXEL_Y, // Pixel y position       Var: (u16)position         Rtn: SUCC/FAIL
    WrPIXEL, // Write pixel        Var: (u16)pixel color     Rtn: SUCC/FAIL
    RdPIXEL, // Read screen pixel      Var:                   Rtn: (u16)pixel color
    FONTPTR, //                   Var: ASCII Code        Rtn: ptr String pointer
             // FPGA Control
    FPGADEV, // FPGA Device control     Var: STRING            Rtn: model string pointer
             //                   Var: INIT  Init setting  Rtn: SUCC/FAIL
             //                   Var: CNFG    Power-on config  Rtn: SUCC/FAIL
             //                   Var: COMM    Communication mode  Rtn: SUCC/FAIL
             //                   Var: ENBL    Interface chip select  Rtn: SUCC/FAIL
             //                   Var: (SPI_ParamDef*)   Rtn: SUCC/FAIL
             // Sampling input control
    IN_PORT, // Logic input control      Var: INIT  init setting  Rtn: SUCC/FAIL
             //                   Var: VREF Logic reference voltage Rtn: SUCC/FAIL
             // U Disk control
    USBDEV,  // USB Init
    U_DISK,  // USB DISK Device     Var: INIT  init setting  Rtn: SUCC/FAIL
             //                   Var: STRING  U Disk spec  Rtn: U disk spec string pointer
             //                   Var: PAGE  Storage page size  Rtn: SUCC/FAIL
             //                   Var: SECTOR  Sector size  Rtn: (u16)sector size
             //                   Var: AMOUNT  Sector count  Rtn: (u16)sector count
             //                   Var: (SPI_ParamDef*)   Rtn: SUCC/FAIL
             // SPI Control
    SPI_DEV, // SPI Device interface      Var: (SPI_ParamDef*)   Rtn: SUCC/FAIL
    FLSHDEV, // Flash SPI
             // Extension test port control
    EXT_INP, // Extension PIO port     Var: PIOCFG+PinDef      Rtn: SUCC
    EXT_OUT, // Extension PIO port     Var: PIOCFG+PinDef      Rtn: SUCC
             //                   Var: PINS_OUT+Status0~3 Rtn: SUCC
             //                   Var: PINS_IN+BitMask0~3 Rtn: PinStatus 0~3
    EXT_PWM, // Extension PWM port     Var: PWM_PSC+Var[0~15]  Rtn: SUCC
             //                   Var: PWM_ARR+Var[0~15]  Rtn: SUCC
             //                   Var: CH1_CCR+Var[0~15]  Rtn: SUCC
             //                   Var: CH2_CCR+Var[0~15]  Rtn: SUCC
             //                   Var: CH1_CTRL+ENBL/DSBL Rtn: SUCC
             //                   Var: CH2_CTRL+ENBL/DSBL Rtn: SUCC
    EXT_INF, // Extension PIO port     Var: INIT  init setting, set as floating input
    EXT_SPI, // Extension PIO port     Var: INIT  init setting   Rtn: SUCC/FAIL
             //                   Var: (SPI_ParamDef*)    Rtn: SUCC/FAIL
    EXT_UART,// Extension PIO port     Var: INIT  init setting   Rtn: SUCC/FAIL
             //                   Var: u8 Data            Rtn: SUCC/FAIL
    EXT_I2C, // Extension PIO port
             //                   Var: 0x00&ID&REG&DATA   Rtn: SUCC/FAIL
    EXT_RXD, // Extension PIO port     Var: PIOCFG+PinDef      Rtn: SUCC
    EXT_TXD, // Extension PIO port     Var: PIOCFG+PinDef      Rtn: SUCC
};

enum
{
    PRDT_SN, // Product serial number
    PRODUCT, // Product model string
    PRDTNUM, // Product number
    HDW_VER, // Hardware version string
    MCU_TYP, // MCU Model string
    DFU_VER, // DFU Version string
    OEM_NUM, // OEM Number string
    MANUFAC, // Vendor info string
    LICENCE, // License authorization state
};

//Item argument usage of function void FpgaRW(u8 Item, u16 n, u8* p)
enum
{
    FPGA_INFO = 0x00, // Status and firmware version  n = 1, Rtn p[0] = St, p[1]=unknown, p[2]=0, p[3] = VerNum
    FPGA_RST  = 0x01, // Reset internal logic  n = 0, p* = Dummny
    SMPL_CLR  = 0x02, // Reset internal logic  n = 1, p* = Dummny
    WFRM_SAVE = 0x03, // Set waveform curve data  n = Row+1, p = &DataBytes

    WINDOW_Y  = 0x04, // Set display window height  n = 1, p[1]   = Y Size
    WINDOW_X  = 0x05, // Set display window width  n = 2, p[1~2] = X Size
    WFRM_DRAW = 0x06, // Refresh waveform image  n = 0, p[1] = Col, p[2~3] = Row
    FLSH_ATTR = 0x07, // Set blink attribute flags  n = 1, p[1~2] = Attr

    RUL_POSN  = 0x10, // Set RUL ruler position  n = 1, p[1] = RUL Position
    CH1_POSN  = 0x11, // Set CH1 waveform position  n = 1, p[1] = CH1 Position
    CH2_POSN  = 0x12, // Set CH2 waveform position  n = 1, p[1] = CH2 Position
    CH3_POSN  = 0x13, // Set CH3 waveform position  n = 1, p[1] = CH3 Position
    CH4_POSN  = 0x14, // Set CH4 waveform position  n = 1, p[1] = CH4 Position
    CH5_POSN  = 0x15, // Set CH5 envelope position  n = 1, p[1] = CH5 Position
    CH6_POSN  = 0x16, // Set CH6 envelope position  n = 1, p[1] = CH6 Position

    ZC_POSN   = 0x18, // Set ZC marker position  n = 2, p[1~2] = ZC Position
    T0_POSN   = 0x19, // Set T0 marker position  n = 2, p[1~2] = T0 Position
    T1_POSN   = 0x1A, // Set T1 marker position  n = 2, p[1~2] = T1 Position
    T2_POSN   = 0x1B, // Set T2 marker position  n = 2, p[1~2] = T2 Position

    TRG_KIND  = 0x20, // Set trigger type  n = 1, p[1]   = Trigger Kind
    TRG_COND  = 0x21, // Set trigger condition  n = 1, p[1]   = Trigger COND
    MEM_MASK  = 0x22, // Set trigger mask  n = 1, p[1]   = Trigger Mask
    MEM_TWTH  = 0x23, // Set trigger pulse width  n = 2, p[1~2] = Trigger Twth

    MEM_PSMP  = 0x30, // Set pre-sample record depth  n = 1, p[1]   default is 9
    MEM_RPTR  = 0x31, // Set record read pointer  n = 2, p[1~2] = Record Rptr
    MEM_READ  = 0x32, // Read record data    n = 3, Rtn p[1~3] = Record Data
                      // [0]:Info ,[1]:Tcnt[7:0],[2]:Tcnt[13:8],[3]:Di
                      
    FPGA_ST   = 0x00, // Position of the returned FPGA status byte
    VER_NUM   = 0x01, // Position of the returned FPGA firmware version
    BUSY      = 0x01, // FPGA status byte St "waveform image refresh" flag bit

};
//Infostatus bits{3'd0, TrgRdy, PesRdy, Empty, Full, BusySt};
//Trigger type
/*
    0: o_Trig <= 1'd0; // Trigger disabled
    1: o_Trig <= DiNE; // Trigger when the input logic state does not match the preset condition
    2: o_Trig <= DiEQ; // Trigger when the input logic state matches the preset condition
    3: o_Trig <= 1'd1; // Trigger on any
    4: o_Trig <= DfLE; // Trigger when the width of input not matching the condition is below the threshold
    5: o_Trig <= DtLE; // Trigger when the width of input matching the condition is below the threshold
    6: o_Trig <= DfGT; // Trigger when the width of input not matching the condition is above the threshold
    7: o_Trig <= DtGT; // Trigger when the width of input matching the condition is above the threshold
*/

#endif
/*********************************  END OF FILE  ******************************/
