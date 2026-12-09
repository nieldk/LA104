/**********************(C) COPYRIGHT 2017 e-Design Co.,Ltd.*********************
* FileName    : Ctrl.c
* Description : 
* Author      : 
* History     :
*******************************************************************************/
#include <stdio.h>
#include "MyDefine.h"
#include "PioGen.h"

u16 ZC_Cnt = 0;
u16 L_EmptyCnt = 0;
u16 R_EmptyCnt = 0;
u16 ZC_Point = 0;
u16 X_Position = 0;
u32 TransPointSum = 0;
u32 DiffTime = 0;

u8  gRunFlag = 0;
u8  gXposiAdd = 0;
u8  gXposiDec = 0;
u16 gX_Position = 0;
u16 gStartCnt = 0;
u16 gZC_Posi = 4096;
u64 gNowX_Time = 0;
u64 gLastX_Time = 0;
u64 gTransTimeSum = 0;


//-------------+-------+-------+-------+-------+-------+-------+-------+-------+
uc16 OUT_PSC[] = {
  128 - 1,  128 - 1,   64 - 1,   64 - 1,   16 - 1,   16 - 1,    4 - 1,    4 - 1,
  1 - 1,      1 - 1,    1 - 1,    1 - 1,    1 - 1,    1 - 1,    1 - 1,    1 - 1 };
//-------------+-------+-------+-------+-------+-------+-------+-------+-------+
uc16 OUT_ARR[] = {
  56250 - 1, 28125 - 1, 22500 - 1, 11250 - 1, 22500 - 1, 9000 - 1, 18000 - 1, 9000 - 1,
  14400 - 1, 7200 - 1,  3600 - 1,  1440 - 1,  720 - 1,   360 - 1,  144 - 1,   72 - 1 };

static u8  AzOn = 0;                    // auto zoom changed the time base
static u16 AzTb = 0;                    // time base set by auto zoom
static u16 AzSaved = 0;                 // time base before auto zoom
static u8  WTri = 0;                    // width preset active
static u32 WTime = 0;                   // preset width, 10 ns units
static u16 WSet = 0;                    // TRIWIDTH last set by the preset

// Keep the preset width in time when the time base changes
static void FollowTriWidth(void)
{
  u32 w;

  if (!WTri || (gItemParam[TRIWIDTH] != WSet)) return;    // off, or edited by the user
  w = RX(WTime) / SC(gItemParam[TIMEBASE]);
  if (w < gItemParamMin[TRIWIDTH]) w = gItemParamMin[TRIWIDTH];
  if (w > gItemParamMax[TRIWIDTH]) w = gItemParamMax[TRIWIDTH];
  gItemParam[TRIWIDTH] = WSet = (u16)w;
}

/*******************************************************************************
* FunctionName : TriConfig
* Description  : Trigger setup 
*                gItemParam[TRICOND], gItemParam[TRIMASK]
*                High 8 bits are the data sent to the FPGA
*                Low 8 bits are the menu option data
* Param        : void 
*******************************************************************************/
void TriConfig(void)
{
  u16 PulseWidth = 0;
  u32 pw;

  FollowTriWidth();
  FPGA_ReadWrite(TRG_COND, 1, gItemParam[TRICOND] >> 8); // Save to FPGA the trigger style (edge, pulse etc)
  Delay_mS(1);
  FPGA_ReadWrite(MEM_MASK, 1, gItemParam[TRIMASK] >> 8); // Set the mask for channels
  Delay_mS(1);
  pw = (u32)gItemParam[TRIWIDTH] * SC(gItemParam[TIMEBASE]);
  PulseWidth = (pw > 0xFFFF) ? 0xFFFF : (u16)pw; // Convert the pulse width (counts * width in uS per count)
  FPGA_ReadWrite(MEM_TWTH, 2, PulseWidth); // Set in the FPGA the pulse width
  Delay_mS(1);
  FPGA_ReadWrite(TRG_KIND, 1, gItemParam[TRITYPE]); // Save the type (all match, width less than etc. First line of the menu)
  Delay_mS(1);
}

/*******************************************************************************
* FunctionName : DefaultTir
* Description  : Default trigger mode of the protocol
* Param        : u8 Type Protocol type
*******************************************************************************/
void DefaultTir(u8 Type)
{
  u8  en = 0x01;                          // enabled channels, bit0 = CH1
  u8  cond = 0;                           // edge per channel, 1 = rising
  u32 w = 0;                              // idle time before the edge, 10 ns units
  u16 tb;

  ApplyRate();                            // clock first, widths below are in counts
  if (WTri)                               // leave the width preset
  {
    gItemParam[TRITYPE]  = gItemParamBackup[TRITYPE];
    gItemParam[TRIWIDTH] = gItemParamBackup[TRIWIDTH];
    WTri = 0;
    WTime = 0;
  }
  switch (Type)
  {
  case IN_SPI:                            // CS active edge
    en   = 0x08;
    cond = gInputSubParam[IN_SPI][SPI_CS_POLAR] ? 0x08 : 0;
    break;
  case IN_USB:                            // SOP: D+ rises at low speed, falls at full speed
    cond = gInputSubParam[IN_USB][IN_USB_SPEED] ? 0 : 0x01;
    break;
  case IN_CAN:                            // SOF after 10 idle bits
    cond = gInputSubParam[IN_CAN][IN_CAN_INVERT] ? 0x01 : 0;
    w = 10 * CanBitTime[gInputSubParam[IN_CAN][IN_CAN_RATE]];
    for (tb = gItemParamMax[TIMEBASE]; tb > gItemParamMin[TIMEBASE]; tb--)   // coarsest base not above the idle time
      if (SC(tb) <= RX(w)) break;
    gItemParam[TIMEBASE] = tb;
    AzOn = 0;
    break;
  case IN_UART:                           // start bit after 10 idle bits, more than any run inside a frame
    cond = gInputSubParam[IN_UART][UART_INVERT_SIGN] ? 0x01 : 0;
    w = 10 * (1000000 / BaudRate[gInputSubParam[IN_UART][UART_BAUD_RATE]]);
    tb = gItemParam[TIMEBASE];            // finer base only when the width would not resolve
    while ((tb > gItemParamMin[TIMEBASE]) && (SC(tb) > RX(w))) tb--;
    gItemParam[TIMEBASE] = tb;
    break;
  case IN_I2C:                            // START after 20 us of idle SDA, more than any run inside a frame
    w = 2000;
    tb = gItemParam[TIMEBASE];
    while ((tb > gItemParamMin[TIMEBASE]) && (SC(tb) > RX(w))) tb--;
    gItemParam[TIMEBASE] = tb;
    break;
  case IN_DMX:                            // end of break
    cond = 0x01;
    w = DMX_BREAK;
    break;
  default:
    break;
  }
  gItemParam[TRICOND] = (gItemParam[TRICOND] & 0xFF) | ((u16)cond << 8);
  gItemParam[TRIMASK] = (gItemParam[TRIMASK] & 0xFF) | ((u16)(~en & 0x0F) << 8);
  if (w)
  {
    gItemParam[TRITYPE] = TRI_DtGT;
    WTime = w;
    WTri = 1;
    WSet = gItemParam[TRIWIDTH];                  // let the first follow run
    FollowTriWidth();
  }
  else if (Type != IN_USER)
  {
    gItemParam[TRITYPE] = TRI_DiEQ;
  }
}

// Save the capture in the selected format (File menu, AutoSave)
static void AutoSave(void)
{
  u8 st;

  Clear_File_ICO(SAVE_ICO_X0, SAVE_ICO_Y0);
  switch (gItemParam[AUTOSAVE])
  {
  case 1:  st = Save_Vcd(gItemParam[SAVEVCD]); break;
  case 2:  st = Save_Csv(gItemParam[SAVECSV]); break;
  case 3:  st = Save_Bmp(gItemParam[SAVEBMP]); break;
  case 4:  st = Save_Dec(gItemParam[SAVEDEC]); break;
  default: return;
  }
  DispFileInfo(st);
  gBatFlag = 1;
  ShowBattery();
}


