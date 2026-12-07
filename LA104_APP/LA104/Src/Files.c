/**********************(C) COPYRIGHT 2017 e-Design Co.,Ltd.*********************
 * FileName    : Files.c
 * Description : File management
 * Author      : SNAKE 
 * History     :
*******************************************************************************/
#include "MyDefine.h"
#include "Files.h"
#include <stdlib.h>
#include <stdio.h>
#include "string.h"
#include "STM32F10x.h"
#include "stm32f10x_flash.h"

#define ParamAddress    0x08007800


/*
uc8  BmpHead[54] = {                               
    0X42, 0X4D, 0X76, 0X96, 0X00, 0X00, 0X00, 0X00,
    0X00, 0X00, 0X76, 0X00, 0X00, 0X00, 0X28, 0X00,
    0X00, 0X00, 0X40, 0X01, 0X00, 0X00, 0XF0, 0X00,
    0X00, 0X00, 0X01, 0X00, 0X08, 0X00, 0X00, 0X00,
    0X00, 0X00, 0X82, 0X0B, 0X00, 0X00, 0X12, 0X0b,
    0X00, 0X00, 0X12, 0X0b, 0X00, 0X00, 0X00, 0X00,
    0X00, 0X00, 0X00, 0X00, 0X00, 0X00 };          
*/
uc8  BmpHead[54] = {  
//  File type    Size                    Reserved
    0X42, 0X4D, 0X38, 0X58, 0X02, 0X00, 0X00, 0X00, //07
//  Reserved        Offset                    Result size
    0X00, 0X00, 0X36, 0X00, 0X00, 0X00, 0X28, 0X00, //15
//  Width                    Height
    0X00, 0X00, 0X40, 0X01, 0X00, 0X00, 0XF0, 0X00, //23
//  Planes                    Bits/pixel Compression   
    0X00, 0X00, 0X01, 0X00, 0X10, 0X00, 0X00, 0X00, //31
    0X00, 0X00, 0X02, 0X58, 0X02, 0X00, 0X12, 0X0b, //39
    0X00, 0X00, 0X12, 0X0b, 0X00, 0X00, 0X00, 0X00, //47
    0X00, 0X00, 0X00, 0X00, 0X00, 0X00 };

uc16 CLK_TAB[44] = {
    0x000, 0x000, 0x000, 0x000, 0x070, 0x3FF, 0x070, 0x000, 0x000, 0x000, 0x000,
    0x000, 0x002, 0x004, 0x008, 0x070, 0x070, 0x070, 0x080, 0x100, 0x200, 0x000,
    0x020, 0x020, 0x020, 0x020, 0x070, 0x070, 0x070, 0x020, 0x020, 0x020, 0x020,
    0x000, 0x200, 0x100, 0x080, 0x070, 0x070, 0x070, 0x008, 0x004, 0x002, 0x000 };

uc16 BMP_Color[16] = {
    WHT,  CYN, CYN_, YEL, YEL_, PUR, PUR_, GRN,
    GRN_, GRY, ORN,  BLU, RED,  LGN, DAR,  BLK };

u16  RsvdSecCnt, SectorSize, FAT_Size, FileLen;
u16  SecPerClus, DirFliePtr, DirSecNum, FAT1_Addr, FAT_Ptr;
u32  DiskStart, Hidden_Sec, Root_Addr, ClusterNum, File_Addr;
u32 *FilePtr;

/*******************************************************************************
 * FunctionName : Color_Num
 * Description  : Find the palette index of the current color
 * Param        : u16 Color 
 * Return       : u8   
*******************************************************************************/
u8 Color_Num(u16 Color)
{
    if(Color == WHT)                 return 0;
    else if((Color & CYN) == CYN)    return 1;
    else if((Color & CYN_) == CYN_)  return 2;
    else if((Color & YEL) == YEL)    return 3;
    else if((Color & YEL_) == YEL_)  return 4;
    else if((Color & PUR) == PUR)    return 5;
    else if((Color & PUR_) == PUR_)  return 6;
    else if((Color & GRN) == GRN)    return 7;
    else if((Color & GRN_) == GRN_)  return 8;
    else if((Color & GRY) == GRY)    return 9;
    else if((Color & ORN) == ORN)    return 10;
    else if((Color & BLU) == BLU)    return 11;
    else if((Color & RED) == RED)    return 12;
    else if((Color & LGN) == LGN)    return 13;
    else if((Color & DAR) == DAR)    return 14;
    else                              return 15;
}

/*******************************************************************************
 * FunctionName : Make_Filename
 * Description  : Open a file with the given extension  
 * Param        : u16 FileNo 
 * Param        : unsigned char* FileName 
*******************************************************************************/
void Make_Filename(u16 FileNo, unsigned char *FileName)
{
    u8 Num[4];

    u8ToDec3Str(Num, FileNo);
    FileName[4] = Num[0];
    FileName[5] = Num[1];
    FileName[6] = Num[2];
}

