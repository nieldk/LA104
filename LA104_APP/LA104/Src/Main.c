/**********************(C) COPYRIGHT 2017 e-Design Co.,Ltd.*********************
* FileName    : Main.c
* Description : 
* Author      : SNAKE
* History     : 
*              Beta 1.04  Save BMP pictures as 16-bit instead of 4-bit
*              APP V1.01  Soft power-off test
*              APP V1.02   Fix the SPI parse format
*              APP V1.03   uartWhen parsing, clear the previous parse data
*******************************************************************************/
#include "MyDefine.h"
#include "Logo.h"

#if LOGO_W > LCDCOL || LOGO_H > LCDROW - LOGO_Y
#error Logo does not fit above the text
#endif

void Hardware_Init(void);
void Show_Logo(u16 x, u16 y);
void Show_Startup_Info(void);
void FPGA_Startup_Wave(void);
void Set_SysParam(void);

//===============================APPVersion ======================================
u8   APP_VERSION[] = APP_VER " " __DATE__;


/*******************************************************************************
* FunctionName : main
* Description  : Program entry
*******************************************************************************/
void main(void)
{
  u8  M_Flag = 0;
  u8  File_ST = 0;
  
  Hardware_Init();                             // Hardware init
  Show_Startup_Info();                         // Startup info
  ReadParameter();                             // Read the system parameters
  Clr_Scrn(BLK);                               // Clear the screen
  FPGA_Startup_Wave();
  Set_SysParam();
  ShowAllMenu();
  File_Num();                                  // Read the file number
  
  while(1)
  {
    ShutdownTest();                            // Soft power-off test
    ShortcutBMP();                             // K1and K4 quick screenshot
    ShortcutZoom();                            // K3 + K4: fit capture
    ShortcutZoomDec();                         // K1 + K2: fit decoded frames
    u8 skip =0;
    // If we are on the main menu bar
    // Call the code to handle the ALT functions of the wheels on 
    if(Menu.flag)
      skip=KeyQuickAct();                       //Wheel Alt function handler
    if(skip==0)
      if(gKeyActv)
      {
        switch(gKeyActv)
        {
        case K1_ACTp:// Start capture button 
          gKeyActv = 0;
          {
            Menu.flag = 1;
            Item.flag = 0;
            SubItem.flag = 0;
            Process();// Run the sampler engine until a trigger is found 
            ShowSmplStatus(STOP);
            if(gBeepFlag)
            {
              gBeepFlag = 0;
              Beep_mS(50);
            }
          }
          break;
          
        case K2_ACTp:
          if(Menu.flag)
          {
            ShowPopItem(Menu.index);
            Menu.flag = 0;
            Item.flag = 1;
          }
          else if(Item.flag)
          {
            if(Menu.index == IN_TYPE)
            {
              if(gItemParam[INTYPE]!=IN_USER)
              {
                ShowSubItem(Menu.index, gItemIndexNum[Menu.index]);
                Item.flag = 0;
                SubItem.flag = 1;
              }
            }
            else if(Menu.index == OUT_TYPE)
            {
              if((gItemParam[OUTTYPE] == OUT_PWM) || (gItemParam[OUTTYPE] == OUT_UART))
              {
                ShowSubItem(Menu.index, gItemIndexNum[Menu.index]);
                Item.flag = 0;
                SubItem.flag = 1;
              }
            }
          }
          break;
          
        case K3_ACTp: // ESC Button
          
          if(Item.flag)
          {
            if(Menu.index == TIME_SET)gRunFlag = 1; // TimeSet Refresh the waveform on exit
            Menu.flag = 1;
            Item.flag = 0;
            M_Flag = 1;
          }
          else if(SubItem.flag)
          {
            AnalyzeFrame(gItemParam[INTYPE]);       // Refresh the analysis on protocol submenu exit
            memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
            ShowWaveToLCD();
            Menu.flag = 1;
            ShowPopItem(Menu.index);
            SubItem.flag = 0;
            Item.flag = 1;
            Menu.flag = 0;
          }
          else
          {
            Menu.flag = 1;
            Item.flag = 0;
            M_Flag = 1;
          }
          break;
          
        case K4_ACTp: // OK Button
          if(Item.flag)
          {
            if(Menu.index == TRIGGER)
            {
              // TriCondSubmenu
              if((gItemIndexNum[TRIGGER] == 1) && ((gItemParam[TRICOND] & 0x00FF) != 0) && ((gItemParam[TRICOND] & 0x00FF) != 5))
              {
                if((gItemParam[TRICOND] >> (8 + (gItemParam[TRICOND] & 0x00FF) - 1)) & 0x01)
                  // Set to 0
                  gItemParam[TRICOND] = gItemParam[TRICOND] & (~(0x01 << (8 + (gItemParam[TRICOND] & 0x00FF) - 1)));
                else
                  // Set to 1
                  gItemParam[TRICOND] = gItemParam[TRICOND] | (0x01 << (8 + (gItemParam[TRICOND] & 0x00FF) - 1));
              }
              // TriMaskSubmenu
              else if((gItemIndexNum[TRIGGER] == 2) && ((gItemParam[TRIMASK] & 0x00FF) != 0) && ((gItemParam[TRIMASK] & 0x00FF) != 5))
              {
                if((gItemParam[TRIMASK] >> (8 + (gItemParam[TRIMASK] & 0x00FF) - 1)) & 0x01)
                  // Set to 0
                  gItemParam[TRIMASK] = gItemParam[TRIMASK] & (~(0x01 << (8 + (gItemParam[TRIMASK] & 0x00FF) - 1)));
                else
                  // Set to 1
                  gItemParam[TRIMASK] = gItemParam[TRIMASK] | (0x01 << (8 + (gItemParam[TRIMASK] & 0x00FF) - 1));
              }
            }
            else if(Menu.index == OUT_TYPE)
            {
              PIO_SendData(gItemParam[OUTTYPE]);
            }
            else if(Menu.index == FILE_CTRL)
            {
              if(gItemIndexNum[FILE_CTRL] == FILE_SETLOAD)
              {
                Clear_File_ICO(SAVE_ICO_X0, SAVE_ICO_Y0);
                File_ST = Load_Set(gItemParam[LOADSET]);
                if(File_ST == OK)
                {
                  Set_SysParam();
                  M_Flag = 1;
                  ShowAllMenu();
                }
                DispFileInfo(File_ST);
                gBatFlag = 1;
                ShowBattery();
              }
              else if((gItemIndexNum[FILE_CTRL] <= FILE_DEC) || (gItemIndexNum[FILE_CTRL] == FILE_SETSAVE) || (gItemIndexNum[FILE_CTRL] == FILE_SR))  // AutoSave has no action
              {
                Clear_File_ICO(SAVE_ICO_X0, SAVE_ICO_Y0);
                if(gItemIndexNum[FILE_CTRL] == BMP)       File_ST = Save_Bmp(gItemParam[SAVEBMP]);
                else if(gItemIndexNum[FILE_CTRL] == CSV)  File_ST = Save_Csv(gItemParam[SAVECSV]);
                else if(gItemIndexNum[FILE_CTRL] == VCD)  File_ST = Save_Vcd(gItemParam[SAVEVCD]);
                else if(gItemIndexNum[FILE_CTRL] == FILE_SETSAVE) File_ST = Save_Set(gItemParam[SAVESET]);
                else if(gItemIndexNum[FILE_CTRL] == FILE_SR) File_ST = Save_Sr(gItemParam[SAVESR]);
                else                                      File_ST = Save_Dec(gItemParam[SAVEDEC]);
                DispFileInfo(File_ST);
                gBatFlag = 1;
                ShowBattery();
              }
            }
            else if(Menu.index == SETTING)
            {
              if(gItemIndexNum[SETTING] == SAVEPARAM)
              {
                File_ST = SaveParameter();
              }
              else if(gItemIndexNum[SETTING] == RSTPARAM)
              {
                M_Flag = 1;
                RestoreParameter();
                File_ST = SaveParameter();
                gBatFlag = 1;
                ShowAllMenu();
              }
              else if(gItemIndexNum[SETTING] == ABOUT_ITEM)
              {
                ShowAbout();
                M_Flag = 1;
                gBatFlag = 1;
                ShowAllMenu();
              }
              else if(gItemIndexNum[SETTING] == SYSINFO_ITEM)
              {
                ShowSysInfo();
                M_Flag = 1;
                gBatFlag = 1;
                ShowAllMenu();
              }
              else if(gItemIndexNum[SETTING] == RATE_ITEM)
              {
                ShowRateTest();
                M_Flag = 1;
                gBatFlag = 1;
                ShowAllMenu();
              }
              if(gItemIndexNum[SETTING]<=RSTPARAM)
              {
                DispFileInfo(File_ST);
                gBatFlag = 1;
                ShowBattery();
              }  
            }
          }
          else if(Menu.flag)                // In the main menu, switch the time option
          {
            if(gItemIndexNum[TIME_SET] < gItemMaxNum[TIME_SET])
            {
              gItemIndexNum[TIME_SET]++;
            }
            else
            {
              gItemIndexNum[TIME_SET] = 0;
            }
          }
          break;
        case ENCD_2p: // Up on the B wheel
          if(Menu.flag) // If on the menu bar
          {          
            //Modify the last item selected on the time menu
            //But also dont let T1 exceed T2
            if(gItemIndexNum[TIME_SET] != TB_T1 || ((gItemParam[T1POSI] + gItemParamStep[T1POSI]) < gItemParam[T2POSI])){
              
              if(gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] < gItemParamMax[TIMEBASE + gItemIndexNum[TIME_SET]])
              {
                gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] =
                  gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] + gItemParamStep[TIMEBASE + gItemIndexNum[TIME_SET]];
              }
            }
            else {
              //T1 is limited
              gItemParam[T1POSI] =  gItemParam[T2POSI];
            }
            
            
            if(gItemIndexNum[TIME_SET] == TB_TB)
            {
              ZC_Scale();
            }
            else if(gItemIndexNum[TIME_SET] == TB_ZC) 
            {
              gTimeBase = gItemParam[TIMEBASE];
              memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
              ShowWaveToLCD();
            }
            else if(gItemIndexNum[TIME_SET] == TB_X) 
            {
              gXposiAdd = 1;
              ZC_Scale();
            }
            else
            {
              memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
              ShowWaveToLCD();
            }
          }
          else if(Item.flag)                  
          {
            if(gItemIndexNum[Menu.index] > 0)
            {
              gItemIndexNum[Menu.index]--;
            }
          }
          else if(SubItem.flag)         
          {
            switch(Menu.index)
            {
            case IN_TYPE:
              if(INPUT_SUB_INDEX_NUM > 0)
              {
                INPUT_SUB_INDEX_NUM--;
              }
              break;
            case OUT_TYPE:
              if(OUT_SUB_INDEX_NUM > 0)
              {
                OUT_SUB_INDEX_NUM--;
              }
              break;
            }  
          }
          
          break;
        case ENCD_2n: // Down on thr right scroll wheel
          if(Menu.flag) // If on the menu bar srolls
          {
            
            //Otherise s we are not in a menu, change the last selected item from the time menu
            //But only if its above the minimum
            if(gItemIndexNum[TIME_SET] != TB_T2 || ((gItemParam[T2POSI] - gItemParamStep[T2POSI]) >= gItemParam[T1POSI])) {
              if(gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] > gItemParamMin[TIMEBASE + gItemIndexNum[TIME_SET]])                           {
                gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] =
                  gItemParam[TIMEBASE + gItemIndexNum[TIME_SET]] - gItemParamStep[TIMEBASE + gItemIndexNum[TIME_SET]];
              }
            }
            else {
              //Do not let T2 < T1
              gItemParam[T2POSI] = gItemParam[T1POSI];
            }                    
            
            if(gItemIndexNum[TIME_SET] == TB_TB)
            {
              ZC_Scale(); // redraw with new Z scale as sampling time has changed
            }
            else if(gItemIndexNum[TIME_SET] == TB_ZC) 
            {
              gTimeBase = gItemParam[TIMEBASE];
              memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
              ShowWaveToLCD();
            }
            else if(gItemIndexNum[TIME_SET] == TB_X) 
            {
              gXposiDec = 1;
              ZC_Scale();
            }
            else
            {
              memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
              ShowWaveToLCD();
            }
          }
          else if(Item.flag) // If in a menu, move up and down the list [UP]
          {
            if(gItemIndexNum[Menu.index] < gItemMaxNum[Menu.index])
            {
              gItemIndexNum[Menu.index]++;
            }
          }
          else if(SubItem.flag)    //   
          {
            switch(Menu.index)
            {
            case IN_TYPE:
              if(INPUT_SUB_INDEX_NUM < INPUT_SUB_MAX_NUM)
              {
                INPUT_SUB_INDEX_NUM++;
              }
              break;
            case OUT_TYPE:
              if(OUT_SUB_INDEX_NUM < OUT_SUB_MAX_NUM)
              {
                OUT_SUB_INDEX_NUM++;
              }
              break;
            }
          }
          
          break;
          
        case ENCD_1n: // Left
          if(Menu.flag)
          {
            if(Menu.index > 0) Menu.index--;
          }
          else if(Item.flag)
          {
            if((Menu.index == TIME_SET) && (gItemIndexNum[TIME_SET] == TB_X))
            {
              gXposiDec = 1;
              UpdateXposiTime();
              ShowScaleRuleTime(RULE_X, RULE_Y, SHOW_WIDTH, gItemParam[TIMEBASE]);
            }
            else if((Menu.index == TIME_SET) && (gItemIndexNum[TIME_SET] == TB_T1))
            {
              if((gItemParam[I_INDEX] - gItemParamStep[I_INDEX]) >= gItemParamMin[I_INDEX])
              {
                gItemParam[I_INDEX] = gItemParam[I_INDEX] - gItemParamStep[I_INDEX];
              }
              else
              {
                gItemParam[I_INDEX] = gItemParamMin[I_INDEX];
              }
              while(READ_KEY == K4_HOLD)
              {
                if((gItemParam[I_INDEX] - gItemParamStep[I_INDEX]) >= gItemParamMin[I_INDEX])
                {
                  gItemParam[I_INDEX] = gItemParam[I_INDEX] - gItemParamStep[I_INDEX];
                }
                else
                {
                  gItemParam[I_INDEX] = gItemParamMin[I_INDEX];
                }
                ShowPopItem(Menu.index);
              }
            }
            else if((Menu.index == TIME_SET) && (gItemIndexNum[TIME_SET] == TB_T2))
            {
              if((gItemParam[I_INDEX] - gItemParamStep[I_INDEX]) >= gItemParam[T1POSI])
              {
                gItemParam[I_INDEX] = gItemParam[I_INDEX] - gItemParamStep[I_INDEX];
              }
              else
              {
                gItemParam[I_INDEX] = gItemParam[T1POSI];
              }
              while(READ_KEY == K4_HOLD)
              {
                if((gItemParam[I_INDEX] - gItemParamStep[I_INDEX]) >= gItemParam[T1POSI])
                {
                  gItemParam[I_INDEX] = gItemParam[I_INDEX] - gItemParamStep[I_INDEX];
                }
                else
                {
                  gItemParam[I_INDEX] = gItemParam[T1POSI];
                }
                ShowPopItem(Menu.index);
              }
            }
            else if((Menu.index == TRIGGER) && ((gItemIndexNum[TRIGGER] == 1) || (gItemIndexNum[TRIGGER] == 2)))
            {
              if((gItemParam[I_INDEX] & 0x00FF) > gItemParamMin[I_INDEX])
              {
                gItemParam[I_INDEX] = gItemParam[I_INDEX] - gItemParamStep[I_INDEX];
              }
            }
            else
            {
              if((gItemParam[I_INDEX] - gItemParamStep[I_INDEX]) >= gItemParamMin[I_INDEX])
              {
                gItemParam[I_INDEX] = gItemParam[I_INDEX] - gItemParamStep[I_INDEX];
              }
              else
              {
                gItemParam[I_INDEX] = gItemParamMin[I_INDEX];
              }
            }
            
            if(Menu.index == OUT_TYPE) PIO_Init(gItemParam[OUTTYPE]);
            if(Menu.index == IN_TYPE) DefaultTir(gItemParam[INTYPE]);
          }
          else if(SubItem.flag)                
          {
            if((Menu.index == IN_TYPE) && (gItemIndexNum[IN_TYPE] == 0))
            {
              if(INPUT_SUB_PARAM > INPUT_SUB_PARAM_MIN)
              {
                INPUT_SUB_PARAM--;
                DefaultTir(gItemParam[INTYPE]);
              }
            }
            else if(Menu.index == OUT_TYPE)
            {
              if(OUT_SUB_PARAM > OUT_SUB_PARAM_MIN)
              {
                OUT_SUB_PARAM--;
              }
            }
          }
          
          break;
        case ENCD_1p: // Right
          if(Menu.flag)
          {
            if(Menu.index < Menu.total) Menu.index++;
          }
          else if(Item.flag)
          {
            if((Menu.index == TIME_SET) && (gItemIndexNum[TIME_SET] == TB_X))
            {
              gXposiAdd = 1;
              UpdateXposiTime();
              ShowScaleRuleTime(RULE_X, RULE_Y, SHOW_WIDTH, gItemParam[TIMEBASE]);
            }
            else if((Menu.index == TIME_SET) && (gItemIndexNum[TIME_SET] == TB_T1))
            {
              if((gItemParam[I_INDEX] + gItemParamStep[I_INDEX]) < gItemParam[T2POSI])
              {
                gItemParam[I_INDEX] = gItemParam[I_INDEX] + gItemParamStep[I_INDEX];
              }
              else
              {
                gItemParam[I_INDEX] =  gItemParam[T2POSI];
              }
              while(READ_KEY == K4_HOLD)
              {
                if((gItemParam[I_INDEX] + gItemParamStep[I_INDEX]) < gItemParam[T2POSI])
                {
                  gItemParam[I_INDEX] = gItemParam[I_INDEX] + gItemParamStep[I_INDEX];
                }
                else
                {
                  gItemParam[I_INDEX] =  gItemParam[T2POSI];
                }
                ShowPopItem(Menu.index);
              }
            }
            else if((Menu.index == TIME_SET) && (gItemIndexNum[TIME_SET] == TB_T2))
            {
              if((gItemParam[I_INDEX] + gItemParamStep[I_INDEX]) < gItemParamMax[I_INDEX])
              {
                gItemParam[I_INDEX] = gItemParam[I_INDEX] + gItemParamStep[I_INDEX];
              }
              else
              {
                gItemParam[I_INDEX] =  gItemParamMax[I_INDEX];
              }
              while(READ_KEY == K4_HOLD)
              {
                if((gItemParam[I_INDEX] + gItemParamStep[I_INDEX]) < gItemParamMax[I_INDEX])
                {
                  gItemParam[I_INDEX] = gItemParam[I_INDEX] + gItemParamStep[I_INDEX];
                }
                else
                {
                  gItemParam[I_INDEX] =  gItemParamMax[I_INDEX];
                }
                ShowPopItem(Menu.index);
              }
            }
            else if((Menu.index == TRIGGER) && ((gItemIndexNum[TRIGGER] == 1) || (gItemIndexNum[TRIGGER] == 2)))
            {
              if((gItemParam[I_INDEX] & 0x00FF) < gItemParamMax[I_INDEX])
              {
                gItemParam[I_INDEX] = gItemParam[I_INDEX] + gItemParamStep[I_INDEX];
              }
            }
            else
            {
              if((gItemParam[I_INDEX] + gItemParamStep[I_INDEX]) < gItemParamMax[I_INDEX])
              {
                gItemParam[I_INDEX] = gItemParam[I_INDEX] + gItemParamStep[I_INDEX];
              }
              else
              {
                gItemParam[I_INDEX] =  gItemParamMax[I_INDEX];
              }
            }
            if(Menu.index == OUT_TYPE) PIO_Init(gItemParam[OUTTYPE]);
            if(Menu.index == IN_TYPE) DefaultTir(gItemParam[INTYPE]);
          }
          else if(SubItem.flag)               
          {
            if((Menu.index == IN_TYPE) && (gItemIndexNum[IN_TYPE] == 0))
            {
              if(INPUT_SUB_PARAM < INPUT_SUB_PARAM_MAX)
              {
                INPUT_SUB_PARAM++;
                DefaultTir(gItemParam[INTYPE]);
              }
            }
            else if(Menu.index == OUT_TYPE)
            {
              if(OUT_SUB_PARAM < OUT_SUB_PARAM_MAX)
              {
                OUT_SUB_PARAM++;
              }
            }
          }
          break;
        }
        //          if(gKeyActv != K1_ACTp) Beep_mS(50);
        if(gKeyActv & 0xF0F0) Beep_mS(50);  // Been on button release or wheel move 
        
        ShowTopTitle();
        if(Item.flag && (gKeyActv != K1_ACTn)) ShowPopItem(Menu.index);
        if(SubItem.flag)                    // Show the submenu options
        {
          ShowSubItem(Menu.index, gItemIndexNum[Menu.index]);
        }
        HW_Ctrl(Menu.index, gItemIndexNum[Menu.index]);
        ShowWindowPrecent();
        if(Menu.index == TIME_SET) ShowTimeBaseStr();
        ShowTimeMarkValue();
        ShowMeasureValue();
        ResetPowerOffTime();
        gKeyActv = 0;
      }
    //===================Test==========================
    if(M_Flag)  //No FPGA display refresh in the submenu state
    {
      M_Flag = 0;
      memcpy(gLCD_Buf, gLCD_Backup, LCD_BUF_WIDTH);
      ShowWaveToLCD();
      if(Menu.index == TIME_SET)
      {
        ZC_Scale();
      }
    }
    StandbyAndPowerOff();
    ShowBattery();
  }
}