/*******************************************************************************
* FunctionName : Process
* Description  : Data processing, main capture process
* Param        : void 
*******************************************************************************/
void Process(void)
{
  u16 i = 0, j = 0;
  u8  ICO_Cnt = 0;
  u8  Buf[4] = { 0 };
  u8  SampInfo = 0;
  u8  SamplFlag = 0;
  u32 SamplData = 0;
  
  if (AzOn && (gItemParam[TIMEBASE] == AzTb))         // undo auto zoom, sample at the set rate
    gItemParam[TIMEBASE] = AzSaved;
  AzOn = 0;
  if (ApplyRate()) FollowTriWidth();                  // new sample rate: keep the preset width in time
  gTimeBase = gItemParam[TIMEBASE];                   // Save the sampling timebase
  memset(gSamplBuf, 0, RECORD_DEPTH * CNTx4K);        // Clear the sample buffer
  TriConfig();                                        // Apply trigger sampling settings to the FPGA
  
  FPGA_ReadWrite(SMPL_CLR, 1, 0);                     // Clear the sampling memory in the FPGA
  Delay_mS(2);
  gFullmS = 1000;                                     // Wait for the sampling time 
  //  Ignore the key state from before saving, to be adjusted later
  //  Delay_mS(500);
  do                                                  // Wait for the trigger condition
  {
    SampInfo = (u8)(FPGA_ReadWrite(FPGA_INFO, 0, 0) >> 8);
    SamplFlag = 1;
    ICO_Cnt = Show_Run_ICO(4, TITLE_Y + 2, CYN_, GRAY, PRN, ICO_Cnt);
    if (gKeyActv & K1_ACTp)                          // A key forces exit from sampling
    {
      gBeepFlag = 1;
      SamplFlag = 0;
      break;
    }
    if (gKeyActv & K4_ACTp)                          // A key forces exit from sampling
    { // If the user presses K4 send out some test data 
      Beep_mS(50);
      gKeyActv = 0;
      PIO_SendData(gItemParam[OUTTYPE]);
    }
  }while ((SampInfo & FPGA_TRI) == 0);                 // Tri
  //  while ((SampInfo & FPGA_FULL) == 0);                // Full
  //  while ((SampInfo & FPGA_PRES) == 0);                // Ptrsamp
  
  for (i = 0; i < 500; i++)                           // settle, leave early when the memory is full
  {
    if (FPGA_ReadWrite(FPGA_INFO, 0, 0) & (FPGA_FULL << 8)) break;
    Delay_mS(1);
  }
  
  //  SamplFlag = 1;                                      // Force sampling done
  if (SamplFlag == 1)
  {
    gRunFlag = 1;
    
    for (i = 0; i < RECORD_DEPTH; /*i++*/)
    {
      SamplData = FPGA_RW_4Byte(MEM_READ, 3, 0);  // Read one data packet
      
      Buf[0] = (u8)(SamplData);                   // Sampling status info
      Buf[1] = (u8)(SamplData >> 8);              // Time low 8 bits
      Buf[2] = (u8)(SamplData >> 16);             // Time middle 8 bits
      Buf[3] = (u8)(SamplData >> 24);             // 4bitChannel data and time high 4 bits
      
      //          memcpy(&gSamplBuf[CNTx4K * i], Buf, CNTx4K);// Store the whole capture in the buffer
      //          i++;
      
      if ((Buf[0] & (FPGA_EMPTY | FPGA_FULL)) == (FPGA_EMPTY | FPGA_FULL)) //Fulland Empty: break out
      {
        //              For test viewing; the data is invalid when actually Full and Empty
        //              memcpy(&gSamplBuf[CNTx4K * i], Buf, 1);
        memset(&gSamplBuf[CNTx4K * i], Buf[0], 1);
        break;
      } else if ((Buf[0] & FPGA_FULL) == FPGA_FULL)
      {
        memcpy(&gSamplBuf[CNTx4K * i], Buf, CNTx4K);
        i++;
        gFullmS = 500;
      } else if ((Buf[0] & FPGA_EMPTY) == FPGA_EMPTY)
      {
        //              For test viewing; the data is invalid when actually Empty
        //              memcpy(&gSamplBuf[CNTx4K * i], Buf, 1);
        memset(&gSamplBuf[CNTx4K * i], Buf[0], 1);
        if (gKeyActv & K1_ACTp)                      // A key press while paused forces exit from sampling
        {
          gBeepFlag = 1; // If the user presses the sample button again, exit early
          break;
        }
        if (gFullmS == 0)                            // Exceeding the sampling time forces exit from sampling
        {
          gBeepFlag = 1;
          break;
        }
      } else if ((Buf[0] & FPGA_BUSY) != FPGA_BUSY)
      {
        memcpy(&gSamplBuf[CNTx4K * i], Buf, CNTx4K);
        i++;
        gFullmS = 500;
      }
      
    }
    for (j = i; j < RECORD_DEPTH; j++)                   // Pad invalid data with the last valid data
    {
      memset(&gSamplBuf[CNTx4K * j + 0], gSamplBuf[CNTx4K * (i)+0], 1);
      memset(&gSamplBuf[CNTx4K * j + 1], 1, 1);
      memset(&gSamplBuf[CNTx4K * j + 2], 0, 1);
      memset(&gSamplBuf[CNTx4K * j + 3], (gSamplBuf[CNTx4K * (i - 1) + 3] & 0xF0), 1);
    }
    AnalyzeFrame(gItemParam[INTYPE]);                   // Protocol data frame analysis
  }
  
  gTransTimeSum = CalculateTimeSum(RECORD_DEPTH);          // Sum the time of all sampled transitions
  ProcessSmallWins();
  ZC_Scale();                                              // Image display
  if (SamplFlag == 1) AutoSave();                          // save the new capture
}

/*******************************************************************************
* FunctionName : ZC_Scale
* Description  : 
*******************************************************************************/
u8 ZC_Scale(void)
{
  u8  CH_Status = 0;                                       // Channel data
  
  u16 i = 0;
  u16 TimeToPoint = 0;
  //  u16 PointSum = 0;
  u32 TransTime = 0;
  u64 TransTimeSum = 0;
  u64 StartTime = 0;
  
  //  s32 L_Point = 0;
  s32 R_Point = 0;
  //  s32 L_Cnt = 0;
  s32 R_Cnt = 0;
  
  FollowTriWidth();
  memset(gLCD_Buf, 0, LCD_BUF_WIDTH);                      // Clear the display data
  if (gRunFlag || (gXposiAdd | gXposiDec))
  {
    gRunFlag = 0;
    StartTime = UpdateXposiTime();                       // Read the Xposi offset time
    //      Find the index of the first transition after the offset time
    for (i = TRI_START_NUM + 1; i < RECORD_DEPTH; i++)    // +1+1: the time is in the packet after the state
    {
      TransTime = TransformTime(i);
      TransTimeSum += TransTime;
      if (TransTimeSum >= StartTime)
      {
        DiffTime = TransTimeSum - StartTime;         // Display time of the first partial waveform after the offset
        gStartCnt = i - 1;                           // State and time data differ by one packet
        break;
      } else gStartCnt = i - 1;
    }
    ZC_Cnt = gStartCnt;
    ZC_Point = 0;
  }
  if (gLastX_Time == 0)
  {
    //      The waveform is shown left and right of the ZC axis
    //      L_Point = 0;
    R_Point = 2;
    //      L_Cnt = ZC_Cnt;
    R_Cnt = ZC_Cnt;
    
    for (i = 0; i < R_Point; i++)
    {
      CH_Status = TransStatusData(6 + i);              // Frames 6 and 7 are the last pre-sample state
      memset(&gLCD_Buf[i], CH_Status, 1);
    }
  } else
  {
    //      The waveform is shown left and right of the ZC axis
    //      L_Point = 0;
    R_Point = 0;
    //      L_Cnt = ZC_Cnt;
    R_Cnt = ZC_Cnt;
  }
  
  gItemParam[T0POSI] =  L_EmptyCnt;                       // Update the trigger line position
  
  //  Show data right of ZC
  for (i = R_Point; i <= SHOW_WIDTH; i++)
  {
    if ((R_Cnt < RECORD_DEPTH) && ((TransStatusInfo(R_Cnt) & FPGA_EMPTY) != FPGA_EMPTY))
    {
      CH_Status = TransStatusData(R_Cnt);
      if (R_Cnt == ZC_Cnt)
      {
        if ((gLastX_Time == 0) && (DiffTime > 2))
        {
          TransTime = DiffTime - 2;              // Subtract the pre-sample state of 2 units
        } else TransTime = DiffTime;
      } else
      {
        TransTime = TransformTime(R_Cnt + 1);
      }
      TimeToPoint = (TransTime * TIME_TO_POINT) / SC(gItemParam[TIMEBASE]);
      if (R_Cnt == ZC_Cnt)
      {
        if (TimeToPoint < 1) TimeToPoint = 1;
      } else
      {
        while ((TimeToPoint < 1) && (R_Cnt + 2 < RECORD_DEPTH))                      // If less than one point, accumulate the next time until a full point
        {
          TransTime += TransformTime(++R_Cnt + 1);
          TimeToPoint = (TransTime * TIME_TO_POINT) / SC(gItemParam[TIMEBASE]);
          if ((TransStatusInfo(R_Cnt) & FPGA_EMPTY) == FPGA_EMPTY) break;
        }
      }
      if ((R_Point + TimeToPoint) >= SHOW_WIDTH)       // Handle exceeding the display length
      {
        TimeToPoint = SHOW_WIDTH - R_Point;
        CH_Status = AddAnalyzeStatus(CH_Status, R_Cnt);
        memset(&gLCD_Buf[R_Point], CH_Status, TimeToPoint);
      } else
      {
        CH_Status = AddAnalyzeStatus(CH_Status, R_Cnt);
        memset(&gLCD_Buf[R_Point], CH_Status, TimeToPoint);
      }
      if ((R_Point + TimeToPoint) <= SHOW_WIDTH) R_Point += TimeToPoint;
      else break;
      R_Cnt++;
      R_EmptyCnt = 0;
    } else
    {
      if (R_Point <= SHOW_WIDTH)
      {
        memset(&gLCD_Buf[R_Point], CH_Status, 1);
        R_Point++;
        R_EmptyCnt++;
      }
    }
  }
  
  memcpy(gLCD_Backup, gLCD_Buf, LCD_BUF_WIDTH);                          // Back up the display data
  ShowWaveToLCD();                                                       // LCDShow the waveform
  ShowScaleRuleTime(RULE_X, RULE_Y, SHOW_WIDTH, gItemParam[TIMEBASE]);   // Refresh the time ruler
  ShowTimeBaseStr();
  
  return 1;
}