/*******************************************************************************
 * FunctionName : Save_Bmp
 * Description  : Save the current screen image as BMP
 * Param        : u16 FileNo 
 * Return       : u8   
*******************************************************************************/
static u8 BmpSave(u16 FileNo)
{
    u8  pFileName[12] = "IMG_    BMP";
    u16 pCluster[3];
    u32 pDirAddr[1];
    u32 Rvalue = DISK_RW_ERR;
//  s16 x, y, i = 54, j, ColorH, ColorL;
    s32 x, y, ColorH;
    u32 i = 0;
    u16 Tmp = 0;
    u16 k = 0, l = 0;
    u32 length = 4096;

    Make_Filename(FileNo, pFileName);
    if(OpenFileWr(DiskBuf, pFileName, pCluster, pDirAddr) != OK) return Rvalue;
    memcpy(DiskBuf, BmpHead, 54);
    i = 0x0036;                                                 // Palette start address
/*
    for(j = 0; j < 16; ++j)                                              
    {                                                                    
        DiskBuf[j * 4 + i + 0] = (BMP_Color[j] & 0xF800) >> 8;  // Bule  
        DiskBuf[j * 4 + i + 1] = (BMP_Color[j] & 0x07E0) >> 3;  // Green&
        DiskBuf[j * 4 + i + 2] = (BMP_Color[j] & 0x001F) << 3;  // Red   
        DiskBuf[j * 4 + i + 3] = 0;                             // Alpha 
    }                                                                    
*/
/*
    for(j = 0; j < 256; j++)                                                                       
    {                                                                                              
        DiskBuf[j * 4 + i + 0] = j & 0xF8;  // Bule                                                
        DiskBuf[j * 4 + i + 1] = j & 0x7E;  // Green&                                              
        DiskBuf[j * 4 + i + 2] = j & 0x1F;  // Red                                                 
        DiskBuf[j * 4 + i + 3] = 0;                                                                
    }                                                                                              
                                                                                                   
    i = 54+256*4;                                                 // Image data start address
*/
    for(y = 0; y < 240; y++)
    {
        for(x = 0; x < 320; x++)
        {
            Set_Posi(x, y);
            ColorH = Read_Pixel();

            //BRG565Convert to BGR555;
            Tmp = ColorH;
            ColorH  = (ColorH>>1)&0xFFE0;
            ColorH |= (Tmp & 0x1F);
            //BGR555zConvert to RGB555
            Tmp = ColorH;
            ColorH = ((ColorH&0x7c00)>>10)|(Tmp & 0x03E0);
            ColorH |=  (Tmp & 0x1F)<<10;




//          Set_Posi(x + 1, y);
//          ColorL = Read_Pixel();
//          DiskBuf[i] = (Color_Num(ColorH) << 4) + Color_Num(ColorL);
//          DiskBuf[i] = ((u8)ColorH << 4 + (u8)ColorL);
//          DiskBuf[i] = (u8)(ColorH>>8);
            DiskBuf[i] = (u8)(ColorH & 0x00FF);
            i++;
            if(i >= length)
            {
                i = 0;
                if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR;   // Write data
                if(l == 0) PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (k++ >> 1) & 3); // Progress indicator
                l++;
                if(l >= 2) l = 0;
            }
            DiskBuf[i] = (u8)(ColorH>>8) & 0xFF;
//          DiskBuf[i] = (u8)(ColorH & 0x00FF);;
            i++;
//          DiskBuf[i] = 0x55;
//          i++;
            if(i >= length)
            {
                i = 0;
                if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR;   // Write data
                if(l == 0) PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (k++ >> 1) & 3); // Progress indicator
                l++;
                if(l >= 2) l = 0;
            }
        }
    }
/**/
    if(i != 0)                                  
    {                                           
        if(ProgFileSec(DiskBuf, pCluster) != OK)
        {return FILE_RW_ERR;}                   
    }                                           

    if(CloseFile(DiskBuf, 152 *2* 512, pCluster, pDirAddr) != OK) return FILE_RW_ERR;
    if(gItemParam[SAVEBMP] < 255) gItemParam[SAVEBMP]++;
    return OK;
}


u8 Save_Bmp(u16 FileNo)
{
    u8 r;

    USB_Connect(DISABLE);
    r = BmpSave(FileNo);
    USB_Connect(ENABLE);
    return r;
}

/*******************************************************************************
Save_Csv: Save the capture buffer as CSV    Input: file number     Return: 0x00=OK
*******************************************************************************/
static u8 CsvSave(s16 FileNo)
{

    u8 pFileName[12] = "DATA    CSV";
    u16 pCluster[3];
    u32 pDirAddr[1];
    u32 i, k = 0, l = 0, Rvalue = DISK_RW_ERR, length, Len;
    u8 Num[22];
    u8 count;
    u8 CH_Status = 0;
    u32 Cnt = 0, Tot = 0, End;          // counts, end row
    u64 TransTime = 0;                  // ns
    u64 v;
    u8 tmp[21];
    u8 n;
    u8 ch;

    length = 4096;

    Make_Filename(FileNo, pFileName);
    if(OpenFileWr(DiskBuf, pFileName, pCluster, pDirAddr) != OK) return Rvalue;


    memcpy(DiskBuf, "Time(nS), CH1, CH2, CH3, CH4,", 29);                // Title bar

    k += 29;
    memcpy(&DiskBuf[k], "\r\n", 2);
    k += 2;

    End = TRI_START_NUM + 1;                                             // stop at the last edge
    for(i = TRI_START_NUM + 1; i < RECORD_DEPTH - 3; i++)
    {
        if(TransStatusData(i) != TransStatusData(i - 1)) End = i + 1;
    }
    for(i = TRI_START_NUM + 1; i < RECORD_DEPTH; i++) Tot += TransformTime(i);

    for(i = TRI_START_NUM; i <= End; i++)                                // i == End: end row
    {
        if(i == End)
        {
            if(Tot <= Cnt) break;                                        // same as the VCD end mark
            Cnt = Tot;
            TransTime = NSEC(Cnt);
        }
        else
        {
            CH_Status = TransStatusData(i);
            if (i > TRI_START_NUM)
            {
                Cnt += TransformTime(i);
                TransTime = NSEC(Cnt);                                   // no per-record rounding
            }
        }
        memset(Num, 0, 12);                                              // Time
        v = TransTime;                                                   // at least 10 digits
        n = 0;
        do { tmp[n++] = '0' + (u8)(v % 10); v /= 10; } while(v || (n < 10));
        for(count = 0; count < n; count++) Num[count] = tmp[n - 1 - count];
        Num[n] = 0;
        for(count = 0; count < 21; count++)
        {
            if(Num[count] == 0) break;
            DiskBuf[k++] = Num[count];

            if(k >= length)
            {
                if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR; // Write data
                PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (l++ >> 1) & 3);          // Progress indicator
                k = 0;
            }
        }
        DiskBuf[k++] = 0x2c;                                             // ','
        if(k >= length)
        {
            if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR; // Write data
            PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (l++ >> 1) & 3);          // Progress indicator
            k = 0;
        }

        for(ch = 0; ch < 4; ch++)
        {        
            memset(Num, 0, 12);                                              // CH1State
            Char2Hex(Num, (CH_Status >> ch) & 0x01);
            for(count = 0; count < 3; count++)
            {
                if(Num[count] == 0) break;
                DiskBuf[k++] = Num[count];

                if(k >= length)
                {
                    if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR; // Write data
                    PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (l++ >> 1) & 3);          // Progress indicator
                    k = 0;
                }
            }
            DiskBuf[k++] = 0x2c;
            if(k >= length)
            {
                if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR; // Write data
                PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (l++ >> 1) & 3);          // Progress indicator
                k = 0;
            }
        }
 
        DiskBuf[k++] = 0x0d;                                             // Carriage return, line feed
        if(k >= length)
        {
            if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR; // Write data
            PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (l++ >> 1) & 3);          // Progress indicator
            k = 0;
        }
        DiskBuf[k++] = 0x0a;
        if(k >= length)
        {
            if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR; // Write data
            PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (l++ >> 1) & 3);          // Progress indicator
            k = 0;
        }
    }                                                                    // End of loop

    Len = l * length + k;                                                // exact size
    if(k != 0)
    {
        memset(&DiskBuf[k], 0x20, (length - k));
        k = 0;
        if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR;     // Write data
        PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (l++ >> 1) & 3);              // Progress indicator
    }
    if(CloseFile(DiskBuf, Len, pCluster, pDirAddr) != OK) return DISK_RW_ERR;
    if(gItemParam[SAVECSV] < 255) gItemParam[SAVECSV]++;
    return OK;
}