/*******************************************************************************
* FunctionName : Hardware_Init
* Description  : Hardware init
* Param        : void 
*******************************************************************************/
void Hardware_Init(void)
{
  __Bios(PWRCTRL, INIT);        // Power device init setup
  __Bios(KEYnDEV, INIT);        // Key input device init setup
  __Bios(NIVCPTR, 0x8000);      // Interrupt vector base = 0x0000
  //  __Bios(SYSTICK, 1000);        // Set the tick interrupt interval = 1000 uS
  SysTick_Config(SystemCoreClock / 1000);
  __Bios(BUZZDEV, INIT);        // Buzzer init setup, the SI2302 gets hot if not initialized
  __Bios(BUZZDEV, 50);
  Beep_mS(100);
  __Bios(FLSHDEV, INIT);        // SPIDisk init setup
  __Bios(USBDEV, INIT);         // USBInit
  DiskConfig();                 // File system init
  __Bios(IN_PORT, INIT);        // DACPort init
  //  __Bios(IN_PORT, 3000);        // 3V
  __Bios(IN_PORT, gItemParam[THRESHOLD]*100);
  
}

/*******************************************************************************
* FunctionName : Show_Logo
* Description  : Draw the splash logo
* Param        : u16 x, u16 y  Bottom left corner
*******************************************************************************/
void Show_Logo(u16 x, u16 y)
{
  u16 i, j;

  for(i = 0; i < LOGO_W; i++)
  {
    Set_Posi(x + i, y);
    for(j = 0; j < LOGO_H; j++) Set_Pixel(gLogo[(LOGO_H - 1 - j) * LOGO_W + i]);
  }
}