/*******************************************************************************
* FunctionName : CalculateTimeSum
* Description  : Sum the time of n transitions
* Param        : u16 Cnt 
* Return       : u64   
*******************************************************************************/
u64 CalculateTimeSum(u16 Cnt)
{
  u8  Info = 0;
  u16 i = 0;
  u64 TransTimeSum = 0;
  
  if (Cnt > RECORD_DEPTH) Cnt = RECORD_DEPTH;
  
  for (i = TRI_START_NUM; i < Cnt; i++)
  {
    Info = TransStatusInfo(i);
    if ((Info & FPGA_EMPTY) == FPGA_EMPTY) break;
    TransTimeSum += TransformTime(i);
  }
  
  return TransTimeSum;
}

/*******************************************************************************
* FunctionName : ShowWaveToLCD
* Description  : Refresh the screen being saved
* Param        : void 
*******************************************************************************/
void ShowWaveToLCD(void)
{
  u8 Info = 0;
  
  FPGA_LCD_RW(WFRM_SAVE, XWDTH, gLCD_Buf);
  Delay_mS(5);
  if (gLastX_Time == 0) gItemParam[T0POSI] = TRI_POSI;
  else                gItemParam[T0POSI] = 300;          // Hide the trigger line
  FPGA_ReadWrite(T0_POSN, 2, gItemParam[T0POSI]);
  FPGA_ReadWrite(T1_POSN, 2, gItemParam[T1POSI]);
  FPGA_ReadWrite(T2_POSN, 2, gItemParam[T2POSI]);
  FPGA_ReadWrite(ZC_POSN, 2, gItemParam[ZCPOSI]);
  gT0Posi = gItemParam[T0POSI];
  gT1Posi = gItemParam[T1POSI];
  gT2Posi = gItemParam[T2POSI];
  gZCPosi = gItemParam[ZCPOSI];
  Set_Block(X0, Y0, XWDTH + X0 - 1, YHIGH + Y0 - 1);     // Set the LCD waveform display window
  __Bios(DISPDEV, FPGA_MOD);                             // Switch to FPGA-controlled display
  FPGA_ReadWrite(WFRM_DRAW, 0, 0);                       // Refresh the waveform image
  do
  {
    Info = FPGA_ReadWrite(FPGA_INFO, 0, 0) >> 8;       // Read FPGA status
  } while (Info & BUSY);                                  // Exit when not in the DRAW state
  __Bios(DISPDEV, MCU_DRV);
  
  Show_AnalyzeData(gItemParam[INTYPE]);
}

/*******************************************************************************
* FunctionName : TransStatusData
* Description  : 4bitStatus bits, channel 1 in the low bit
* Param        : u16 Num 
* Return       : u8   
*******************************************************************************/
u8 TransStatusData(u16 Num)
{
  return (gSamplBuf[CNTx4K * Num + 3] >> 4);
}

/*******************************************************************************
* FunctionName : TransStatusInfo
* Description  : Read the sampling status
* Param        : u16 Num 
* Return       : u8   
*******************************************************************************/
u8 TransStatusInfo(u16 Num)
{
  return gSamplBuf[CNTx4K * Num];
}
/*******************************************************************************
* FunctionName : TransformTime
* Description  : Duration of one transition
* Param        : u16 Num 
* Return       : u32   
*******************************************************************************/
u32 TransformTime(u16 Num)
{
  u32 TransTime = 0;
  
  TransTime  =  gSamplBuf[CNTx4K * Num + 1];
  TransTime |= (gSamplBuf[CNTx4K * Num + 2]) << 8;
  TransTime |= (gSamplBuf[CNTx4K * Num + 3] & 0x0F) << 16; // High 4 bits are the 4 channel change states
  
  return TransTime;
}

/*******************************************************************************
* FunctionName : AddAnalyzeStatus
* Description  : Add the protocol analysis display state 
*                Read from bit6 and bit7 of the sample status info, bit6 is protocol analysis 1 
* Param        : u8 Status 
* Param        : u8 Num 
* Return       : u8   
*******************************************************************************/
u8 AddAnalyzeStatus(u8 Status, u16 Num)
{
  Status = ((gSamplBuf[CNTx4K * Num] & 0x40) >> 2) | ((gSamplBuf[CNTx4K * Num] & 0x80) >> 2) | Status;
  return  Status;
}

/*******************************************************************************
* FunctionName : UpdateXposiTime
* Description  : Update the start time of the X offset
* Return       : u64 Offset time
*******************************************************************************/
u64 UpdateXposiTime(void)
{
  if (gXposiAdd == 1)                                   // XposiIncrease
  {
    gXposiAdd = 0;
    gNowX_Time = SC(gItemParam[TIMEBASE]);
    //      The max time of a single record is 10483200 nS = 10.4832 mS, in units of 10 ns, so less X10
    if ((gLastX_Time + gNowX_Time) > gTransTimeSum)
    {
      gLastX_Time = gTransTimeSum;                 // The data read is in units of 10 ns
    } else
    {
      gLastX_Time += gNowX_Time;
    }
  } else if (gXposiDec == 1)                              // XposiDecrease
  {
    gXposiDec = 0;
    gNowX_Time = SC(gItemParam[TIMEBASE]);
    if (gNowX_Time >= gLastX_Time)
    {
      gLastX_Time = 0;
    } else
    {
      gLastX_Time -= gNowX_Time;
    }
  }
  
  return gLastX_Time;
}
/*******************************************************************************
* FunctionName : HW_Ctrl
* Description  : Option operations map to hardware control
* Param        : u8 MenuNum 
* Param        : u8 ItemNum 
*******************************************************************************/
void HW_Ctrl(u8 MenuNum, u8 ItemNum)
{
  u16 TriWidth = 0;
  u8  FreqNum = 0;
  
  switch (MenuNum)
  {
  case IN_TYPE:
    break;
  case TIME_SET:
    break;
  case TRIGGER:
    switch (ItemNum + TRITYPE)
    {
    case TRITYPE:
      FPGA_ReadWrite(TRG_KIND, 1, gItemParam[TRITYPE]);
      break;
    case TRICOND:
      FPGA_ReadWrite(TRG_COND, 1, gItemParam[TRICOND] >> 8);
      break;
    case TRIMASK:
      FPGA_ReadWrite(MEM_MASK, 1, gItemParam[TRIMASK] >> 8);
      break;
    case TRIWIDTH:
      TriWidth = (u16)(gItemParam[TRIWIDTH] * SC(gItemParam[TIMEBASE]));
      FPGA_ReadWrite(MEM_TWTH, 2, TriWidth);
      break;
    case THRESHOLD:
      __Bios(IN_PORT, gItemParam[THRESHOLD] * 100);
      break;
    default:
      break;
    }
    break;
  case MEASURE:
    ShowMeasureSourceStr();
    break;
  case OUT_TYPE:
    if ((ItemNum == 0) && (gItemParam[OUTTYPE] == 0))
    {
      switch (gOutSubIndexNum[ItemNum][OUT_PWM])
      {
      case PWM1_EN:
        PIO_PWM_Ctrl(PWM1, gOutSubParam[OUT_PWM][PWM1_EN]);
        break;
      case PWM1_FREQ:
        FreqNum = gOutSubParam[OUT_PWM][PWM1_FREQ];
        PIO_PWM_SetFreq(PWM1, OUT_PSC[FreqNum], OUT_ARR[FreqNum]);
        PIO_PWM_SetDuty(PWM1, PWM_NUM1, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM1_DUT1] / 10);
        PIO_PWM_SetDuty(PWM1, PWM_NUM2, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM1_DUT2] / 10);
        break;
      case PWM1_DUT1:
        FreqNum = gOutSubParam[OUT_PWM][PWM1_FREQ];
        PIO_PWM_SetDuty(PWM1, PWM_NUM1, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM1_DUT1] / 10);
        break;
      case PWM1_DUT2:
        FreqNum = gOutSubParam[OUT_PWM][PWM1_FREQ];
        PIO_PWM_SetDuty(PWM1, PWM_NUM2, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM1_DUT2] / 10);
        break;
      case PWM2_EN:
        PIO_PWM_Ctrl(PWM2, gOutSubParam[OUT_PWM][PWM2_EN]);
        break;
      case PWM2_FREQ:
        FreqNum = gOutSubParam[OUT_PWM][PWM2_FREQ];
        PIO_PWM_SetFreq(PWM2, OUT_PSC[FreqNum], OUT_ARR[FreqNum]);
        PIO_PWM_SetDuty(PWM2, PWM_NUM1, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM2_DUT1] / 10);
        PIO_PWM_SetDuty(PWM2, PWM_NUM2, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM2_DUT2] / 10);
        break;
      case PWM2_DUT1:
        FreqNum = gOutSubParam[OUT_PWM][PWM2_FREQ];
        PIO_PWM_SetDuty(PWM2, PWM_NUM1, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM2_DUT1] / 10);
        break;
      case PWM2_DUT2:
        FreqNum = gOutSubParam[OUT_PWM][PWM2_FREQ];
        PIO_PWM_SetDuty(PWM2, PWM_NUM2, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM2_DUT2] / 10);
        break;
      default:
        break;
      }
    }
    break;
  case FILE_CTRL:
    
    break;
  case SETTING:
    switch (ItemNum + SAVEPAM)
    {
    case VOLUME:
      __Bios(BUZZDEV, gItemParam[VOLUME] * 10);
      break;
    case BKLIGHT:
      __Bios(DISPDEV, gItemParam[BKLIGHT] * 10 - 1);
      break;
      
    default:
      break;
    }
    break;
  default:
    break;
  }
}