u8 Save_Csv(s16 FileNo)
{
    u8 r;

    USB_Connect(DISABLE);
    r = CsvSave(FileNo);
    USB_Connect(ENABLE);
    return r;
}

/*******************************************************************************
 * Save_Vcd: write the capture buffer as a VCD file (one sample per tick)
 * Param : FileNo file number     Return: 0x00 = OK
*******************************************************************************/
static u16  gVk, gVl;
static u16 *gVcl;

extern u8  gPgDiag, gPgPre, gPgPost;
extern u16 gPgMs;

static u8 VcdPut(u8 c)
{
    DiskBuf[gVk++] = c;
    if(gVk >= 4096)
    {
        if(ProgFileSec(DiskBuf, gVcl) != OK) return 1;
        PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (gVl++ >> 1) & 3);
        gVk = 0;
    }
    return 0;
}

static u8 VcdStr(const char *s)
{
    while(*s)
    {
        if(VcdPut((u8)*s++)) return 1;
    }
    return 0;
}

static u8 VcdNum(u32 n)
{
    u8 t[10], i = 0;

    do
    {
        t[i++] = '0' + n % 10;
        n /= 10;
    } while(n);
    while(i)
    {
        if(VcdPut(t[--i])) return 1;
    }
    return 0;
}

static u8 VcdNum64(u64 n);

// Time stamp: counts, or ps at 133 MHz
static u8 VcdTs(u32 t)
{
    return (gRateN == 8) ? VcdNum64((u64)t * 7500) : VcdNum(t);
}

static u8 VcdSave(u16 FileNo)
{
    u8  pFileName[12] = "DATA    VCD";
    u16 pCluster[3];
    u32 pDirAddr[1];
    u32 i, TransTime = 0, Len;
    u8  Cur, Last = 0, ch, Err = 0;
    u32 LastT = 0;
    u8  Id[4] = { 'a', 'b', 'c', 'd' };

    Make_Filename(FileNo, pFileName);
    if(OpenFileWr(DiskBuf, pFileName, pCluster, pDirAddr) != OK) return DISK_RW_ERR;

    gVk = 0;
    gVl = 0;
    gVcl = pCluster;

    Err |= VcdStr((gRateN == 8) ? "$timescale 1 ps $end\r\n$scope module la104 $end\r\n" :
                      (gRateN == 3) ? "$timescale 20 ns $end\r\n$scope module la104 $end\r\n" :
                      "$timescale 10 ns $end\r\n$scope module la104 $end\r\n");
    if(gPgDiag)                                // K4 output: arm to K4 ms, FPGA info bits before and after
    {
        Err |= VcdStr("$comment arm_ms ");
        Err |= VcdNum(gPgMs);
        Err |= VcdStr(" pre ");
        Err |= VcdNum(gPgPre);
        Err |= VcdStr(" post ");
        Err |= VcdNum(gPgPost);
        Err |= VcdStr(" $end\r\n");
    }
    for(ch = 0; ch < 4; ch++)
    {
        Err |= VcdStr("$var wire 1 ");
        Err |= VcdPut(Id[ch]);
        Err |= VcdStr(" CH");
        Err |= VcdPut('1' + ch);
        Err |= VcdStr(" $end\r\n");
    }
    Err |= VcdStr("$upscope $end\r\n$enddefinitions $end\r\n#0\r\n$dumpvars\r\n");

    Last = TransStatusData(TRI_START_NUM);
    for(ch = 0; ch < 4; ch++)
    {
        Err |= VcdPut('0' + ((Last >> ch) & 1));
        Err |= VcdPut(Id[ch]);
        Err |= VcdStr("\r\n");
    }
    Err |= VcdStr("$end\r\n");

    for(i = TRI_START_NUM + 1; (i < RECORD_DEPTH) && !Err; i++)
    {
        TransTime += TransformTime(i);
        Cur = TransStatusData(i);
        if(Cur == Last) continue;
        Err |= VcdPut('#');
        Err |= VcdTs(TransTime);
        Err |= VcdStr("\r\n");
        LastT = TransTime;
        for(ch = 0; ch < 4; ch++)
        {
            if(((Cur ^ Last) >> ch) & 1)
            {
                Err |= VcdPut('0' + ((Cur >> ch) & 1));
                Err |= VcdPut(Id[ch]);
                Err |= VcdStr("\r\n");
            }
        }
        Last = Cur;
    }
    if(TransTime > LastT)                      // mark the end of the capture
    {
        Err |= VcdPut('#');
        Err |= VcdTs(TransTime);
        Err |= VcdStr("\r\n");
    }
    if(Err) return FILE_RW_ERR;

    Len = (u32)gVl * 4096 + gVk;               // exact length, the padding stays outside
    if(gVk != 0)
    {
        memset(&DiskBuf[gVk], 0x20, 4096 - gVk);
        gVk = 0;
        if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR;
        PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (gVl++ >> 1) & 3);
    }
    if(CloseFile(DiskBuf, Len, pCluster, pDirAddr) != OK) return DISK_RW_ERR;
    if(gItemParam[SAVEVCD] < 255) gItemParam[SAVEVCD]++;
    return OK;
}