/*******************************************************************************
* FunctionName : Show_Startup_Info
* Description  : Show the startup message page
* Param        : void 
*******************************************************************************/
void Show_Startup_Info(void)
{
  Clr_Scrn(BLK);                                 // removes the system firmware logo
  Show_Logo((LCDCOL - LOGO_W) / 2, LOGO_Y);
  Disp_Str8x14(80, 120, WHT,  BLK, PRN, "LA104 Logic Analyzer");
  Disp_Str8x14(88, 104, CYN_, BLK, PRN, "Phreakbyte edition");
  Disp_Str8x14(88,  88, WHT,  BLK, PRN, APP_VERSION);
  Disp_Str8x14(64,  72, GRAY, BLK, PRN, "github.com/nieldk/LA104");
  Disp_Str8x14(8*8, 56, WHT,  BLK, PRN, "Boot: ");
  for(u8 i = 0; i < 15; i++){                    // 15 x 100 ms: splash stays 1.5 s
    Disp_Str8x14(8*8+8*6 + (i*8),56,WHT,BLK,PRN,".");
    Delay_mS(100);
  }
  if(__Bios(FPGADEV, DONE) == 0) while(1){}       // FPGA configuration error: do not enter the APP /* Prevent main app running if FPGA fails*/
  
}

/*******************************************************************************
* FunctionName : FPGA_Startup_Wave
* Description  : Startup FPGA waveform
* Param        : void 
*******************************************************************************/
void FPGA_Startup_Wave(void)
{
  u8  FpgaInfo = 0;
  
  FPGA_ReadWrite(FPGA_RST, 0, 0);                        // Reset internal logic
  FPGA_ReadWrite(WINDOW_Y, 1, YHIGH);                    // Set the display window vertical height
  FPGA_ReadWrite(WINDOW_X, 2, XWDTH);                    // Set the display window horizontal width
  memset(gLCD_Buf, 0, LCD_BUF_WIDTH);
  memset(gLCD_Backup, 0, LCD_BUF_WIDTH);
  FPGA_LCD_RW(WFRM_SAVE, XWDTH, gLCD_Buf);               // Set waveform curve data
  Delay_mS(5);
  gT0Posi = gItemParam[T0POSI];
  gT1Posi = gItemParam[T1POSI];
  gT2Posi = gItemParam[T2POSI];
  gZCPosi = gItemParam[ZCPOSI];
  FPGA_ReadWrite(T0_POSN, 2, gItemParam[T0POSI]);        // Set T0 marker position
  FPGA_ReadWrite(T1_POSN, 2, gItemParam[T1POSI]);        // Set T1 marker position
  FPGA_ReadWrite(T2_POSN, 2, gItemParam[T2POSI]);        // Set T2 marker position
  FPGA_ReadWrite(ZC_POSN, 2, gItemParam[ZCPOSI]);        // Set ZC marker position
  //  FPGA_ReadWrite(ZC_POSN, 2, 150);                       // Set ZC marker position
  Delay_mS(2);
  //  FPGA_ReadWrite(FLSH_ATTR, 2, 0xFFFF);                  // Set blink attribute flags
  //  FPGA_LCD_RW(WFRM_SAVE, XWDTH, gLCD_Buf);               // Set waveform curve data
  Set_Block(X0, Y0, XWDTH + X0 - 1, YHIGH + Y0 - 1);     // Set the LCD waveform display window
  __Bios(DISPDEV, FPGA_MOD);                             // Switch to FPGA-controlled display
  FPGA_ReadWrite(WFRM_DRAW, 0, 0);                       // Refresh the waveform image
  do
  {
    FpgaInfo = FPGA_ReadWrite(FPGA_INFO, 0, 0) >> 8;   // Read FPGA status
  } while(FpgaInfo & BUSY);                              // Exit when not in the DRAW state
  __Bios(DISPDEV, MCU_DRV);
}
/*******************************************************************************
* FunctionName : Set_SysParam
* Description  : Init system parameters
* Param        : void 
*******************************************************************************/
void Set_SysParam(void)
{
  Menu.flag = 1;                               // Menu flag
  Menu.index = 0;                              // Which option of the menu is current
  Menu.total = 6;                              // Total number of menu options
  
  Item.flag = 0;                               // Submenu flag
  Item.index = 0;                              // Submenu flag
  Item.total = 0;                              // Total number of submenu options
  gTimeBase = gItemParam[TIMEBASE];
  
  gTriCond_X = (u8)gItemParam[TRICOND];
  gTriMask_X = (u8)gItemParam[TRIMASK];
  gKeyActv = 0;                                // Key debounce
  gStandByFlag = 1;
  ResetPowerOffTime();
  PIO_Init(gItemParam[OUTTYPE]);               // Init programmable IO protocol type
  //  DefaultTir(gItemParam[INTYPE]);
  __Bios(DISPDEV, gItemParam[BKLIGHT] * 10);
  __Bios(BUZZDEV, gItemParam[VOLUME] * 10);
}

/******************************  END OF FILE  *********************************/