/*******************************************************************************
* FunctionName : StandbyAndPowerOff
* Description  : Standby and auto power-off control
* Param        : void 
*******************************************************************************/
void StandbyAndPowerOff(void)
{
  if (((gItemParam[STANDBY] != 0) && (gStandbyCnt == 0))) // Standby
  {
    __Bios(DISPDEV, 1);
    gStandByFlag = 1;
  }
  if ((gItemParam[POWEROFF] != 0) && (gAutoPwrCnt == 0))  // Power off
  {
    if (Get_USB_Vol() == 0)                             // USBNo auto power-off while charging
    {
      Beep_mS(200);
      Delay_mS(500);
      Beep_mS(200);
      Delay_mS(500);
      __Bios(PWRCTRL, DSBL);
    } else
    {
      gAutoPwrCnt = gItemParam[POWEROFF] * PWROFF_TIME_UNIT;
    }
  }
  if (GetBatteryVol() < 3200)                             // Power off when the battery voltage is below 3.2 V
  {
    __Bios(PWRCTRL, DSBL);
  }
}

/*******************************************************************************
* FunctionName : ResetPowerOffTime
* Description  : Reset the standby and power-off timers
* Param        : void 
*******************************************************************************/
void ResetPowerOffTime(void)
{
  if (gStandByFlag)
  {
    gStandByFlag = 0;
    __Bios(DISPDEV, gItemParam[BKLIGHT] * 10);
  }
  gStandbyCnt = gItemParam[STANDBY] * PWROFF_TIME_UNIT;
  gAutoPwrCnt = gItemParam[POWEROFF] * PWROFF_TIME_UNIT;
}

/*******************************************************************************
* FunctionName : GetBatteryVol
* Description  : 
* Return       : u16   
*******************************************************************************/
u16 GetBatteryVol(void)
{
  u16 BatVol = 0;
  BatVol = VbtySum / 64;
  return BatVol;
}

/*******************************************************************************
* FunctionName : Get_USB_Vol
* Description  : 
* Return       : u16   
*******************************************************************************/
u16 Get_USB_Vol(void)
{
  u16 USB_Vol = 0;
  USB_Vol = __Bios(PWRCTRL, VIN_ST);
  return USB_Vol;
}

/*******************************************************************************
* FunctionName : ShowMeasureValue
* Description  : Calculate and show the measured values
*******************************************************************************/
void ShowMeasureValue(void)
{
  u8  Str[10] = { 0 };
  u16 UpNum[4] = { 0 };
  u16 DownNum[4] = { 0 };
  u32 P_PWSum[4] = { 0 };
  u32 N_PWSum[4] = { 0 };
  
  u8  Length = 0;
  u8  CH_Cnt = 0;
  u8  CurStatus = 0;
  u8  LastStatus = 0;
  
  u16 i = 0;
  u16 FirstTime = 0;
  u16 LastTime = 0;
  u16 Mark1Cnt = 0;
  u32 TransTime = 0;
  u64 TransTimeSum = 0;
  u64 StartTime = 0;
  u64 TimeMark1 = 0;
  u64 TimeMark = 0;
  
  //  Calculate the T1 time
  TimeMark1 = gLastX_Time + gItemParam[T1POSI] * SC(gItemParam[TIMEBASE]) / TIME_TO_POINT;
  StartTime = TimeMark1;
  //  Calculate the index of the transition where T1 starts
  for (i = TRI_START_NUM + 1; i < RECORD_DEPTH; i++)
  {
    TransTime = TransformTime(i);
    TransTimeSum += TransTime;
    if (TransTimeSum >= StartTime)
    {
      FirstTime = TransTimeSum - StartTime;
      Mark1Cnt = i - 1;
      break;
    } else Mark1Cnt = i - 1;
  }
  //  T1and the parameter difference to T2
  if (gItemParam[T2POSI] >= gItemParam[T1POSI])
  {
    TimeMark = gItemParam[T2POSI] - gItemParam[T1POSI];
  } else
  {
    TimeMark = gItemParam[T1POSI] - gItemParam[T2POSI];
  }
  //  T1and the time difference to T2
  TimeMark = gLastX_Time + TimeMark * SC(gItemParam[TIMEBASE]) / TIME_TO_POINT;
  StartTime = TimeMark;
  TransTimeSum = 0;
  //  Calculate the index of the transition where T2 starts
  for (i = Mark1Cnt; i < RECORD_DEPTH; i++)                     // T1-T2Processing within the time span
  {
    CurStatus = TransStatusData(i);                          // Current state
    if (i == Mark1Cnt) TransTime = FirstTime;
    else TransTime = TransformTime(i + 1);
    TransTimeSum += TransTime;
    if (i > Mark1Cnt)                                         // Process transitions from the second data
    {
      for (CH_Cnt = 0; CH_Cnt < 4; CH_Cnt++)                // Edge transition count
      {
        if ((((LastStatus >> CH_Cnt) & 0x01) == 0) && ((CurStatus >> CH_Cnt) & 0x01))
        {
          UpNum[CH_Cnt]++;                             // Rising edge count
        } else if (((LastStatus >> CH_Cnt) & 0x01) && ((CurStatus >> CH_Cnt) & 0x01) == 0)
        {
          DownNum[CH_Cnt]++;                           // Falling edge count
        }
      }
    }
    LastStatus = CurStatus;                                  // Record the previous state
    if (TransTimeSum >= StartTime)
    {
      LastTime = TimeMark - (TransTimeSum - TransTime);    // Last time
      for (CH_Cnt = 0; CH_Cnt < 4; CH_Cnt++)                // Pad the last frame
      {
        if ((CurStatus >> CH_Cnt) & 0x01)
        {
          P_PWSum[CH_Cnt] += LastTime;
        } else
        {
          N_PWSum[CH_Cnt] += LastTime;
        }
      }
      break;
    }
    for (CH_Cnt = 0; CH_Cnt < 4; CH_Cnt++)                    // Pulse width record
    {
      if ((CurStatus >> CH_Cnt) & 0x01)
      {
        P_PWSum[CH_Cnt] += TransTime;                    // Accumulate the positive pulse width time
      } else if (((CurStatus >> CH_Cnt) & 0x01) == 0)
      {
        N_PWSum[CH_Cnt] += TransTime;                    // Accumulate the negative pulse width time
      }
    }
  }
  //Show the measurement data
  for (i = 0; i < 2; i++)
  {
    Set_Color(BLK, WHT);
    u32ToStr_Unit(Str, NSEC(P_PWSum[gItemParam[SOURCE1 + i]]), (u8 *)TimeUnitStr, 3);
    Length = strlen((char *)Str);
    strncat((char *)Str, (char *)"      ", (6 - Length));
    Show_Str6x8(40 + 6 * 9 * 0,  MEASURE_Y + 12 * (1 - i),  PRN,  THIN, Str);
    u32ToStr_Unit(Str, NSEC(N_PWSum[gItemParam[SOURCE1 + i]]), (u8 *)TimeUnitStr, 3);
    Length = strlen((char *)Str);
    strncat((char *)Str, (char *)"      ", (6 - Length));
    Show_Str6x8(40 + 6 * 9 * 1,  MEASURE_Y + 12 * (1 - i),  PRN,  THIN, Str);
    u8ToDec3Str(Str, UpNum[gItemParam[SOURCE1 + i]]);
    Show_Str6x8(40 + 6 * 9 * 2,  MEASURE_Y + 12 * (1 - i),  PRN,  THIN, Str);
    u8ToDec3Str(Str, DownNum[gItemParam[SOURCE1 + i]]);
    Show_Str6x8(40 + 6 * 9 * 3,  MEASURE_Y + 12 * (1 - i),  PRN,  THIN, Str);
  }
}


/*******************************************************************************
* FunctionName : ShortcutBMP
* Description  : K1and K4 quick screenshot
* Param        : void 
*******************************************************************************/
void ShortcutBMP(void)
{
  u8 FileInfo = 0;
  
  if ((~__Bios(KEYnDEV, BITMAP) & KEYSBIT) == (K1_HOLD | K4_HOLD))
  {
    Beep_mS(50);
    Clear_File_ICO(SAVE_ICO_X0, SAVE_ICO_Y0); // Screenshot
    FileInfo = Save_Bmp(gItemParam[SAVEBMP]);
    DispFileInfo(FileInfo);
    gBatFlag = 1;
    ShowBattery();
    ResetPowerOffTime();
    gKeyActv = 0;
  }
}