u8 Save_Vcd(u16 FileNo)
{
    u8 r;

    USB_Connect(DISABLE);
    r = VcdSave(FileNo);
    USB_Connect(ENABLE);
    return r;
}

/*******************************************************************************
 * Save_Sr: sigrok session file for PulseView (zip: version, metadata, logic-1-1)
 * The samples are one byte each (CH1 in bit 0). The stream is deflate with
 * fixed codes: one literal per state change, then distance 1 matches.
 * Captures over SR_MAX_SMP samples are decimated, the sample rate is lowered.
 * Param : FileNo file number     Return: 0x00 = OK
*******************************************************************************/
#define SR_MAX_SMP  0x400000UL
#define SR_ENT      3

static const u32 SrCrcTab[16] = {
    0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
    0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C };
static const u16 SrLenBase[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const u8  SrLenExtra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const char SrMdHead[] = "[global]\nsigrok version=0.5.2\n\n[device 1]\ncapturefile=logic-1\n"
                               "total probes=4\nsamplerate=";
static const char SrMdTail[] = "\ntotal analog=0\nprobe1=CH1\nprobe2=CH2\nprobe3=CH3\nprobe4=CH4\nunitsize=1\n";

static u32 gSrOff, gSrCrc, gSrCsz, gSrUsz, gSrAcc;
static u8  gSrNb, gSrPrev, gSrHave;

static u8 SrByte(u8 c)
{
    gSrOff++;
    return VcdPut(c);
}

static u8 SrLe(u32 v, u8 n)                    // little endian field of n bytes
{
    u8 Err = 0;

    while(n--)
    {
        Err |= SrByte((u8)v);
        v >>= 8;
    }
    return Err;
}

static u32 SrCrcB(u32 crc, u8 b)
{
    crc ^= b;
    crc = (crc >> 4) ^ SrCrcTab[crc & 15];
    return (crc >> 4) ^ SrCrcTab[crc & 15];
}

static u8 SrBits(u16 v, u8 n)                  // deflate bits, LSB first
{
    u8 Err = 0;

    gSrAcc |= (u32)v << gSrNb;
    gSrNb += n;
    while(gSrNb >= 8)
    {
        Err |= SrByte((u8)gSrAcc);
        gSrAcc >>= 8;
        gSrNb -= 8;
        gSrCsz++;
    }
    return Err;
}

static u8 SrCode(u16 code, u8 n)               // huffman code, MSB first
{
    u16 r = 0;
    u8  i;

    for(i = 0; i < n; i++)
    {
        r = (r << 1) | (code & 1);
        code >>= 1;
    }
    return SrBits(r, n);
}

static u8 SrMatch(u16 len)                     // length 3..258 at distance 1
{
    u8 k = 28, Err;

    while(SrLenBase[k] > len) k--;
    if(k < 23) Err = SrCode(1 + k, 7);          // symbols 257..279
    else       Err = SrCode(0xC0 + (k - 23), 8);                // symbols 280..285
    if(SrLenExtra[k]) Err |= SrBits(len - SrLenBase[k], SrLenExtra[k]);
    Err |= SrCode(0, 5);                                        // distance 1
    return Err;
}

static u8 SrRun(u8 b, u32 n)                   // n samples of state b
{
    u32 i, l;
    u8  Err = 0;

    for(i = n; i; i--) gSrCrc = SrCrcB(gSrCrc, b);
    gSrUsz += n;
    if(!gSrHave || (b != gSrPrev))
    {
        Err |= SrCode(0x30 + b, 8);
        n--;
    }
    gSrHave = 1;
    gSrPrev = b;
    while(n >= 3)
    {
        l = (n > 258) ? 258 : n;
        Err |= SrMatch((u16)l);
        n -= l;
    }
    while(n--) Err |= SrCode(0x30 + b, 8);
    return Err;
}

static u8 SrLocal(const char *name, u8 method, u8 flags, u32 crc, u32 csz, u32 usz)   // local file header
{
    u8 Err = 0;

    Err |= SrLe(0x04034B50, 4);
    Err |= SrLe(20, 2);
    Err |= SrLe(flags, 2);
    Err |= SrLe(method, 2);
    Err |= SrLe(0, 2);                         // time
    Err |= SrLe(0x21, 2);                      // date 1980-01-01
    Err |= SrLe(crc, 4);
    Err |= SrLe(csz, 4);
    Err |= SrLe(usz, 4);
    Err |= SrLe(strlen(name), 2);
    Err |= SrLe(0, 2);
    while(*name) Err |= SrByte(*name++);
    return Err;
}

static u8 SrCentral(const char *name, u8 method, u32 crc, u32 csz, u32 usz, u32 off)
{
    u8 Err = 0;

    Err |= SrLe(0x02014B50, 4);
    Err |= SrLe(20, 2);
    Err |= SrLe(20, 2);
    Err |= SrLe(method ? 8 : 0, 2);            // flags: data descriptor for deflate
    Err |= SrLe(method, 2);
    Err |= SrLe(0, 2);
    Err |= SrLe(0x21, 2);
    Err |= SrLe(crc, 4);
    Err |= SrLe(csz, 4);
    Err |= SrLe(usz, 4);
    Err |= SrLe(strlen(name), 2);
    Err |= SrLe(0, 2);
    Err |= SrLe(0, 2);
    Err |= SrLe(0, 2);
    Err |= SrLe(0, 2);
    Err |= SrLe(0, 4);
    Err |= SrLe(off, 4);
    while(*name) Err |= SrByte(*name++);
    return Err;
}

static u8 SrMdPart(const char *s, u32 *crc, u32 *len, u8 wr)
{
    u8 Err = 0;

    for(; *s; s++)
    {
        *crc = SrCrcB(*crc, (u8)*s);
        (*len)++;
        if(wr) Err |= SrByte((u8)*s);
    }
    return Err;
}

// metadata text; wr = 0 only measures it (CRC and length)
static u8 SrMd(u8 wr, u32 rate, u32 *crc, u32 *len)
{
    char r[12];
    u8   Err;

    sprintf(r, "%lu", (unsigned long)rate);
    *crc = 0xFFFFFFFF;
    *len = 0;
    Err  = SrMdPart(SrMdHead, crc, len, wr);
    Err |= SrMdPart(r, crc, len, wr);
    Err |= SrMdPart(SrMdTail, crc, len, wr);
    *crc = ~*crc;
    return Err;
}

static u8 SrSave(u16 FileNo)
{
    u8  pFileName[12] = "DATA    SR ";
    u16 pCluster[3];
    u32 pDirAddr[1];
    u32 i, T = 0, End, D, c0, c1, Len, Cd, Rate;
    u32 MdCrc, MdLen, Off1, Off2, Crc2, Csz2, Usz2;
    u8  s, Err = 0;

    Make_Filename(FileNo, pFileName);
    if(OpenFileWr(DiskBuf, pFileName, pCluster, pDirAddr) != OK) return DISK_RW_ERR;

    for(i = TRI_START_NUM + 1; i < RECORD_DEPTH; i++) T += TransformTime(i);
    End  = T + 1;                                               // last state lasts one sample
    D    = (End + SR_MAX_SMP - 1) / SR_MAX_SMP;                 // decimation factor
    Rate = (50000000UL * gRateN / 3 + D / 2) / D;

    gVk = 0;
    gVl = 0;
    gVcl = pCluster;
    gSrOff = 0;
    gSrCrc = 0xFFFFFFFF;
    gSrCsz = gSrUsz = gSrAcc = 0;
    gSrNb = gSrHave = 0;

    Err |= SrLocal("version", 0, 0, 0x1AD5BE0D, 1, 1);          // CRC of "2"
    Err |= SrByte('2');
    Off1 = gSrOff;
    SrMd(0, Rate, &MdCrc, &MdLen);
    Err |= SrLocal("metadata", 0, 0, MdCrc, MdLen, MdLen);
    Err |= SrMd(1, Rate, &MdCrc, &MdLen);

    Off2 = gSrOff;
    Err |= SrLocal("logic-1-1", 8, 8, 0, 0, 0);                 // size and CRC follow the data
    Err |= SrBits(1, 1);                                        // last block
    Err |= SrBits(1, 2);                                        // fixed codes

    s  = TransStatusData(TRI_START_NUM);
    T  = 0;
    c0 = 0;
    for(i = TRI_START_NUM + 1; (i < RECORD_DEPTH) && !Err; i++)
    {
        T += TransformTime(i);
        c1 = (T + D - 1) / D;
        if(c1 > c0)
        {
            Err |= SrRun(s, c1 - c0);
            c0 = c1;
        }
        s = TransStatusData(i);
    }
    c1 = (End + D - 1) / D;
    if(c1 > c0) Err |= SrRun(s, c1 - c0);
    Err |= SrCode(0, 7);                                        // end of block
    if(gSrNb)
    {
        Err |= SrByte((u8)gSrAcc);
        gSrCsz++;
    }
    Crc2 = ~gSrCrc;
    Csz2 = gSrCsz;
    Usz2 = gSrUsz;
    Err |= SrLe(0x08074B50, 4);                                 // data descriptor
    Err |= SrLe(Crc2, 4);
    Err |= SrLe(Csz2, 4);
    Err |= SrLe(Usz2, 4);

    Cd = gSrOff;
    Err |= SrCentral("version", 0, 0x1AD5BE0D, 1, 1, 0);
    Err |= SrCentral("metadata", 0, MdCrc, MdLen, MdLen, Off1);
    Err |= SrCentral("logic-1-1", 8, Crc2, Csz2, Usz2, Off2);
    i = gSrOff - Cd;
    Err |= SrLe(0x06054B50, 4);                                 // end of central directory
    Err |= SrLe(0, 2);
    Err |= SrLe(0, 2);
    Err |= SrLe(SR_ENT, 2);
    Err |= SrLe(SR_ENT, 2);
    Err |= SrLe(i, 4);
    Err |= SrLe(Cd, 4);
    Err |= SrLe(0, 2);
    if(Err) return FILE_RW_ERR;

    Len = (u32)gVl * 4096 + gVk;
    if(gVk != 0)
    {
        memset(&DiskBuf[gVk], 0, 4096 - gVk);
        gVk = 0;
        if(ProgFileSec(DiskBuf, pCluster) != OK) return FILE_RW_ERR;
        PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (gVl++ >> 1) & 3);
    }
    if(CloseFile(DiskBuf, Len, pCluster, pDirAddr) != OK) return DISK_RW_ERR;
    if(gItemParam[SAVESR] < 255) gItemParam[SAVESR]++;
    return OK;
}