/*******************************************************************************
* FunctionName : ShortcutZoom
* Description  : K3 and K4 held: fit the capture to the screen
* Param        : void 
*******************************************************************************/
// Fit Span (10 ns) starting at Start to the screen
static void ZoomView(u64 Start, u64 Span)
{
  u16 tb;

  for (tb = gItemParamMin[TIMEBASE]; tb < gItemParamMax[TIMEBASE]; tb++)
    if ((u64)SC(tb) * (SHOW_WIDTH / TIME_TO_POINT) >= Span) break;
  if (!AzOn || (gItemParam[TIMEBASE] != AzTb)) AzSaved = gItemParam[TIMEBASE];
  gItemParam[TIMEBASE] = tb;
  AzTb = tb;
  AzOn = 1;
  gLastX_Time = Start;
  gXposiAdd = 0;
  gXposiDec = 0;
  gRunFlag = 1;
  ZC_Scale();
  ShowWindowPrecent();
  memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
  ShowWaveToLCD();
  ShowTimeMarkValue();
  ShowMeasureValue();
  ResetPowerOffTime();
  Beep_mS(50);
}

void ShortcutZoom(void)
{
  if ((~__Bios(KEYnDEV, BITMAP) & KEYSBIT) != (K3_HOLD | K4_HOLD)) return;
  while ((~__Bios(KEYnDEV, BITMAP) & KEYSBIT) != 0);      // wait for release
  gKeyActv = 0;
  if (Item.flag || SubItem.flag || (gTransTimeSum == 0)) return;
  ZoomView(0, gTransTimeSum);
}

/*******************************************************************************
* FunctionName : ShortcutZoomDec
* Description  : K1 and K2 held: fit the decoded frames to the screen
* Param        : void 
*******************************************************************************/
void ShortcutZoomDec(void)
{
  u64 t0, t1, m;

  if ((~__Bios(KEYnDEV, BITMAP) & KEYSBIT) != (K1_HOLD | K2_HOLD)) return;
  while ((~__Bios(KEYnDEV, BITMAP) & KEYSBIT) != 0);      // wait for release
  gKeyActv = 0;
  if (Item.flag || SubItem.flag || (gTransTimeSum == 0)) return;
  if ((gItemParam[INTYPE] == IN_USER) || !FrSpan(&t0, &t1)) return;
  m = (t1 - t0) / 20 + 1;                                 // 5% margin
  ZoomView((t0 > m) ? (t0 - m) : 0, t1 - t0 + 2 * m);
}

/*******************************************************************************
* FunctionName : ShutdownTest
* Description  : Soft power-off test when not unlocked
* Param        : void 
*******************************************************************************/
void ShutdownTest(void)
{
  if (__Bios(SYSINFO, LICENCE) == 0)
  {
    if ((~__Bios(KEYnDEV, BITMAP) & KEYSBIT) == (K2_HOLD | K3_HOLD))
      __Bios(PWRCTRL, DSBL);
  }
  
}

// Easter egg code, entered on the About screen
static const u16 EggCode[8] =
  { K1_ACTp, K1_ACTp, K2_ACTp, K2_ACTp, K3_ACTp, K4_ACTp, K3_ACTp, K4_ACTp };

// Parabolic sine, phase 0..1023, result -r..r
static s16 EggSin(u16 p, s16 r)
{
  s32 v;

  p &= 1023;
  v = (p < 512) ? (s32)p * (512 - p) : -(s32)(p - 512) * (1024 - p);
  return (s16)(v * r / 65536);
}

// Next code position for the released keys k, 8 when the code is complete
static u8 EggStep(u8 pos, u16 k)
{
  if (k == EggCode[pos]) return pos + 1;
  return (k == EggCode[0]) ? 1 : 0;
}

// Draw the curve in the four channel colours, or erase it
static void EggPlot(u16 ph, u8 on)
{
  static const u16 col[4] = { CYN, YEL, PUR, GRN };
  u16 i, t;

  for (i = 0; i < 600; i++)
  {
    t = (u32)i * 1024 / 600;
    Set_Posi(160 + EggSin(3 * t + ph, 130), 112 + EggSin(2 * t, 90));
    Set_Pixel(on ? col[i / 150] : DAR);
  }
}

/*******************************************************************************
* FunctionName : EggRun
* Description  : Drifting Lissajous curve and a line of text for 10 s.
*                Any key ends it.
*******************************************************************************/
static void EggRun(void)
{
  u16 ph = 0, ms = 0, t0, t1;

  Clr_Scrn(DAR);
  Set_Color(DAR, YEL);
  Show_Str6x8(106, 224, PRN, BOLD, (u8 *)"You got rickrolled");
  gKeyActv = 0;
  t0 = *(volatile u16 *)&gmS;
  while ((ms < 10000) && ((*(volatile u16 *)&gKeyActv & Kn_ACTp) == 0))
  {
    EggPlot(ph, 0);
    ph += 12;
    EggPlot(ph, 1);
    Delay_mS(20);
    t1 = *(volatile u16 *)&gmS;
    ms += (t1 + 1000 - t0) % 1000;
    t0 = t1;
  }
  gKeyActv = 0;
}

// Wait for K3/K4, K1+K4 still takes a screenshot.
// With egg set the egg code is watched; once it ran, 1 is returned.
static u8 WaitBack(u8 egg)
{
  u8  pos = 0;
  u16 k;

  gKeyActv = 0;
  for (;;)
  {
    if ((~__Bios(KEYnDEV, BITMAP) & KEYSBIT) == (K1_HOLD | K4_HOLD))
    {
      ShortcutBMP();
      while (~__Bios(KEYnDEV, BITMAP) & KEYSBIT);       // release, so K4 does not exit
      gKeyActv = 0;
    }
    k = *(volatile u16 *)&gKeyActv & Kn_ACTp;
    if (k == 0) continue;
    gKeyActv = 0;
    if (egg) pos = EggStep(pos, k);
    if (pos == 8)
    {
      EggRun();
      return 1;
    }
    if ((k & (K3_ACTp | K4_ACTp)) && (pos < 5)) break;  // K3/K4 in the code do not exit
  }
  gKeyActv = 0;
  return 0;
}


/*******************************************************************************
* FunctionName : AboutStr
* Description  : Copy a BIOS info string (max 20 chars) to Dst, "?" if invalid
*******************************************************************************/
static void AboutStr(u8 *Dst, u32 Ptr)
{
  u8 i = 0;
  const u8 *p = (const u8 *)Ptr;

  if (((Ptr >= 0x08000000) && (Ptr < 0x08080000)) ||
      ((Ptr >= 0x20000000) && (Ptr < 0x20010000)))
  {
    while ((i < 20) && (p[i] >= ' ') && (p[i] < 0x7F))
    {
      Dst[i] = p[i];
      i++;
    }
  }
  if (i == 0) Dst[i++] = '?';
  Dst[i] = 0;
}

static void AboutLine(u8 Row, const char *Label, const u8 *Val)
{
  u16 y = 224 - 13 * Row;

  Set_Color(DAR, CYN_);
  Show_Str6x8(12, y, PRN, THIN, (u8 *)Label);
  Set_Color(DAR, WHT);
  Show_Str6x8(12 + 6 * 9, y, PRN, THIN, (u8 *)Val);
}

// Draw the About screen
static void AboutDraw(void)
{
  u8 s[24], n[12];

  Clr_Scrn(DAR);
  Set_Color(DAR, YEL);
  Show_Str6x8(12, 224, PRN, BOLD, (u8 *)"LA104 About");

  AboutLine(1, "Author   ", (u8 *)"Niel Nielsen");
  AboutLine(2, "Web      ", (u8 *)"sec1.dk");
  AboutLine(3, "Code     ", (u8 *)"github.com/nieldk/LA104");
  AboutLine(4, "Donate   ", (u8 *)"paypal.me/nieldk");

  Set_Color(DAR, YEL);
  Show_Str6x8(12, 224 - 13 * 6, PRN, BOLD, (u8 *)"Hardware");
  AboutStr(s, __Bios(SYSINFO, PRODUCT));
  AboutLine(7, "Product  ", s);
  AboutStr(s, __Bios(SYSINFO, HDW_VER));
  AboutLine(8, "HW rev   ", s);
  AboutStr(s, __Bios(SYSINFO, MCU_TYP));
  AboutLine(9, "MCU      ", s);
  AboutStr(s, __Bios(SYSINFO, DFU_VER));
  AboutLine(10, "DFU      ", s);
  sprintf((char *)n, "%u", (u16)__Bios(SYSINFO, PRDT_SN));
  AboutLine(11, "Serial   ", n);
  sprintf((char *)n, "%u mV", GetBatteryVol());
  AboutLine(12, "Battery  ", n);

  Set_Color(DAR, YEL);
  Show_Str6x8(12, 224 - 13 * 13, PRN, BOLD, (u8 *)"Software");
  AboutLine(14, "Version  ", (u8 *)APP_VER);
  AboutLine(15, "Build    ", (u8 *)(__DATE__ " " __TIME__));

  Set_Color(DAR, GRAY);
  Show_Str6x8(12, 12, PRN, THIN, (u8 *)"K3/K4: back");
}

/*******************************************************************************
* FunctionName : ShowAbout
* Description  : Full screen author, donation, hardware and software info.
*                Returns on K3 or K4.
*******************************************************************************/
void ShowAbout(void)
{
  do
  {
    AboutDraw();
  } while (WaitBack(1));                                // 1: the egg ran, draw again
}

/*******************************************************************************
* FunctionName : ShowSysInfo
* Description  : Full screen device info from the BIOS and the MCU.
*                Returns on K3 or K4.
*******************************************************************************/
void ShowSysInfo(void)
{
  u8  s[32], n[28], i;
  u32 v;
  const u8 *id = (const u8 *)0x1FFFF7E8;                 // STM32F10x 96 bit unique ID

  Clr_Scrn(DAR);
  Set_Color(DAR, YEL);
  Show_Str6x8(12, 224, PRN, BOLD, (u8 *)"LA104 System Info");

  sprintf((char *)n, "%u", (u16)__Bios(SYSINFO, PRDTNUM));
  AboutLine(1, "Prod num ", n);
  AboutStr(s, __Bios(SYSINFO, MANUFAC));
  AboutLine(2, "Vendor   ", s);
  AboutLine(3, "License  ", (u8 *)(__Bios(SYSINFO, LICENCE) ? "yes" : "no"));
  AboutStr(s, __Bios(DISPDEV, STRING));
  AboutLine(4, "LCD      ", s);
  AboutStr(s, __Bios(FPGADEV, STRING));
  AboutLine(5, "FPGA     ", s);
  AboutStr(s, __Bios(U_DISK, STRING));
  AboutLine(6, "Disk     ", s);
  v = (u32)(u16)__Bios(U_DISK, SECTOR) * (u16)__Bios(U_DISK, AMOUNT);
  sprintf((char *)n, "%lu KB", (unsigned long)(v / 1024));
  AboutLine(7, "Capacity ", n);
  sprintf((char *)n, "%u KB", *(volatile const u16 *)0x1FFFF7E0);
  AboutLine(8, "Flash    ", n);
  for (i = 0; i < 12; i++)
  {
    n[2 * i]     = HexCh[id[i] >> 4];
    n[2 * i + 1] = HexCh[id[i] & 15];
  }
  n[24] = 0;
  AboutLine(9, "UID      ", n);
  AboutLine(10, "Ext power", (u8 *)(__Bios(PWRCTRL, VIN_ST) ? "yes" : "no"));

  // FPGA clock path: PA8 is the FPGA clock input
  {
    static const char *mco[8] = { "off", "off", "off", "off", "SYSCLK", "HSI", "HSE", "PLL/2" };
    static const char *pin[4] = { "out PP", "out OD", "AF PP", "AF OD" };
    static const char *inp[4] = { "analog", "float in", "pull in", "reserved" };
    static const u8    spd[4] = { 0, 10, 2, 50 };
    u8 nib = (u8)(GPIOA->CRH & 0xF);
    u16 arr = TIM1->ARR, psc = TIM1->PSC, ccr = TIM1->CCR1;
    u16 mr = TIM1->CCMR1, er = TIM1->CCER, bd = TIM1->BDTR, cr = TIM1->CR1;

    AboutLine(11, "MCO out  ", (u8 *)mco[(RCC->CFGR >> 24) & 7]);
    if (nib & 3) sprintf((char *)n, "%s %uM", pin[nib >> 2], spd[nib & 3]);
    else         sprintf((char *)n, "%s", inp[nib >> 2]);
    AboutLine(12, "PA8 mode ", n);
    sprintf((char *)n, "%s ARR %u PSC %u CCR1 %u", (cr & 1) ? "run" : "off", arr, psc, ccr);
    AboutLine(13, "TIM1     ", n);
    sprintf((char *)n, "CCMR1 %04X CCER %04X", mr, er);
    AboutLine(14, "TIM1 reg ", n);
    sprintf((char *)n, "%lu MHz BDTR %04X", (unsigned long)(SystemCoreClock / 1000000), bd);
    AboutLine(15, "Core clk ", n);
  }

  Set_Color(DAR, GRAY);
  Show_Str6x8(12, 12, PRN, THIN, (u8 *)"K3/K4: back");

  WaitBack(0);
}

#define PG_DEMCR     (*(volatile u32 *)0xE000EDFC)
#define PG_DWT_CTRL  (*(volatile u32 *)0xE0001000)
#define PG_CYCCNT    (*(volatile u32 *)0xE0001004)

/*******************************************************************************
* FunctionName : PgPlay
* Description  : Drive P1 (PB10) and optionally P2 (PB11) from PgBuf, cyc CPU
*                cycles per slot. Timed by the DWT cycle counter.
*******************************************************************************/
static void PgPlay(u16 cyc, u8 two)
{
  u32 tab[4], crh, mask, t, c;
  u16 i;
  volatile u8 w;

  if(PgN == 0) return;
  for(i = 0; i < 4; i++)
  {
    tab[i] = (i & 1) ? (1UL << 10) : (1UL << 26);
    if(two) tab[i] |= (i & 2) ? (1UL << 11) : (1UL << 27);
  }
  PG_DEMCR |= (1UL << 24);                       // enable trace block
  PG_DWT_CTRL |= 1;                              // enable cycle counter
  c = PG_CYCCNT;
  for(w = 0; w < 50; w++) { }
  if(PG_CYCCNT == c) return;                     // counter not running

  mask = (0xFUL << 8) | (two ? (0xFUL << 12) : 0);
  crh = GPIOB->CRH;
  __disable_irq();
  GPIOB->BSRR = tab[PgBuf[0]];                   // first level before enabling outputs
  GPIOB->CRH = (crh & ~mask) | (0x3UL << 8) | (two ? (0x3UL << 12) : 0);
  t = PG_CYCCNT;
  for(i = 0; i < PgN; i++)
  {
    GPIOB->BSRR = tab[PgBuf[i]];
    t += cyc;
    while((int)(PG_CYCCNT - t) < 0) { }
  }
  GPIOB->CRH = crh;
  __enable_irq();
  __Bios(EXT_INF, INIT);                         // pins back to floating input
}

/*******************************************************************************
* FunctionName : RateCap
* Description  : Capture a pulse train from P1 (wired to CH1), 500 slots of 2 us
*                timed by the CPU cycle counter. The sample rate follows from
*                the counts per slot.
* Param        : u32 *r  sample rate in MHz x 100
* Return       : 0 = ok, 1 = no trigger, 2 = too few edges, 3 = unstable
*******************************************************************************/
static u8 RateCap(u32 *r)
{
  u32 d, sum = 0, lo, hi, mid;
  u16 i, j, k = 0, c;
  u8  Buf[4], info = 0;

  memset(gSamplBuf, 0, RECORD_DEPTH * CNTx4K);
  TriConfig();
  FPGA_ReadWrite(SMPL_CLR, 1, 0);
  Delay_mS(2);
  PgN = 0;
  for (i = 0; i < 500; i++) PgAdd((i & 1) ^ 1, 1);
  PgPlay(144, 0);
  for (i = 0; i < 200; i++)                           // wait for the trigger
  {
    info = (u8)(FPGA_ReadWrite(FPGA_INFO, 0, 0) >> 8);
    if (info & FPGA_TRI) break;
    Delay_mS(1);
  }
  if (!(info & FPGA_TRI)) return 1;
  *r = 0;
  for (i = 0; i < 500; i++)                           // same settle as Process
  {
    if (FPGA_ReadWrite(FPGA_INFO, 0, 0) & (FPGA_FULL << 8)) break;
    Delay_mS(1);
  }

  gFullmS = 500;
  i = 0;
  while ((i < RECORD_DEPTH) && gFullmS)               // read as Process does
  {
    d = FPGA_RW_4Byte(MEM_READ, 3, 0);
    Buf[0] = (u8)d;
    Buf[1] = (u8)(d >> 8);
    Buf[2] = (u8)(d >> 16);
    Buf[3] = (u8)(d >> 24);
    if ((Buf[0] & (FPGA_EMPTY | FPGA_FULL)) == (FPGA_EMPTY | FPGA_FULL)) break;
    if (Buf[0] & FPGA_EMPTY) continue;
    if ((Buf[0] & FPGA_FULL) || !(Buf[0] & FPGA_BUSY))
    {
      memcpy(&gSamplBuf[CNTx4K * i], Buf, CNTx4K);
      i++;
      gFullmS = 500;
    }
  }

  *r = i;                                             // edges seen, shown on failure
  if (i < TRI_START_NUM + 20) return 2;
  for (j = TRI_START_NUM + 2; j + 3 < i; j++) k++;    // intervals, skip first and the tail
  lo = 0;                                             // median by bisection, glitches drop out
  hi = 0xFFFFF;
  while (lo < hi)
  {
    mid = (lo + hi) / 2;
    c = 0;
    for (j = TRI_START_NUM + 2; j + 3 < i; j++)
      if (TransformTime(j) <= mid) c++;
    if (c * 2 >= k) hi = mid;
    else            lo = mid + 1;
  }
  c = 0;
  for (j = TRI_START_NUM + 2; j + 3 < i; j++)         // keep intervals within 1/8 of the median
  {
    d = TransformTime(j);
    if ((d + lo / 8 >= lo) && (d <= lo + lo / 8)) { sum += d; c++; }
  }
  if (c * 2 < k)                                      // under half usable
  {
    *r = (lo << 12) | ((k - c > 0xFFF) ? 0xFFF : (k - c));   // median, rejected
    return 3;
  }
  *r = (sum * 50 / c) | ((u32)(k - c) << 16);         // MHz x 100, rejected intervals above
  return 0;
}