u8 Save_Sr(u16 FileNo)
{
    u8 r;

    USB_Connect(DISABLE);
    r = SrSave(FileNo);
    USB_Connect(ENABLE);
    return r;
}

static u8 VcdNum64(u64 n)
{
    u8 t[20], i = 0;

    do
    {
        t[i++] = '0' + (u8)(n % 10);
        n /= 10;
    } while(n);
    while(i)
    {
        if(VcdPut(t[--i])) return 1;
    }
    return 0;
}

static u16 gDcur;                              // time cursor for DecEmit
static u64 gDt;

static u8 DecEmit(u16 s0, const u8 *line)
{
    if(s0 < gDcur)
    {
        gDcur = TRI_START_NUM;
        gDt = 0;
    }
    while((gDcur < s0) && (gDcur + 1 < RECORD_DEPTH)) gDt += TransformTime(++gDcur);
    if(VcdNum64(NSEC(gDt))) return 1;               // ns
    if(VcdStr((const char *)line)) return 1;
    return VcdStr("\r\n");
}

/*******************************************************************************
 * Save_Dec: write the decoded frames as CSV (CAN, USB, DMX, SWD, SPI, I2C)
 * Param : FileNo file number     Return: 0x00 = OK
*******************************************************************************/
static u8 DecSave(u16 FileNo)
{
    u8  pFileName[12] = "DEC_    CSV";
    u16 pCluster[3];
    u32 pDirAddr[1];
    u32 Len;
    u8  Type = gItemParam[INTYPE], Err = 0;
    const char *hd = FrCsvHead(Type);

    if(hd == 0) return 5;                          // decoder without a frame list
    Make_Filename(FileNo, pFileName);
    if(OpenFileWr(DiskBuf, pFileName, pCluster, pDirAddr) != OK) return 6;

    gVk = 0;
    gVl = 0;
    gVcl = pCluster;
    gDcur = TRI_START_NUM;
    gDt = 0;

    Err |= VcdStr(hd);
    if(!Err)
    {
        u16 k, s0;
        u8  ln[64];

        for(k = 0; (k < FrCount()) && !Err; k++)
        {
            s0 = FrCsvLine(Type, k, ln);
            Err |= DecEmit(s0, ln);
        }
    }
    if(Err) return 7;

    Len = (u32)gVl * 4096 + gVk;               // exact length
    if(gVk != 0)
    {
        memset(&DiskBuf[gVk], 0x20, 4096 - gVk);
        gVk = 0;
        if(ProgFileSec(DiskBuf, pCluster) != OK) return 7;
        PrintClk(SAVE_ICO_X0, SAVE_ICO_Y0, (gVl++ >> 1) & 3);
    }
    if(CloseFile(DiskBuf, Len, pCluster, pDirAddr) != OK) return 8;
    if(gItemParam[SAVEDEC] < 255) gItemParam[SAVEDEC]++;
    return OK;
}