static void RateLine(u8 Row, const char *Label, u8 St, u32 r)
{
  u8 n[28];

  if (St == 0) sprintf((char *)n, "%lu.%02lu MHz g%lu", (unsigned long)((r & 0xFFFF) / 100), (unsigned long)((r & 0xFFFF) % 100), (unsigned long)(r >> 16));
  else if (St == 1) sprintf((char *)n, "no trigger");
  else if (St == 2) sprintf((char *)n, "edges %lu", (unsigned long)r);
  else              sprintf((char *)n, "med %lu bad %lu", (unsigned long)(r >> 12), (unsigned long)(r & 0xFFF));
  AboutLine(Row, Label, n);
}

// Set TIM1 (FPGA clock on PA8): CCR1 first when the period shrinks
static void RateArr(u16 arr, u16 ccr)
{
  if (arr < TIM1->ARR) { TIM1->CCR1 = ccr; TIM1->ARR = arr; }
  else                 { TIM1->ARR = arr; TIM1->CCR1 = ccr; }
  TIM1->EGR = 1;                                      // load at once
  Delay_mS(50);                                       // let the FPGA clock settle
}

// Sub menu slot of the sample rate per input type
uc8 gRateSlot[IN_TYPE_NUM] = { 0, 6, 2, 7, 2, 3, 1, 1 };

// Rate codes: count per 60 ns and TIM1 period for 50, 100, 133 MHz
static uc8 RateN[3]   = { 3, 6, 8 };
static uc8 RateArrV[3] = { 7, 3, 2 };

// Rate code the decoder asks for, limited by what its trigger can do
static u8 RateWanted(u8 t)
{
  u8 p;

  if ((t == IN_USER) || (t >= IN_TYPE_NUM)) return 1;
  p = gInputSubParam[t][gRateSlot[t]];
  if (p > 2) p = 1;
  if (t == IN_CAN)                                    // idle width must fit the 16 bit trigger counter
    while ((p > 0) && (10UL * CanBitTime[gInputSubParam[IN_CAN][IN_CAN_RATE]] * RateN[p] / 6 > 0xFFFF)) p--;
  if (t == IN_UART)                                   // slow bauds: lower rate until 10 idle bits fit, else the width is clamped
    while ((p > 0) && (10UL * (1000000 / BaudRate[gInputSubParam[IN_UART][UART_BAUD_RATE]]) * RateN[p] / 6 > 0xFFFF)) p--;
  return p;
}

/*******************************************************************************
* FunctionName : ApplyRate
* Description  : Set the FPGA clock for the sample rate of the selected decoder
* Return       : 1 if the rate changed
*******************************************************************************/
u8 ApplyRate(void)
{
  u8  p = RateWanted(gItemParam[INTYPE]);
  u16 arr = RateArrV[p];

  if ((RateN[p] == gRateN) && (TIM1->ARR == arr)) return 0;
  RateArr(arr, arr / 2 + 1);
  gRateN = RateN[p];
  return 1;
}

/*******************************************************************************
* FunctionName : ShowRateTest
* Description  : Setting menu, sample rate test. K4 measures the rate, K2 also
*                tries a shorter TIM1 period, then puts it back.
*******************************************************************************/
void ShowRateTest(void)
{
  u16 sv[5], a0, c0, a;
  u32 r;
  u8  St, row = 2, ex;
  char lab[12];

  Clr_Scrn(DAR);
  Set_Color(DAR, YEL);
  Show_Str6x8(12, 224, PRN, BOLD, (u8 *)"Sample rate test");
  Set_Color(DAR, WHT);
  Show_Str6x8(12, 198, PRN, THIN, (u8 *)"Wire P1 to CH1.");
  Show_Str6x8(12, 185, PRN, THIN, (u8 *)"K4: measure the sample rate");
  Show_Str6x8(12, 172, PRN, THIN, (u8 *)"K2: also try a shorter FPGA clock");
  Show_Str6x8(12, 159, PRN, THIN, (u8 *)"    period (may stop capture until");
  Show_Str6x8(12, 146, PRN, THIN, (u8 *)"    a power cycle)");
  Show_Str6x8(12,  12, PRN, THIN, (u8 *)"K3: back");

  gKeyActv = 0;
  while ((*(volatile u16 *)&gKeyActv & (K2_ACTp | K3_ACTp | K4_ACTp)) == 0) { }
  ex = (*(volatile u16 *)&gKeyActv & K2_ACTp) ? 1 : 0;
  if (*(volatile u16 *)&gKeyActv & K3_ACTp)
  {
    gKeyActv = 0;
    return;
  }
  gKeyActv = 0;

  a0 = (u16)TIM1->ARR;
  c0 = (u16)TIM1->CCR1;
  if (ex && (!(TIM1->CR1 & 1) || (a0 < 2))) ex = 0;   // TIM1 is not the FPGA clock source

  sv[0] = gItemParam[TRITYPE];
  sv[1] = gItemParam[TRICOND];
  sv[2] = gItemParam[TRIMASK];
  sv[3] = gItemParam[TRIWIDTH];
  sv[4] = WSet;
  gItemParam[TRITYPE] = TRI_DiEQ;                     // CH1 falling edge
  gItemParam[TRICOND] &= 0x00FF;
  gItemParam[TRIMASK] = (gItemParam[TRIMASK] & 0x00FF) | 0x0E00;

  Clr_Scrn(DAR);
  Set_Color(DAR, YEL);
  Show_Str6x8(12, 224, PRN, BOLD, (u8 *)"Sample rate test");
  Set_Color(DAR, GRAY);
  Show_Str6x8(12, 12, PRN, THIN, (u8 *)"Measuring, please wait");

  St = RateCap(&r);
  sprintf(lab, "ARR %-5u", a0);
  RateLine(row++, lab, St, r);
  for (a = a0 - 1; ex && (a >= 1) && (a + 3 >= a0); a--)
  {
    RateArr(a, a / 2 + 1);
    St = RateCap(&r);
    sprintf(lab, "ARR %-5u", a);
    RateLine(row++, lab, St, r);
  }
  if (ex)
  {
    RateArr(a0, c0);                                  // back to the original clock
    St = RateCap(&r);
    RateLine(row++, "Restored ", St, r);
  }

  gItemParam[TRITYPE]  = sv[0];
  gItemParam[TRICOND]  = sv[1];
  gItemParam[TRIMASK]  = sv[2];
  gItemParam[TRIWIDTH] = sv[3];
  WSet = sv[4];

  Set_Color(DAR, GRAY);
  Show_Str6x8(12, 12, PRN, THIN, (u8 *)"K3/K4: back              ");
  WaitBack(0);
}

/*******************************************************************************
* FunctionName : PIO_SendData
* Description  : Send data on the programmable IO port
* Param        : u8 Type Protocol type: EXT_SPI/EXT_UART/EXT_I2C
*******************************************************************************/
void PIO_SendData(u8 Type)
{
#define STRLEN  8
  
  u8 Buf[20] = { 0 };
  
  switch (Type)
  {
  case OUT_SPI:
    memcpy(Buf, "LA104SPI", STRLEN);
    ProgmIO_SPIWr(STRLEN, Buf);
    break;
  case OUT_I2C:
    PgI2cPre();
    PgI2cWr(0x01, 0x00, 0x04);
    PgI2cWr(0x10, 0x22, 0x33);
    PgPlay(PG_CYC_I2C, 1);
    break;
  case OUT_UART:
    memcpy(Buf, "LA104UART", 9);
    PgUart(Buf, 9);
    PgPlay(720000 / BaudRate[gOutSubParam[OUT_UART][0]], 0);   // 72 MHz cycles per bit
    break;
    
  case OUT_CAN:
    memcpy(Buf, "LA104", 5);
    PgCan(0x123, Buf, 5);                        // ID 0x123, 500 kbit/s, no ACK
    PgPlay(PG_CYC_CAN, 0);
    break;
  case OUT_DMX:
    Buf[0] = 0x00;                               // start code
    Buf[1] = 0x01;
    Buf[2] = 0x80;
    Buf[3] = 0xFF;
    PgDmx(Buf, 4);
    PgPlay(PG_CYC_DMX, 0);
    break;
  case OUT_USB:
    PgUsb();                                     // low speed SOF, SETUP, DATA0, ACK
    PgPlay(PG_CYC_USB, 1);
    break;
  case OUT_SWD:
    PgSwd();                                     // resets, IDCODE read
    PgPlay(PG_CYC_SWD, 1);
    break;
    
  default:
    break;
  }
  
}

/*******************************************************************************
* FunctionName : PIO_PWM_SetFreq
* Description  : PIO_PWMFrequency setting
* Param        : u8 Channel 
* Param        : u16 Psc 
* Param        : u16 Arr 
*******************************************************************************/
void PIO_PWM_SetFreq(u8 Channel, u16 Psc, u16 Arr)
{
  if (Channel == PWM1)
  {
    __Bios(EXT_PWM, PWM1_PSC + Psc);
    __Bios(EXT_PWM, PWM1_ARR + Arr);
  } else if (Channel == PWM2)
  {
    __Bios(EXT_PWM, PWM2_PSC + Psc);
    __Bios(EXT_PWM, PWM2_ARR + Arr);
  }
}

/*******************************************************************************
* FunctionName : PIO_PWM_SetDuty
* Description  : PIO_PWMDuty cycle setting
* Param        : u8  Channel Channel
* Param        : u8  Num     Channel number
* Param        : u16 Duty    Duty cycle value
*******************************************************************************/
void PIO_PWM_SetDuty(u8 Channel, u8 Num, u16 Duty)
{
  if (Channel == PWM1)
  {
    if (Num == PWM_NUM1)      __Bios(EXT_PWM, PWM1_DUTY1 + Duty);
    else if (Num == PWM_NUM2) __Bios(EXT_PWM, PWM1_DUTY2 + Duty);
  } else if (Channel == PWM2)
  {
    if (Num == PWM_NUM1)      __Bios(EXT_PWM, PWM2_DUTY1 + Duty);
    else if (Num == PWM_NUM2) __Bios(EXT_PWM, PWM2_DUTY2 + Duty);
  }
}

/*******************************************************************************
* FunctionName : PIO_PWM_Ctrl
* Description  : PIO_PWMEnable control 
* Param        : u8 Channel  PWM1/PWM2
* Param        : u8 Status   ENBL/DSBL
*******************************************************************************/
void PIO_PWM_Ctrl(u8 Channel, u8 Status)
{
  if (Channel == PWM1)
  {
    if (Status == ENBL) __Bios(EXT_PWM, PWM1_CTRL + ENBL);
    else              __Bios(EXT_PWM, PWM1_CTRL + DSBL);
  } else if (Channel == PWM2)
  {
    if (Status == ENBL) __Bios(EXT_PWM, PWM2_CTRL + ENBL);
    else              __Bios(EXT_PWM, PWM2_CTRL + DSBL);
  }
}

/*******************************************************************************
* FunctionName : PIO_AllDisable
* Description  : Turn off all programmable port outputs
* Param        : void 
*******************************************************************************/
void PIO_AllDisable(void)
{
  __Bios(EXT_INP, INIT);
}

/*******************************************************************************
* FunctionName : PIO_Init
* Description  : Programmable IO port type init
* Param        : u8 Type 
*******************************************************************************/
void PIO_Init(u8 Type)
{
  u8 FreqNum = 0;
  
  switch (Type)
  {
  case OUT_PWM:
    __Bios(EXT_PWM, INIT);
    
    FreqNum = gOutSubParam[OUT_PWM][PWM1_FREQ];
    PIO_PWM_Ctrl(PWM1, gOutSubParam[OUT_PWM][PWM1_EN]);
    PIO_PWM_SetFreq(PWM1, OUT_PSC[FreqNum], OUT_ARR[FreqNum]);
    PIO_PWM_SetDuty(PWM1, PWM_NUM1, (OUT_ARR[FreqNum]) * gOutSubParam[OUT_PWM][PWM1_DUT1] / 10);
    PIO_PWM_SetDuty(PWM1, PWM_NUM2, (OUT_ARR[FreqNum]) * gOutSubParam[OUT_PWM][PWM1_DUT2] / 10);
    
    FreqNum = gOutSubParam[OUT_PWM][PWM2_FREQ];
    PIO_PWM_Ctrl(PWM2, gOutSubParam[OUT_PWM][PWM2_EN]);
    PIO_PWM_SetFreq(PWM2, OUT_PSC[FreqNum], OUT_ARR[FreqNum]);
    PIO_PWM_SetDuty(PWM2, PWM_NUM1, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM2_DUT1] / 10);
    PIO_PWM_SetDuty(PWM2, PWM_NUM2, (OUT_ARR[FreqNum] + 1) * gOutSubParam[OUT_PWM][PWM2_DUT2] / 10);
    
    break;
  case OUT_SPI:
    __Bios(EXT_SPI, INIT);
    break;
  case OUT_I2C:
    __Bios(EXT_I2C, INIT);
    break;
  case OUT_UART:
    __Bios(EXT_UART, INIT);
    break;
  case OUT_CAN:
  case OUT_DMX:
  case OUT_USB:
  case OUT_SWD:
    __Bios(EXT_INF, INIT);
    break;
  default:
    break;
  }
}

/*******************************************************************************
* FunctionName : KeyQuickAct
* Description  : Key shortcuts for modifying wheels when not in menus
* Param        : void 
*******************************************************************************/
u8 KeyQuickAct(void)
{
  /*
  * Handle holding K3 or K4 and using the wheels
  * K3 will let A adjust X pos and B adjust time base
  * and K4 will adjust the two time markers T1 / T2
  */
  u8 brk =0;
  if((READ_KEY == K3_HOLD))
  {  
    if ((gKeyActv & ENCD_1n)){
      gXposiDec = 1;     
    }else if ((gKeyActv & ENCD_1p)){
      gXposiAdd = 1;     
    } else if ((gKeyActv & ENCD_2p)){
      if(gItemParam[(u16)TIMEBASE + TB_TB] < gItemParamMax[(u16)TIMEBASE + TB_TB])
      {
        gItemParam[(u16)TIMEBASE + TB_TB] += (u16)(gItemParamStep[(u16)TIMEBASE + TB_TB]);
      }  
    } else if ((gKeyActv & ENCD_2n)){
      if(gItemParam[(u16)TIMEBASE + TB_TB] > gItemParamMin[(u16)TIMEBASE + TB_TB])
      {
        gItemParam[(u16)TIMEBASE + TB_TB] -= (u16)(gItemParamStep[(u16)TIMEBASE + TB_TB]);
      }  
    } 
    else 
      return 1;
    
    ZC_Scale();
    ShowWindowPrecent();    
    memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
    ShowWaveToLCD();
    ShowTimeMarkValue();
    ShowMeasureValue();
    ResetPowerOffTime();
    gKeyActv = 0;
    return 1;    
  }
  
  if ((READ_KEY == K4_HOLD) && (gKeyActv & ENCD_2p))
  {
    while (READ_KEY == K4_HOLD && brk==0)
    {
      if (gItemIndexNum[TIME_SET] == TB_T1)
      {
        if ((gItemParam[T1POSI] + gItemParamStep[T1POSI]) < gItemParam[T2POSI])
        {
          gItemParam[T1POSI] = gItemParam[T1POSI] + gItemParamStep[T1POSI];
        } else
        {
          gItemParam[T1POSI] =  gItemParam[T2POSI];
          brk=1;
        }
      } else if (gItemIndexNum[TIME_SET] == TB_T2)
      {
        if (gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] < gItemParamMax[TIMEBASE + gItemIndexNum[TIME_SET]])
        {
          gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] =
            gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] + gItemParamStep[TIMEBASE + gItemIndexNum[TIME_SET]];
        }
        else
          brk=1;
      } else if (gItemIndexNum[TIME_SET] == TB_X)
      {
        gXposiAdd = 1;
        ZC_Scale();
        ShowWindowPrecent();
      }
      
      memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
      ShowWaveToLCD();
    }
    Delay_mS(30);
    ShowTimeMarkValue();
    ShowMeasureValue();
    ResetPowerOffTime();
    gKeyActv = 0;
    return 1;
  } else if ((READ_KEY == K4_HOLD) && (gKeyActv & ENCD_2n))
  {
    while (READ_KEY == K4_HOLD && brk==0)
    {
      if (gItemIndexNum[TIME_SET] == TB_T2)
      {
        if ((gItemParam[T2POSI] - gItemParamStep[T2POSI]) >= gItemParam[T1POSI])
        {
          gItemParam[T2POSI] = gItemParam[T2POSI] - gItemParamStep[T2POSI];
        } else
        {
          gItemParam[T2POSI] = gItemParam[T1POSI];
          brk=1;
        }
      } else if (gItemIndexNum[TIME_SET] == TB_T1)
      {
        if (gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] > gItemParamMin[TIMEBASE + gItemIndexNum[TIME_SET]])
        {
          gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] =
            gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] - gItemParamStep[TIMEBASE + gItemIndexNum[TIME_SET]];
        }
        else {
          brk=1;
        }
      } else if (gItemIndexNum[TIME_SET] == TB_X)
      {
        gXposiDec = 1;
        ZC_Scale();
        ShowWindowPrecent();
      }
      
      memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
      ShowWaveToLCD();
    }
    Delay_mS(30);
    ShowTimeMarkValue();
    ShowMeasureValue();
    ResetPowerOffTime();
    gKeyActv = 0;
    return 1;
  }
  return 0;
}