u8 Save_Dec(u16 FileNo)
{
    u8 r;

    USB_Connect(DISABLE);
    r = DecSave(FileNo);
    USB_Connect(ENABLE);
    return r;
}

/*******************************************************************************
 * FunctionName : Load_File_Num
 * Description  : 
 * Param        : u8 Tpye Input: file type    
 * Return       : u16 Return: file number
*******************************************************************************/
u16 Load_File_Num(u8 Tpye)
{
    u16 FileNo = 0;
    u8  pFileName[12] = "FILE       ";
    u16 pCluster[3];
    u32 pDirAddr[1];

    switch(Tpye)
    {
    case SAVEBMP:
        memset(DiskBuf, 0, 4096);
        memcpy(pFileName, "IMG_    BMP", 12);
        Make_Filename(FileNo, pFileName);
        while((FileNo < 255) && (OpenFileRd(DiskBuf, pFileName, pCluster, pDirAddr) == OK))
        {
            FileNo++;
            Make_Filename(FileNo, pFileName);
        }
        break;
    case SAVESET:
        memset(DiskBuf, 0, 4096);
        memcpy(pFileName, "SET_    BIN", 12);
        Make_Filename(FileNo, pFileName);
        while((FileNo < 255) && (OpenFileRd(DiskBuf, pFileName, pCluster, pDirAddr) == OK))
        {
            FileNo++;
            Make_Filename(FileNo, pFileName);
        }
        break;
    case SAVEDEC:
        memset(DiskBuf, 0, 4096);
        memcpy(pFileName, "DEC_    CSV", 12);
        Make_Filename(FileNo, pFileName);
        while((FileNo < 255) && (OpenFileRd(DiskBuf, pFileName, pCluster, pDirAddr) == OK))
        {
            FileNo++;
            Make_Filename(FileNo, pFileName);
        }
        break;
    case SAVECSV:
        memset(DiskBuf, 0, 4096);
        memcpy(pFileName, "DATA    CSV", 12);
        Make_Filename(FileNo, pFileName);
        while((FileNo < 255) && (OpenFileRd(DiskBuf, pFileName, pCluster, pDirAddr) == OK))
        {
            FileNo++;
            Make_Filename(FileNo, pFileName);
        }
        break;
    case SAVESR:
        memset(DiskBuf, 0, 4096);
        memcpy(pFileName, "DATA    SR ", 12);
        Make_Filename(FileNo, pFileName);
        while((FileNo < 255) && (OpenFileRd(DiskBuf, pFileName, pCluster, pDirAddr) == OK))
        {
            FileNo++;
            Make_Filename(FileNo, pFileName);
        }
        break;
    case SAVEVCD:
        memset(DiskBuf, 0, 4096);
        memcpy(pFileName, "DATA    VCD", 12);
        Make_Filename(FileNo, pFileName);
        while((FileNo < 255) && (OpenFileRd(DiskBuf, pFileName, pCluster, pDirAddr) == OK))
        {
            FileNo++;
            Make_Filename(FileNo, pFileName);
        }
        break;
    }
    return FileNo;
}

/*******************************************************************************
 * FunctionName : File_Num
 * Description  : Read the file number
 * Param        : void 
*******************************************************************************/
void File_Num(void)
{
    gItemParam[SAVEBMP] =  Load_File_Num(SAVEBMP);
    gItemParam[SAVECSV] =  Load_File_Num(SAVECSV);
    gItemParam[SAVEVCD] =  Load_File_Num(SAVEVCD);
    gItemParam[SAVEDEC] =  Load_File_Num(SAVEDEC);
    gItemParam[SAVESR] =   Load_File_Num(SAVESR);
    gItemParam[SAVESET] =  Load_File_Num(SAVESET);
    gItemParam[LOADSET] =  gItemParam[SAVESET] ? gItemParam[SAVESET] - 1 : 0;   // newest set file
}
/*******************************************************************************
 * FunctionName : PrintClk
 * Description  : Save progress indicator
 * Param        : u16 x0 
 * Param        : u16 y0 
 * Param        : u8 Phase 
*******************************************************************************/
void PrintClk(u16 x0, u16 y0, u8 Phase)
{
    u8  j, k;
    u8  Str = 0;
    u16 Sx, Sy;
    Sx = x0 + 3;
    Sy = y0;
    Set_Posi(Sx, Sy);

    for(j = 0; j < 12; j++)
    {
        Str = Run_ICO[Phase * 12 + j];

        Set_Posi(Sx, Sy);
        Set_Pixel(GRAY);
        Set_Posi(Sx, Sy + 1);
        for(k = 0; k < 8; k++)
        {
            if(Str & 0x01) Set_Pixel(RED);
            else            Set_Pixel(GRAY);
            Str >>= 1;
        }
        Sx++;                 //Move the display position +1 horizontally
    }
}

/*******************************************************************************
 * FunctionName : Clear_File_ICO
 * Description  : //Clear the save progress icon
 * Param        : u16 x 
 * Param        : u16 y 
*******************************************************************************/
void Clear_File_ICO(u16 x, u16 y)
{
    Disp_Str6x8(x, y, GRAY, GRAY, PRN, THIN, "   ");
}
/*******************************************************************************
 * FunctionName : DispFileInfo
 * Description  : File save status text
 * Param        : u8 Info 
*******************************************************************************/
void DispFileInfo(u8 Info)
{
    u8 FnNote[][5] = {
        "O K",          /*"File operation done"   */
        "Err",          /*"File version error"   */
        "Err",          /*"File name does not exist"   */
        "Err",          /*"File operation error"   */
        "Err",          /*"Disk read/write error"   */
        "NoD",          /* SaveDec: no frame list for this decoder */
        "Opn",          /* SaveDec: file open failed */
        "Wrt",          /* SaveDec: write failed */
        "Cls",          /* SaveDec: close failed */
    };
    if(Info > 8) Info = 3;

    Set_Color(GRAY, RED);
    Show_Str6x8(FILE_ICO_X0, FILE_ICO_Y0, PRN, THIN, ((u8 *)&FnNote + 5 * Info));
    Delay_mS(500);
}
// Settings block layout, shared by flash and set files
#define PARAM_WORDS  (6 + 1 + MENU_NUM + IN_TYPE_NUM + OUT_TYPE_NUM + PARAM_NUM + \
                      (IN_TYPE_NUM + OUT_TYPE_NUM) * SUB_NUM)

static void ParamPack(u16 *ptr)
{
    u16 i, k;

    *ptr++ = 'L';                                              // Model: LA104
    *ptr++ = 'A';
    *ptr++ = '1';
    *ptr++ = '0';
    *ptr++ = '4';
    *ptr++ = 0x0102;                                           // Version: V1.00
    *ptr++ = Menu.index;                                       // Current menu option
    for(i = 0; i < MENU_NUM; i++) *ptr++ = gItemIndexNum[i];             // Current item option
    for(i = 0; i < IN_TYPE_NUM; i++) *ptr++ = gInSubIndexNum[IN_TYPE][i];   // Current In subitem option
    for(i = 0; i < OUT_TYPE_NUM; i++) *ptr++ = gOutSubIndexNum[OUT_TYPE][i]; // Current Out subitem option
    for(i = 0; i < PARAM_NUM; i++) *ptr++ = gItemParam[i];               // All item parameters
    for(i = 0; i < IN_TYPE_NUM; i++)
    {
        for(k = 0; k < SUB_NUM; k++) *ptr++ = gInputSubParam[i][k];      // inputSubitem parameters
    }
    for(i = 0; i < OUT_TYPE_NUM; i++)
    {
        for(k = 0; k < SUB_NUM; k++) *ptr++ = gOutSubParam[i][k];        // inputSubitem parameters
    }
    *ptr++ = 0xaa55;
}

// Apply a settings block. set=1 (set file): check the end marker first, keep
// menu position, file counters and device settings (params SAVEBMP and up).
static u8 ParamUnpack(const u16 *ptr, u8 set)
{
    u16 i, j, v;

    if(*ptr++ != 'L') return 0;
    if(*ptr++ != 'A') return 0;
    if(*ptr++ != '1') return 0;
    if(*ptr++ != '0') return 0;
    if(*ptr++ != '4') return 0;
    if(*ptr++ != 0x0102) return 0;
    if(set && (ptr[PARAM_WORDS - 6] != 0xaa55)) return 0;
    v = *ptr++;
    if(!set) Menu.index = v;
    for(i = 0; i < MENU_NUM; i++)
    {
        v = *ptr++;
        if(!set) gItemIndexNum[i] = v;                                   // Current item option
    }
    for(i = 0; i < IN_TYPE_NUM; i++)
    {
        v = *ptr++;
        if(!set) gInSubIndexNum[IN_TYPE][i] = v;                         // Current subitem option
    }
    for(i = 0; i < OUT_TYPE_NUM; i++)
    {
        v = *ptr++;
        if(!set) gOutSubIndexNum[OUT_TYPE][i] = v;                       // Current subitem option
    }
    for(i = 0; i < PARAM_NUM; i++)
    {
        v = *ptr++;
        if(!set || (i < SAVEBMP)) gItemParam[i] = v;                     // All item parameters
    }
    for(i = 0; i < IN_TYPE_NUM; i++)
    {
        for(j = 0; j < SUB_NUM; j++) gInputSubParam[i][j] = *ptr++;      // inputSubitem parameters
    }
    for(i = 0; i < OUT_TYPE_NUM; i++)
    {
        for(j = 0; j < SUB_NUM; j++) gOutSubParam[i][j] = *ptr++;        // outputSubitem parameters
    }
    return 1;
}

/*******************************************************************************
 * FunctionName : SaveParameter
 * Description  : Save system parameters to internal Flash
 * Return       : Return the save status   
*******************************************************************************/
u8 SaveParameter(void)
{
    u16  i, j;
    u16 *ptr;

    FLASH_Unlock();
    j = FLASH_ErasePage(ParamAddress);
    if(j == FLASH_COMPLETE)
    {
        ParamPack((u16 *)&DiskBuf);
        ptr = (u16 *)&DiskBuf;
        for(i = 0; i < 512; i += 2)                                         
        {
            j = FLASH_ProgramHalfWord(ParamAddress + i, *ptr++);
            if(j != FLASH_COMPLETE) break;
        }
    }
    FLASH_Lock();

    if(j == FLASH_COMPLETE) j = 0; // OK
    else                    j = 3; // Err

    return j;
}

/*******************************************************************************
 * FunctionName : ReadParameter
 * Description  : Read system parameters from internal Flash
 * Return       : Return the read status: 0 fail, 1 success    
*******************************************************************************/
u8 ReadParameter(void)
{
    return ParamUnpack((const u16 *)ParamAddress, 0);
}

/*******************************************************************************
 * Save_Set / Load_Set: settings to / from SET_nnn.BIN on the drive
 * Param : FileNo file number     Return: 0x00 = OK
*******************************************************************************/
static u8 SetSave(u16 FileNo)
{
    u8  pFileName[12] = "SET_    BIN";
    u16 pCluster[3];
    u32 pDirAddr[1];

    Make_Filename(FileNo, pFileName);
    if(OpenFileWr(DiskBuf, pFileName, pCluster, pDirAddr) != OK) return 6;
    memset(DiskBuf, 0, 4096);
    ParamPack((u16 *)&DiskBuf);
    if(ProgFileSec(DiskBuf, pCluster) != OK) return 7;
    if(CloseFile(DiskBuf, 512, pCluster, pDirAddr) != OK) return 8;
    gItemParam[LOADSET] = FileNo;
    if(gItemParam[SAVESET] < 255) gItemParam[SAVESET]++;
    return OK;
}

u8 Save_Set(u16 FileNo)
{
    u8 r;

    USB_Connect(DISABLE);
    r = SetSave(FileNo);
    USB_Connect(ENABLE);
    return r;
}

static u8 SetLoad(u16 FileNo)
{
    u8  pFileName[12] = "SET_    BIN";
    u16 pCluster[3];
    u32 pDirAddr[1];

    Make_Filename(FileNo, pFileName);
    if(OpenFileRd(DiskBuf, pFileName, pCluster, pDirAddr) != OK) return 2;   // not found
    if(ReadFileSec(DiskBuf, pCluster) != OK) return 4;
    return ParamUnpack((const u16 *)&DiskBuf, 1) ? OK : 1;                   // 1 = bad file
}

u8 Load_Set(u16 FileNo)
{
    u8 r;

    USB_Connect(DISABLE);
    r = SetLoad(FileNo);
    USB_Connect(ENABLE);
    return r;
}

/*******************************************************************************
 * FunctionName : RestoreParameter
 * Description  : Restore the default settings
*******************************************************************************/
u8 RestoreParameter(void)
{
    u16 i, j;

    Menu.flag = 1;
    Item.flag = 0;
    Menu.index = 0;
    Item.index = 0;
    for(i = 0; i < MENU_NUM; i++) gItemIndexNum[i] = gItemIndexNumBackup[i]; // Current item option
    for(i = 0; i < IN_TYPE_NUM; i++) gInSubIndexNum[IN_TYPE][i] = gInSubIndexNumBackup[IN_TYPE][i];     // Current subitem option
    for(i = 0; i < OUT_TYPE_NUM; i++) gOutSubIndexNum[OUT_TYPE][i] = gOutSubIndexNumBackup[OUT_TYPE][i]; // Current subitem option
    for(i = 0; i < PARAM_NUM; i++) gItemParam[i] = gItemParamBackup[i];      // All item parameters
    for(i = 0; i < IN_TYPE_NUM; i++)
    {
        for(j = 0; j < SUB_NUM; j++) gInputSubParam[i][j] = gInputSubParamBackup[i][j];
    }
    for(i = 0; i < OUT_TYPE_NUM; i++)
    {
        for(j = 0; j < SUB_NUM; j++) gOutSubParam[i][j] = gOutSubParamBackup[i][j];
    }

    return  0; //ok
}
/*********************************  END OF FILE  ******************************/
