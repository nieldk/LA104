/**********************(C) COPYRIGHT 2017 e-Design Co.,Ltd.*********************
 * FileName    : Analyze.c
 * Description : Protocol analysis
 * Author      : SNAKE 
 * History     :
*******************************************************************************/
#include "MyDefine.h"

u8  AnalyzeBuf[RECORD_DEPTH*2];
//            [0]:Record position
//            [1]:MOSIAnalysis data
//            [2]:MISOAnalysis data

uc16 BaudRate[12] = { 48, 96, 144, 192, 384, 560, 576, 1152, 2304, 2500, 4608, 9216 }; // Data scaled down 100 times
u32  AnalyzeTime[RECORD_DEPTH/2];

/*******************************************************************************
 * FunctionName : AnalyzeFrame
 * Description  : Protocol analysis data frame
 * Param        : u8 Type  Protocol type
*******************************************************************************/
void AnalyzeFrame(u8 Type)
{
    ClearFrameMarks();
    switch(Type)
    {
    case IN_SPI:
        SPI_AnalyzeFrame();
        break;
    case IN_I2C:
        IIC_AnalyzeFrame();
        break;
    case IN_UART:
        UART_AnalyzeFrame();
        break;
    case IN_USB:
        USB_AnalyzeFrame();
        break;
    case IN_CAN:
        CAN_AnalyzeFrame();
        break;
    case IN_DMX:
        DMX_AnalyzeFrame();
        break;
    case IN_SWD:
        SWD_AnalyzeFrame();
        break;
    default:
        break;
    }
}

/*******************************************************************************
 * FunctionName : Show_AnalyzeData
 * Description  : Show protocol analysis data
 * Param        : u8 Type 
*******************************************************************************/
void Show_AnalyzeData(u8 Type)
{
    switch(Type)
    {
    case IN_SPI:
        Show_SPI_AnalyzeData();
        break;
    case IN_I2C:
        Show_I2C_AnalyzeData();
        break;
    case IN_UART:
        Show_UART_AnalyzeData();
        break;
    case IN_USB:
        Show_USB_AnalyzeData();
        break;
    case IN_CAN:
        Show_CAN_AnalyzeData();
        break;
    case IN_DMX:
        Show_DMX_AnalyzeData();
        break;
    case IN_SWD:
        Show_SWD_AnalyzeData();
        break;
    default:
        break;
    }
}

/*******************************************************************************
 * Frame store shared by the USB, CAN and SWD decoders
 *
 * A frame is a record of FR_STRIDE bytes in AnalyzeBuf. The samples of a frame
 * are flagged with bit 6 of the sample info byte, which the waveform renderer
 * draws as the protocol box. AnalyzeTime holds the time spent up to the end of
 * each frame, used to find the first frame shown on screen.
*******************************************************************************/
#define FR_STRIDE  16
#define FR_MAX     (RECORD_DEPTH * 2 / FR_STRIDE)

static u16 gFrCnt = 0;
uc8 HexCh[] = "0123456789ABCDEF";

void ClearFrameMarks(void)
{
    u16 i;

    for(i = 0; i < RECORD_DEPTH; i++) gSamplBuf[4 * i] &= 0x3F;
}

static void FrBegin(void)
{
    memset(AnalyzeBuf, 0, RECORD_DEPTH * 2);
    memset(AnalyzeTime, 0, sizeof(AnalyzeTime));
    gFrCnt = 0;
}

// Flag samples s0..s1-1 and return the record, or 0 when full
static u8 *FrAdd(u16 s0, u16 s1)
{
    u16 s;
    u8  *r;

    if(gFrCnt >= FR_MAX) return 0;
    if(s1 > RECORD_DEPTH) s1 = RECORD_DEPTH;
    if(s1 <= s0) s1 = s0 + 1;
    for(s = s0; s < s1; s++) gSamplBuf[4 * s] |= 0x40;
    AnalyzeTime[gFrCnt] = s1;
    r = &AnalyzeBuf[gFrCnt * FR_STRIDE];
    r[14] = (u8)s0;                             // first sample, used by the export
    r[15] = (u8)(s0 >> 8);
    gFrCnt++;
    return r;
}

// Turn the stored end sample of each frame into the time since the previous end
static void FrEnd(void)
{
    u16 k, s, e, prev = TRI_START_NUM;
    u32 t;

    for(k = 0; k < gFrCnt; k++)
    {
        e = (u16)AnalyzeTime[k];
        t = 0;
        for(s = prev; s < e; s++) t += TransformTime(s + 1);
        AnalyzeTime[k] = t;
        if(e > prev) prev = e;
    }
}

static u16 FrStartCnt(u64 StartTime)
{
    u16 k;
    u64 sum = 0;

    for(k = 0; k < gFrCnt; k++)
    {
        sum += AnalyzeTime[k];
        if(sum > StartTime) return k;
    }
    return gFrCnt;
}

// Draw text only when all of it fits inside the box
static void FrText(u16 x, u16 y, u16 w, u8 *s)
{
    u16 n = 0;

    while(s[n]) n++;
    if((n == 0) || (n * 7 > w)) return;
    Disp_Str7x9(x, y, BLK, WHT, PRN, THIN, s);
}

static u8 FrByte(u8 *p, u8 v, u8 fmt)
{
    if(fmt == ASCII)
    {
        p[0] = (v >= 0x20 && v < 0x7F) ? v : '.';
        return 1;
    }
    if(fmt == DEX)
    {
        p[0] = '0' + v / 100;
        p[1] = '0' + (v / 10) % 10;
        p[2] = '0' + v % 10;
        return 3;
    }
    p[0] = HexCh[v >> 4];
    p[1] = HexCh[v & 15];
    return 2;
}

// Append up to n bytes, stop before max characters is exceeded
static u8 FrBytes(u8 *p, const u8 *src, u8 n, u8 fmt, u8 max)
{
    u8 i, len = 0, tmp[4], l;

    if(max > 27) max = 27;                     // callers use 28 byte buffers
    for(i = 0; i < n; i++)
    {
        l = FrByte(tmp, src[i], fmt);
        if(fmt != ASCII) l++;
        if(len + l > max) break;
        memcpy(&p[len], tmp, l);
        if(fmt != ASCII) p[len + l - 1] = ' ';
        len += l;
    }
    p[len] = 0;
    return len;
}

static u8 FrDec(u8 *p, u32 v)
{
    u8 t[10], n = 0, i;

    do
    {
        t[n++] = '0' + v % 10;
        v /= 10;
    } while(v);
    for(i = 0; i < n; i++) p[i] = t[n - 1 - i];
    p[n] = 0;
    return n;
}

static u8 FrHex(u8 *p, u32 v, u8 digits)
{
    u8 i;

    for(i = 0; i < digits; i++) p[i] = HexCh[(v >> (4 * (digits - 1 - i))) & 15];
    p[digits] = 0;
    return digits;
}

static void FrStr(u8 *p, const char *s)
{
    while(*s) *p++ = (u8)*s++;
    *p = 0;
}

// Walk the visible protocol boxes and call Draw for each one
static void FrShow(void (*Draw)(u8 *rec, u16 x, u16 w))
{
    u16 lp = 0, k, start = 0;

    k = FrStartCnt(gLastX_Time);
    while((lp < (SHOW_WIDTH - 1)) && (k < gFrCnt))
    {
        if(((gLCD_Backup[lp] & 0x10) == 0) && (gLCD_Backup[lp + 1] & 0x10))
        {
            start = lp + 1;
        }
        else if((gLCD_Backup[lp] & 0x10) && ((gLCD_Backup[lp + 1] & 0x10) == 0))
        {
            if(lp + 1 > start + 2) Draw(&AnalyzeBuf[k * FR_STRIDE], 40 + start + 2, lp - start - 1);
            k++;
        }
        lp++;
    }
    if((k < gFrCnt) && (gLCD_Backup[lp] & 0x10) && (lp > start + 2))
    {
        Draw(&AnalyzeBuf[k * FR_STRIDE], 40 + start + 2, lp - start - 1);
    }
}

/*******************************************************************************
 * DMX512: CH1, 250 kbaud, 8N2, LSB first. Break box, then slot boxes
 *   rec: [0] 0 break, 1 slot; [1] value; [2..3] slot index or break us; [4] bit0 stop error
*******************************************************************************/
#define DMX_BIT     400     // 250 kbaud in 10 ns units
#define DMX_FERR    1       // flag: stop bit low

// Time of sample i relative to sample base, advanced by walking durations
static u16 DmxAt(u16 j, u32 *tj, u32 t, u16 end)
{
    while((j + 1 < end) && (*tj + TransformTime(j + 1) <= t))
    {
        *tj += TransformTime(j + 1);
        j++;
    }
    return j;
}

void DMX_AnalyzeFrame(void)
{
    u16 i, j, k, end, idx = 0;
    u32 d, tj, t;
    u8  v, ok, prev, st, *r;

    FrBegin();
    for(end = TRI_START_NUM + 1; end < RECORD_DEPTH; end++)     // first unused record
        if(TransStatusInfo(end) & FPGA_EMPTY) break;
    prev = TransStatusData(TRI_START_NUM) & 1;
    for(i = TRI_START_NUM + 1; i + 1 < end; i++)
    {
        st = TransStatusData(i) & 1;
        if(!(prev && !st)) { prev = st; continue; }
        prev = st;
        d = TransformTime(i + 1);                    // low time
        if(d >= RX(DMX_BREAK))
        {
            r = FrAdd(i, i + 1);
            if(r)
            {
                r[0] = 0;
                d = NSEC(d) / 1000;
                r[2] = (u8)d;
                r[3] = (u8)(d >> 8);
            }
            idx = 0;
            continue;
        }
        // sample 8 data bits LSB first and the stop bit at bit centres
        j = i;
        tj = 0;
        v = 0;
        for(k = 0; k < 8; k++)
        {
            t = RX(DMX_BIT) * (k + 1) + RX(DMX_BIT) / 2;
            j = DmxAt(j, &tj, t, end);
            if(TransStatusData(j) & 1) v |= (u8)(1 << k);
        }
        j = DmxAt(j, &tj, RX(DMX_BIT) * 9 + RX(DMX_BIT) / 2, end);
        ok = TransStatusData(j) & 1;
        if((j + 1 >= end) && !ok) break;             // capture ended inside the slot
        r = FrAdd(i, j);
        if(r)
        {
            r[0] = 1;
            r[1] = v;
            r[2] = (u8)idx;
            r[3] = (u8)(idx >> 8);
            r[4] = ok ? 0 : DMX_FERR;
        }
        idx++;
        i = j;
        prev = ok;
    }
    FrEnd();
}

static void DmxDraw(u8 *rec, u16 x, u16 w)
{
    u8 s[12], n;

    if(rec[0] == 0)
    {
        FrStr(s, "BREAK");
        FrText(x, 102, w, s);
        n = FrDec(s, ((u16)rec[2] | ((u16)rec[3] << 8)));
        s[n] = 'u';
        s[n + 1] = 0;
        FrText(x, 77, w, s);
        return;
    }
    n = FrByte(s, rec[1], gInputSubParam[IN_DMX][IN_DMX_FORMAT]);
    s[n] = (rec[4] & DMX_FERR) ? '!' : 0;
    s[n + 1] = 0;
    FrText(x, 102, w, s);
    if(rec[2] | rec[3])
    {
        n = FrDec(s, (u16)rec[2] | ((u16)rec[3] << 8));
        FrText(x, 77, w, s);
    }
    else
    {
        FrStr(s, "SC");
        FrText(x, 77, w, s);
    }
}

void Show_DMX_AnalyzeData(void)
{
    FrShow(DmxDraw);
}

/*******************************************************************************
 * SPI: CH1 MOSI, CH2 MISO, CH3 SCK, CH4 CS
 *   rec: [0] MOSI, [1] MISO, [2] bits sampled
*******************************************************************************/
static void SpiPut(u16 s0, u16 s1, u8 mosi, u8 miso, u8 nb)
{
    u8 *r = FrAdd(s0, s1);

    if(r == 0) return;
    r[0] = mosi;
    r[1] = miso;
    r[2] = nb;
}

// First unused record
static u16 FrLimit(void)
{
    u16 e;

    for(e = TRI_START_NUM + 1; e < RECORD_DEPTH; e++)
        if(TransStatusInfo(e) & FPGA_EMPTY) break;
    return e;
}

void SPI_AnalyzeFrame(void)
{
    u8  cs = gInputSubParam[IN_SPI][SPI_CS_POLAR];
    u8  pol = gInputSubParam[IN_SPI][SPI_CLK_POLAR];
    u8  phase = gInputSubParam[IN_SPI][SPI_CLK_PHASE];
    u8  order = gInputSubParam[IN_SPI][SPI_BIT_ORDER];
    u8  size = gInputSubParam[IN_SPI][SPI_WORD_SIZE];
    u8  act = 0, st, now, last = pol, edges = 0, k = 0, nb = 0, mosi = 0, miso = 0, smp;
    u16 i, s0 = 0, lim = FrLimit();

    FrBegin();
    for(i = TRI_START_NUM; i < lim; i++)
    {
        st = TransStatusData(i);
        now = (st >> 2) & 1;
        if(((st >> 3) & 1) != cs)               // CS inactive
        {
            if(act) SpiPut(s0, i, mosi, miso, nb);
            act = 0;
            last = now;
            continue;
        }
        smp = 0;
        if(!act && (last == pol) && (now != pol))
        {
            act = 1;
            s0 = i;
            mosi = miso = k = nb = 0;
            edges = 1;
            smp = (phase == 0);
        }
        else if(act && (now != last))
        {
            edges++;
            smp = phase ? (now == pol) : (now != pol);
        }
        if(smp)
        {
            mosi |= order ? ((st & 1) << k) : ((st & 1) << (7 - k));
            miso |= order ? (((st >> 1) & 1) << k) : (((st >> 1) & 1) << (7 - k));
            if(k < 7) k++;
            nb++;
        }
        if(act && (edges >= size * 2))          // word complete
        {
            SpiPut(s0, i, mosi, miso, nb);
            act = 0;
        }
        last = now;
    }
    FrEnd();
}

static void SpiDraw(u8 *rec, u16 x, u16 w)
{
    u8 s[12], fmt = gInputSubParam[IN_SPI][SPI_DATA_FORMAT];

    s[FrByte(s, rec[0], fmt)] = 0;
    FrText(x, 102, w, s);
    s[FrByte(s, rec[1], fmt)] = 0;
    FrText(x, 77, w, s);
}

void Show_SPI_AnalyzeData(void)
{
    FrShow(SpiDraw);
}

/*******************************************************************************
 * I2C: CH1 SDA, CH2 SCL
 *   rec: [0] byte, [1] bit0 start, bit1 read, bit2 ack
*******************************************************************************/
#define I2_START  1
#define I2_READ   2
#define I2_ACK    4

void IIC_AnalyzeFrame(void)
{
    u8  sda, scl, sdaL = 1, sclL = 1, act = 0, start = 0, ack = 0, k = 0, b = 0, sk = 0, *r;
    u16 i, s0 = 0, lim = FrLimit();

    FrBegin();
    for(i = TRI_START_NUM; i < lim; i++)
    {
        sda = TransStatusData(i) & 1;
        scl = (TransStatusData(i) >> 1) & 1;
        if((k == 0) && scl && sclL && sdaL && !sda)         // start
        {
            act = 1;
            start = 1;
        }
        if((ack == 0) && scl && sclL && !sdaL && sda)       // stop
        {
            act = 0;
            k = 0;
            b = 0;
            sk = 0;
        }
        if(act)
        {
            if(scl ^ sclL)
            {
                if((k == 0) && scl) { sk = 1; s0 = i; }
                if(scl)
                {
                    k++;
                    if(k < 9) b |= (u8)(sda << (8 - k));
                    else if(k == 9) ack = sda ? 0 : 1;
                }
            }
            if((k == 9) && sk)
            {
                r = FrAdd(s0, i + 1);
                if(r)
                {
                    r[0] = b;
                    r[1] = (start ? I2_START : 0) | (((start) && (b & 1)) ? I2_READ : 0) | (ack ? I2_ACK : 0);
                }
                start = 0;
                k = 0;
                b = 0;
                sk = 0;
            }
        }
        sdaL = sda;
        sclL = scl;
    }
    FrEnd();
}

static void IicDraw(u8 *rec, u16 x, u16 w)
{
    u8 s[16], n = 0, b = rec[0];

    if(rec[1] & I2_START)
    {
        s[n++] = (rec[1] & I2_READ) ? 'r' : 'w';
        s[n++] = ':';
        if(gInputSubParam[IN_I2C][I2C_ADD_FORMAT]) b &= 0xFE;     // address without R/W bit
    }
    n += FrByte(&s[n], b, gInputSubParam[IN_I2C][I2C_DATA_FORMAT]);
    FrStr(&s[n], (rec[1] & I2_ACK) ? " ACK" : " NAK");
    FrText(x, 102, w, s);
}

void Show_I2C_AnalyzeData(void)
{
    FrShow(IicDraw);
}

/*******************************************************************************
 * UART: CH1, sampled at bit centres from each start edge
 *   rec: [0] byte, [1] bit0 stop bit high
*******************************************************************************/
void UART_AnalyzeFrame(void)
{
    u8  nd = gInputSubParam[IN_UART][UART_DATA_BITS];
    u8  par = (gInputSubParam[IN_UART][UART_PARITY_TYPE] != NONE);
    u8  msb = (gInputSubParam[IN_UART][UART_BIT_ORDER] != LSB);
    u8  last = 1, lv, v, k, ok = 1, *r;
    u16 i, j, lim = FrLimit();
    u32 bit = RX(1000000 / BaudRate[gInputSubParam[IN_UART][UART_BAUD_RATE]]);
    u32 t = 0, tj, ts, busy = 0;

    FrBegin();
    for(i = TRI_START_NUM; i + 1 < lim; i++)
    {
        lv = TransStatusData(i) & 1;
        if(last && !lv && (t >= busy))
        {
            j = i;
            tj = t;
            v = 0;
            for(k = 0; k < nd + par + 1; k++)       // data, parity, stop
            {
                ts = t + bit * (k + 1) + bit / 2;
                while((j + 1 < lim) && (tj + TransformTime(j + 1) <= ts))
                {
                    tj += TransformTime(j + 1);
                    j++;
                }
                lv = TransStatusData(j) & 1;
                if(k < nd) v |= msb ? (lv << (nd - 1 - k)) : (lv << k);
                else ok = lv;                       // last sample is the stop bit
            }
            busy = t + bit * (nd + par + 1);
            r = FrAdd(i, j);
            if(r)
            {
                r[0] = v;
                r[1] = ok;
            }
        }
        last = TransStatusData(i) & 1;
        t += TransformTime(i + 1);
    }
    FrEnd();
}

static void UartDraw(u8 *rec, u16 x, u16 w)
{
    u8 s[8], n;

    n = FrByte(s, rec[0], gInputSubParam[IN_UART][UART_DATA_FORMAT]);
    s[n] = rec[1] ? 0 : '!';
    s[n + 1] = 0;
    FrText(x, 102, w, s);
}

void Show_UART_AnalyzeData(void)
{
    FrShow(UartDraw);
}

/*******************************************************************************
 * SWD: CH1 = SWCLK, CH2 = SWDIO, SWDIO is sampled at each rising SWCLK edge
 *
 * Record: [0] 0 = packet, 1 = line reset
 *         [1] request: bit0 APnDP, bit1 RnW, bits3:2 A[3:2]
 *         [2] ACK (1 OK, 2 WAIT, 4 FAULT)
 *         [3] bit0 data valid, bit1 data parity ok, bit2 JTAG to SWD sequence
 *         [4..7] data word
*******************************************************************************/
#define SW_IDLE  0
#define SW_REQ   1
#define SW_TRN   2
#define SW_ACK   3
#define SW_RD    4
#define SW_WTRN  5
#define SW_WR    6
#define SW_END   7

typedef struct
{
    u8  mode, n, req, ack, par, ones, sel, fl;
    u16 s0, onesS, hist, histRun;
    u32 data;
} SwdCtx;

static SwdCtx sw;

static void SwdEmit(u8 type, u16 s0, u16 s1)
{
    u8 *r = FrAdd(s0, s1);

    if(r == 0) return;
    r[0] = type;
    r[1] = sw.req;
    r[2] = sw.ack;
    r[3] = sw.fl;
    r[4] = (u8)sw.data;
    r[5] = (u8)(sw.data >> 8);
    r[6] = (u8)(sw.data >> 16);
    r[7] = (u8)(sw.data >> 24);
}

static u8 SwdParity32(u32 v)
{
    v ^= v >> 16;
    v ^= v >> 8;
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return (u8)(v & 1);
}

static void SwdBit(u8 bit, u16 i)
{
    u8 prev = sw.ones;
    u8 bad = 0;

    if(bit)
    {
        if(sw.ones == 0)
        {
            sw.onesS = i;
            sw.histRun = sw.hist;
        }
        if(sw.ones < 255) sw.ones++;
    }
    else
    {
        sw.ones = 0;
        if(prev >= 50)                         // line reset ends with a zero
        {
            sw.req = 0; sw.ack = 0; sw.data = 0;
            sw.fl = ((sw.histRun >> 3) == 0x079E) ? 0x04 : 0;
            SwdEmit(1, sw.onesS, i);
            sw.mode = SW_IDLE;
        }
    }
    sw.hist = (sw.hist >> 1) | ((u16)bit << 15);

    switch(sw.mode)
    {
    case SW_IDLE:
        if(bit && (sw.ones == 1))
        {
            sw.mode = SW_REQ;
            sw.n = 1;
            sw.req = 0;
            sw.par = 0;
            sw.s0 = i;
        }
        break;
    case SW_REQ:
        switch(sw.n)
        {
        case 1: sw.req |= bit;       break;
        case 2: sw.req |= bit << 1;  break;
        case 3: sw.req |= bit << 2;  break;
        case 4: sw.req |= bit << 3;  break;
        case 5: sw.par = bit;        break;
        case 6: if(bit)  bad = 1;    break;     // stop bit is 0
        default:
            if(!bit) bad = 1;                   // park bit is 1
            else if((((sw.req) ^ (sw.req >> 1) ^ (sw.req >> 2) ^ (sw.req >> 3)) & 1) != sw.par) bad = 1;
            break;
        }
        if(bad) sw.mode = SW_IDLE;
        else if(sw.n == 7) sw.mode = SW_TRN;
        sw.n++;
        break;
    case SW_TRN:
        sw.mode = SW_ACK;
        sw.n = 0;
        sw.ack = 0;
        break;
    case SW_ACK:
        sw.ack |= bit << sw.n;
        if(++sw.n == 3)
        {
            sw.data = 0;
            sw.fl = 0;
            sw.n = 0;
            if(sw.ack == 1)
            {
                sw.mode = (sw.req & 2) ? SW_RD : SW_WTRN;
            }
            else
            {
                SwdEmit(0, sw.s0, i);
                sw.mode = SW_END;
                sw.ones = 0;
            }
        }
        break;
    case SW_WTRN:
        sw.mode = SW_WR;
        break;
    case SW_END:                                // turnaround after read or error
        sw.mode = SW_IDLE;
        sw.ones = 0;
        break;
    default:                                    // SW_RD, SW_WR
        if(sw.n < 32)
        {
            if(bit) sw.data |= (u32)1 << sw.n;
        }
        else
        {
            sw.fl = 0x01 | ((SwdParity32(sw.data) == bit) ? 0x02 : 0);
            SwdEmit(0, sw.s0, i);
            sw.mode = (sw.mode == SW_RD) ? SW_END : SW_IDLE;
            sw.ones = 0;
        }
        sw.n++;
        break;
    }
}

void SWD_AnalyzeFrame(void)
{
    u8  st, clk, clkL, dioL;
    u16 i;

    FrBegin();
    memset(&sw, 0, sizeof(sw));
    st = TransStatusData(TRI_START_NUM);
    clkL = st & 1;
    dioL = (st >> 1) & 1;
    for(i = TRI_START_NUM + 1; i < RECORD_DEPTH; i++)
    {
        st = TransStatusData(i);
        clk = st & 1;
        if(clk && !clkL) SwdBit(dioL, i);       // SWDIO just before the edge
        clkL = clk;
        dioL = (st >> 1) & 1;
    }
    FrEnd();
}

static void SwdDraw(u8 *rec, u16 x, u16 w)
{
    u8  s[24], ap = rec[1] & 1, rd = (rec[1] >> 1) & 1, a = (rec[1] >> 2) & 3;
    u8  fmt = gInputSubParam[IN_SWD][IN_SWD_FORMAT];
    u32 d;

    if(rec[0])
    {
        FrStr(s, (rec[3] & 4) ? "J>S RST" : "RESET");
        FrText(x, 102, w, s);
        return;
    }
    if(ap)
    {
        FrStr(s, rd ? "AP RD " : "AP WR ");
        s[6] = HexCh[a * 4];
        s[7] = 0;
    }
    else if(rd)
    {
        FrStr(s, (a == 0) ? "IDCODE" : (a == 1) ? "CTRL/STAT" : (a == 2) ? "RESEND" : "RDBUFF");
    }
    else
    {
        FrStr(s, (a == 0) ? "ABORT" : (a == 1) ? "CTRL/STAT" : (a == 2) ? "SELECT" : "WR 0xC");
    }
    FrText(x, 102, w, s);

    if(rec[2] == 1)
    {
        d = rec[4] | ((u32)rec[5] << 8) | ((u32)rec[6] << 16) | ((u32)rec[7] << 24);
        if(fmt == DEX) FrDec(s, d);
        else           FrHex(s, d, 8);
        if(!(rec[3] & 2)) strcat((char *)s, "!");
    }
    else
    {
        FrStr(s, (rec[2] == 2) ? "WAIT" : (rec[2] == 4) ? "FAULT" : "ACK?");
    }
    FrText(x, 77, w, s);
}

void Show_SWD_AnalyzeData(void)
{
    FrShow(SwdDraw);
}

/*******************************************************************************
 * CAN: CH1 = bus level, dominant = 0 (CH1 inverted when Invert Signal is on)
 *
 * Record: [0] bit0 extended, bit1 RTR, bit2 CRC ok, bit3 error, bit4 ACK seen
 *         [1] DLC, [2..5] identifier, [6..13] data bytes
*******************************************************************************/
#define CAN_EXT   0x01
#define CAN_RTR   0x02
#define CAN_CRCOK 0x04
#define CAN_ERR   0x08
#define CAN_ACK   0x10

uc32 CanBitTime[8] = { 100, 125, 200, 400, 800, 1000, 2000, 5000 };   // 10 ns units

typedef struct
{
    u8  st, last, same, tailChk, tailN, ext, rtr, dlc, fl;
    u16 cn, hdr, dEnd, cEnd, rec, crc, crcRx, s0, delimS;
    u32 id;
    u8  data[8];
} CanCtx;

static CanCtx cx;

static u16 CanCrc(u16 crc, u8 b)
{
    u8 n = ((crc >> 14) & 1) ^ b;

    crc = (crc << 1) & 0x7FFF;
    if(n) crc ^= 0x4599;
    return crc;
}

static void CanEmit(u16 s1)
{
    u8 *r;

    if((cx.s0 == TRI_START_NUM) && !(cx.fl & CAN_CRCOK))    // partial frame at capture start
    {
        cx.st = 0;
        return;
    }
    r = FrAdd(cx.s0, s1);
    if(r != 0)
    {
        r[0] = cx.fl | (cx.ext ? CAN_EXT : 0) | (cx.rtr ? CAN_RTR : 0);
        r[1] = cx.dlc;
        r[2] = (u8)cx.id;
        r[3] = (u8)(cx.id >> 8);
        r[4] = (u8)(cx.id >> 16);
        r[5] = (u8)(cx.id >> 24);
        memcpy(&r[6], cx.data, 8);
    }
    cx.st = 0;
}

static void CanFeed(u8 b, u16 rs)
{
    u16 p;
    u8  nb;

    if(cx.st == 0)
    {
        if(b == 0 && cx.rec >= 7)
        {
            u16 rec = cx.rec;

            memset(&cx, 0, sizeof(cx));
            cx.rec = rec;
            cx.st = 1;
            cx.s0 = rs;
            cx.last = 0;
            cx.same = 1;
            cx.cn = 1;
            cx.hdr = cx.dEnd = cx.cEnd = 0xFFFF;
            cx.crc = CanCrc(0, 0);
        }
        else if(b)
        {
            if(cx.rec < 0xFFFF) cx.rec++;
        }
        else
        {
            cx.rec = 0;
        }
        return;
    }

    if((cx.st == 1) || cx.tailChk)
    {
        if(cx.same == 5)                       // stuff bit
        {
            if(b == cx.last)
            {
                cx.fl |= CAN_ERR;
                CanEmit(rs);
                cx.rec = 0;
                return;
            }
            cx.last = b;
            cx.same = 1;
            if(cx.tailChk)
            {
                cx.tailChk = 0;
                cx.st = 2;
                cx.tailN = 0;
            }
            return;
        }
        if(b == cx.last) cx.same++;
        else { cx.last = b; cx.same = 1; }
        if(cx.tailChk)
        {
            cx.tailChk = 0;
            cx.st = 2;
            cx.tailN = 0;
        }
    }

    if(cx.st == 1)
    {
        p = cx.cn++;
        if(p < cx.dEnd) cx.crc = CanCrc(cx.crc, b);
        if(p <= 11)                 cx.id = (cx.id << 1) | b;
        else if(p == 12)            cx.rtr = b;
        else if(p == 13)            cx.ext = b;
        else if(!cx.ext)
        {
            if(p >= 15 && p <= 18)  cx.dlc = (cx.dlc << 1) | b;
        }
        else
        {
            if(p <= 31)             cx.id = (cx.id << 1) | b;
            else if(p == 32)        cx.rtr = b;
            else if(p >= 35 && p <= 38) cx.dlc = (cx.dlc << 1) | b;
        }
        nb = cx.ext ? 38 : 18;
        if(p == nb)                            // last DLC bit
        {
            cx.hdr = p + 1;
            nb = (cx.rtr || cx.dlc == 0) ? 0 : ((cx.dlc > 8) ? 8 : cx.dlc);
            cx.dEnd = cx.hdr + 8 * nb;
            cx.cEnd = cx.dEnd + 15;
        }
        else if((p >= cx.hdr) && (p < cx.dEnd))
        {
            nb = (p - cx.hdr) >> 3;
            cx.data[nb] = (cx.data[nb] << 1) | b;
        }
        else if((p >= cx.dEnd) && (p < cx.cEnd))
        {
            cx.crcRx = (cx.crcRx << 1) | b;
            if(p + 1 == cx.cEnd)
            {
                if(cx.crcRx == cx.crc) cx.fl |= CAN_CRCOK;
                cx.tailChk = 1;
            }
        }
        return;
    }

    if(cx.tailN == 0)                          // CRC delimiter
    {
        cx.delimS = rs;
        if(b == 0) cx.fl |= CAN_ERR;
        cx.tailN = 1;
    }
    else                                       // ACK slot
    {
        if(b == 0) cx.fl |= CAN_ACK;
        CanEmit(cx.delimS);
        cx.rec = b ? 1 : 0;
    }
}

static void CanRun(u8 lvl, u32 dur, u16 rs, u32 T)
{
    u32 nb = (dur + T / 2) / T, k;

    if(nb == 0) return;
    if((cx.st == 0) && lvl)
    {
        nb += cx.rec;
        cx.rec = (nb > 0xFFFF) ? 0xFFFF : (u16)nb;
        return;
    }
    if(nb > 40) nb = 40;
    for(k = 0; k < nb; k++) CanFeed(lvl, rs);
}

void CAN_AnalyzeFrame(void)
{
    u8  inv = gInputSubParam[IN_CAN][IN_CAN_INVERT];
    u8  lvl, runL;
    u16 i, runS;
    u32 T = RX(CanBitTime[gInputSubParam[IN_CAN][IN_CAN_RATE]]), runD;

    FrBegin();
    memset(&cx, 0, sizeof(cx));
    cx.rec = 7;                                // assume an idle bus before the capture
    runS = TRI_START_NUM;
    runL = (TransStatusData(TRI_START_NUM) & 1) ^ inv;
    runD = 0;
    for(i = TRI_START_NUM; i < RECORD_DEPTH; i++)
    {
        lvl = (TransStatusData(i) & 1) ^ inv;
        if(lvl != runL)
        {
            CanRun(runL, runD, runS, T);
            runL = lvl;
            runS = i;
            runD = 0;
        }
        runD += TransformTime(i + 1);
    }
    CanRun(runL, runD, runS, T);
    FrEnd();
}

static void CanDraw(u8 *rec, u16 x, u16 w)
{
    u8  s[28], n, fmt = gInputSubParam[IN_CAN][IN_CAN_FORMAT];
    u32 id = rec[2] | ((u32)rec[3] << 8) | ((u32)rec[4] << 16) | ((u32)rec[5] << 24);

    if(rec[0] & CAN_ERR)
    {
        FrStr(s, "ERR");
        FrText(x, 102, w, s);
        return;
    }
    n = (rec[0] & CAN_EXT) ? FrHex(s, id, 8) : FrHex(s, id, 3);
    if(rec[0] & CAN_RTR) FrStr(&s[n], " RTR");
    else
    {
        s[n++] = ' ';
        s[n++] = 'L';
        FrDec(&s[n], rec[1]);
    }
    if(!(rec[0] & CAN_CRCOK)) strcat((char *)s, "!");
    FrText(x, 102, w, s);
    if(!(rec[0] & CAN_RTR) && rec[1])
    {
        FrBytes(s, &rec[6], (rec[1] > 8) ? 8 : rec[1], fmt, w / 7);
        FrText(x, 77, w, s);
    }
}

void Show_CAN_AnalyzeData(void)
{
    FrShow(CanDraw);
}

/*******************************************************************************
 * USB: CH1 = D+, CH2 = D-, low speed (1.5 Mbit/s) or full speed (12 Mbit/s)
 *
 * Record: [0] PID byte
 *         [1] bit0 PID ok, bit1 CRC ok, bit2 stuffing error, bit3 length error
 *         [2] token: 1, data: 2, handshake: 3, special: 0
 *         [3..4] token: address, endpoint; SOF: frame number; data: length
 *         [6..13] first payload bytes
*******************************************************************************/
#define UF_PIDOK  0x01
#define UF_CRCOK  0x02
#define UF_STUFF  0x04
#define UF_LEN    0x08

#define U_J    0
#define U_K    1
#define U_SE0  2
#define U_SE1  3

#define UM_IDLE  0
#define UM_PKT   1

typedef struct
{
    u8  mode, idleJ, bitIdx, ones, k, cur, fl, pid, nb;
    u8  head[10];
    u16 s0, crc16;
    u32 nbytes;
    u8  tok[2];
    u8  ls;
    u32 num;
} UsbCtx;

static UsbCtx us;

static void UsbAbort(void)
{
    us.mode = UM_IDLE;
    us.idleJ = 0;
}

static u8 UsbCrc5(u16 v11)
{
    u8 crc = 0x1F, i, b;

    for(i = 0; i < 11; i++)
    {
        b = (v11 >> i) & 1;
        if(((crc >> 4) ^ b) & 1) crc = ((crc << 1) ^ 0x05) & 0x1F;
        else                     crc = (crc << 1) & 0x1F;
    }
    return crc ^ 0x1F;
}

static u8 Rev5(u8 v)
{
    return ((v & 1) << 4) | ((v & 2) << 2) | (v & 4) | ((v & 8) >> 2) | ((v & 16) >> 4);
}

static void UsbFeed(u8 bit)
{
    u8 j;

    if(us.bitIdx < 7)
    {
        if(bit) { UsbAbort(); return; }
        us.bitIdx++;
        return;
    }
    if(us.bitIdx == 7)
    {
        if(!bit) { UsbAbort(); return; }
        us.bitIdx = 8;
        us.ones = 1;
        return;
    }
    if(us.ones == 6)                            // stuffed zero
    {
        if(bit) us.fl |= UF_STUFF;
        us.ones = 0;
        return;
    }
    if(bit) us.ones++;
    else    us.ones = 0;
    us.cur |= bit << us.k;
    if(++us.k == 8)
    {
        if(us.nbytes == 0)
        {
            us.pid = us.cur;
            us.crc16 = 0xFFFF;
        }
        else
        {
            if(us.nbytes <= 10) us.head[us.nbytes - 1] = us.cur;
            us.crc16 ^= us.cur;
            for(j = 0; j < 8; j++) us.crc16 = (us.crc16 & 1) ? ((us.crc16 >> 1) ^ 0xA001) : (us.crc16 >> 1);
        }
        us.nbytes++;
        us.k = 0;
        us.cur = 0;
    }
}

static void UsbFinish(u16 s1)
{
    u8  *r;
    u8  grp, fl = us.fl;
    u32 pay;
    u16 v;

    if(us.nbytes == 0)
    {
        UsbAbort();
        return;
    }
    if((us.pid & 0x0F) == ((~us.pid >> 4) & 0x0F)) fl |= UF_PIDOK;
    if(us.k != 0) fl |= UF_LEN;
    grp = us.pid & 3;
    r = FrAdd(us.s0, s1);
    if(r != 0)
    {
        r[0] = us.pid;
        r[2] = (grp == 1) ? 1 : (grp == 3) ? 2 : (grp == 2) ? 3 : 0;
        if(grp == 1)                            // token or SOF
        {
            if(us.nbytes == 3)
            {
                v = us.head[0] | ((u16)us.head[1] << 8);
                if(UsbCrc5(v & 0x7FF) == Rev5((us.head[1] >> 3) & 0x1F)) fl |= UF_CRCOK;
                if((us.pid & 0x0F) == 0x05)         // SOF
                {
                    r[3] = us.head[0];
                    r[4] = us.head[1] & 7;
                }
                else
                {
                    r[3] = us.head[0] & 0x7F;
                    r[4] = (us.head[0] >> 7) | ((us.head[1] & 7) << 1);
                }
            }
        }
        else if(grp == 3)                       // data
        {
            if(us.nbytes >= 3)
            {
                pay = us.nbytes - 3;
                if(us.crc16 == 0xB001) fl |= UF_CRCOK;
                r[3] = (u8)pay;
                r[4] = (u8)(pay >> 8);
                memcpy(&r[6], us.head, (pay > 8) ? 8 : pay);
            }
        }
        else
        {
            fl |= UF_CRCOK;
        }
        r[1] = fl;
    }
    UsbAbort();
}

// One line state run: class, length in counts, first sample
static void UsbConsume(u8 c, u32 d, u16 s)
{
    u32 nb = (d * 3 + us.num / 2) / us.num, k;

    if(us.mode == UM_IDLE)
    {
        if(c == U_J) us.idleJ = 1;
        else if((c == U_K) && us.idleJ)
        {
            us.mode = UM_PKT;
            us.s0 = s;
            us.bitIdx = 0;
            us.k = 0;
            us.cur = 0;
            us.ones = 0;
            us.fl = 0;
            us.nbytes = 0;
            if(nb == 0) nb = 1;
        }
        else return;
    }
    if(us.mode != UM_PKT) return;

    if(c == U_SE0)
    {
        if(nb >= 1) UsbFinish(s);
        return;
    }
    if(c == U_SE1)
    {
        UsbAbort();
        return;
    }
    if(nb == 0) nb = 1;
    if(nb > 8) nb = 8;
    UsbFeed(0);
    if(us.mode != UM_PKT) return;
    for(k = 1; k < nb; k++)
    {
        UsbFeed(1);
        if(us.mode != UM_PKT) return;
    }
}

void USB_AnalyzeFrame(void)
{
    u8  c, st, dp, dm, cc = 0, have = 0, pv = 0, pc = 0;
    u16 i, cs = 0, ps = 0;
    u32 cd = 0, pd = 0, carry = 0, glitch, d;

    FrBegin();
    memset(&us, 0, sizeof(us));
    us.ls = (gInputSubParam[IN_USB][IN_USB_SPEED] == 0);
    us.num = RX(us.ls ? 200 : 25);              // bit time = num / 3 counts
    glitch = RX(us.ls ? 22 : 3);
    us.idleJ = 1;

    for(i = TRI_START_NUM; i <= RECORD_DEPTH; i++)
    {
        if(i < RECORD_DEPTH)
        {
            st = TransStatusData(i);
            dp = st & 1;
            dm = (st >> 1) & 1;
            if(us.ls) { u8 t = dp; dp = dm; dm = t; }    // J is D+ high at full speed
            c = (dp && !dm) ? U_J : (!dp && dm) ? U_K : (!dp && !dm) ? U_SE0 : U_SE1;
            d = TransformTime(i + 1);
        }
        else
        {
            c = 0xFF;
            d = 0;
        }
        if(have && (c == cc)) { cd += d; continue; }
        if(have)                                 // run cc is complete
        {
            if(cd < glitch) carry += cd;
            else
            {
                cd += carry;
                carry = 0;
                if(pv && (pc == cc)) pd += cd;
                else
                {
                    if(pv) UsbConsume(pc, pd, ps);
                    pc = cc; pd = cd; ps = cs; pv = 1;
                }
            }
        }
        cc = c; cd = d; cs = i; have = 1;
    }
    if(pv) UsbConsume(pc, pd, ps);
    FrEnd();
}

static const char *UsbName(u8 pid)
{
    switch(pid)
    {
    case 0x1: return "OUT";
    case 0x9: return "IN";
    case 0x5: return "SOF";
    case 0xD: return "SETUP";
    case 0x3: return "DATA0";
    case 0xB: return "DATA1";
    case 0x7: return "DATA2";
    case 0xF: return "MDATA";
    case 0x2: return "ACK";
    case 0xA: return "NAK";
    case 0xE: return "STALL";
    case 0x6: return "NYET";
    case 0xC: return "PRE";
    case 0x8: return "SPLIT";
    case 0x4: return "PING";
    default:  return "?";
    }
}

static void UsbDraw(u8 *rec, u16 x, u16 w)
{
    u8  s[28], n, pid = rec[0] & 0x0F, fmt = gInputSubParam[IN_USB][IN_USB_FORMAT];
    u8  grp = rec[0] & 3;
    u32 len;
    const char *name = UsbName(pid);

    FrStr(s, name);
    n = strlen((char *)s);
    if(grp == 1)
    {
        s[n++] = ' ';
        if(pid == 0x5) FrDec(&s[n], rec[3] | ((u16)rec[4] << 8));
        else
        {
            n += FrDec(&s[n], rec[3]);
            s[n++] = '.';
            FrDec(&s[n], rec[4]);
        }
    }
    else if(grp == 3)
    {
        len = rec[3] | ((u16)rec[4] << 8);
        s[n++] = ' ';
        n += FrDec(&s[n], len);
        s[n++] = 'B';
        s[n] = 0;
    }
    if(!(rec[1] & UF_PIDOK)) strcat((char *)s, "?");
    else if(!(rec[1] & UF_CRCOK)) strcat((char *)s, "!");
    FrText(x, 102, w, s);
    if((grp == 3) && (rec[3] | rec[4]))
    {
        len = rec[3] | ((u16)rec[4] << 8);
        FrBytes(s, &rec[6], (len > 8) ? 8 : (u8)len, fmt, w / 7);
        FrText(x, 77, w, s);
    }
}

void Show_USB_AnalyzeData(void)
{
    FrShow(UsbDraw);
}

/*******************************************************************************
 * Frame list export (CSV). The time column is added by the caller.
*******************************************************************************/
static u8 *CsvS(u8 *p, const char *t)
{
    *p++ = ',';
    while(*t) *p++ = (u8)*t++;
    return p;
}

static u8 *CsvD(u8 *p, u32 v)
{
    *p++ = ',';
    return p + FrDec(p, v);
}

static u8 *CsvH(u8 *p, u32 v, u8 digits)
{
    *p++ = ',';
    return p + FrHex(p, v, digits);
}

static u8 *CsvBytes(u8 *p, const u8 *d, u8 n)
{
    *p++ = ',';
    while(n--) p += FrHex(p, *d++, 2);
    return p;
}

// Header line, or 0 when the decoder has no frame list
const char *FrCsvHead(u8 Type)
{
    switch(Type)
    {
    case IN_CAN: return "Time(ns),Id,Ext,Rtr,Dlc,Data,CrcOk,Ack,Err\r\n";
    case IN_USB: return "Time(ns),Pid,Name,Info,Len,Data,Ok\r\n";
    case IN_DMX: return "Time(ns),Type,Slot,Value,FrameErr\r\n";
    case IN_SWD: return "Time(ns),Type,Port,Dir,Addr,Ack,Data,ParityOk\r\n";
    case IN_SPI: return "Time(ns),Mosi,Miso,Bits\r\n";
    case IN_I2C: return "Time(ns),Start,Addr,Rw,Byte,Ack\r\n";
    case IN_UART: return "Time(ns),Byte,StopOk\r\n";
    default:     return 0;
    }
}

// Fields of frame k after the time, NUL terminated (max 63 characters).
// Returns the first sample of the frame.
u16 FrCsvLine(u8 Type, u16 k, u8 *s)
{
    u8  *r = &AnalyzeBuf[k * FR_STRIDE];
    u8  *p = s, n, grp;
    u32 v;

    switch(Type)
    {
    case IN_CAN:
        v = r[2] | ((u32)r[3] << 8) | ((u32)r[4] << 16) | ((u32)r[5] << 24);
        p = CsvH(p, v, (r[0] & CAN_EXT) ? 8 : 3);
        p = CsvD(p, (r[0] & CAN_EXT) ? 1 : 0);
        p = CsvD(p, (r[0] & CAN_RTR) ? 1 : 0);
        p = CsvD(p, r[1]);
        n = (r[0] & CAN_RTR) ? 0 : (r[1] > 8) ? 8 : r[1];
        p = CsvBytes(p, &r[6], n);
        p = CsvD(p, (r[0] & CAN_CRCOK) ? 1 : 0);
        p = CsvD(p, (r[0] & CAN_ACK) ? 1 : 0);
        p = CsvD(p, (r[0] & CAN_ERR) ? 1 : 0);
        break;
    case IN_USB:
        grp = r[0] & 3;
        v = r[3] | ((u32)r[4] << 8);
        p = CsvH(p, r[0], 2);
        p = CsvS(p, UsbName(r[0] & 0x0F));
        *p++ = ',';
        if(grp == 1)                            // token or SOF
        {
            if((r[0] & 0x0F) == 0x05) p += FrDec(p, v);
            else
            {
                p += FrDec(p, r[3]);
                *p++ = '.';
                p += FrDec(p, r[4]);
            }
        }
        p = CsvD(p, (grp == 3) ? v : 0);
        n = (grp == 3) ? ((v > 8) ? 8 : (u8)v) : 0;
        p = CsvBytes(p, &r[6], n);
        p = CsvD(p, ((r[1] & (UF_PIDOK | UF_CRCOK)) == (UF_PIDOK | UF_CRCOK)) ? 1 : 0);
        break;
    case IN_DMX:
        v = r[2] | ((u32)r[3] << 8);
        if(r[0] == 0)                           // break, value in us
        {
            p = CsvS(p, "Break");
            p = CsvS(p, "");
            p = CsvD(p, v);
            p = CsvD(p, 0);
        }
        else
        {
            p = CsvS(p, "Slot");
            p = CsvD(p, v);
            p = CsvD(p, r[1]);
            p = CsvD(p, (r[4] & DMX_FERR) ? 1 : 0);
        }
        break;
    case IN_SWD:
        if(r[0] == 1)
        {
            p = CsvS(p, "Reset");
            break;
        }
        p = CsvS(p, "Packet");
        p = CsvS(p, (r[1] & 1) ? "AP" : "DP");
        p = CsvS(p, (r[1] & 2) ? "R" : "W");
        p = CsvH(p, ((r[1] >> 2) & 3) << 2, 1);
        p = CsvS(p, (r[2] == 1) ? "OK" : (r[2] == 2) ? "WAIT" : (r[2] == 4) ? "FAULT" : "?");
        if(r[2] == 1)
        {
            v = r[4] | ((u32)r[5] << 8) | ((u32)r[6] << 16) | ((u32)r[7] << 24);
            p = CsvH(p, v, 8);
            p = CsvD(p, (r[3] & 2) ? 1 : 0);
        }
        break;
    case IN_SPI:
        p = CsvH(p, r[0], 2);
        p = CsvH(p, r[1], 2);
        p = CsvD(p, r[2]);
        break;
    case IN_I2C:
        p = CsvD(p, r[1] & I2_START);
        if(r[1] & I2_START)
        {
            p = CsvH(p, r[0] >> 1, 2);
            p = CsvS(p, (r[1] & I2_READ) ? "R" : "W");
        }
        else
        {
            p = CsvS(p, "");
            p = CsvS(p, "");
        }
        p = CsvH(p, r[0], 2);
        p = CsvD(p, (r[1] & I2_ACK) ? 1 : 0);
        break;
    case IN_UART:
        p = CsvH(p, r[0], 2);
        p = CsvD(p, r[1] & 1);
        break;
    default:
        break;
    }
    *p = 0;
    return r[14] | ((u16)r[15] << 8);
}

u16 FrCount(void)
{
    return gFrCnt;
}

// Start of the first frame and end of the last, in 10 ns from the first record
u8 FrSpan(u64 *t0, u64 *t1)
{
    u16 k, s, s0 = (u16)AnalyzeBuf[14] | ((u16)AnalyzeBuf[15] << 8);
    u64 t = 0;

    if(gFrCnt == 0) return 0;
    for(s = TRI_START_NUM; s < s0; s++) t += TransformTime(s + 1);
    *t0 = t;
    t = 0;
    for(k = 0; k < gFrCnt; k++) t += AnalyzeTime[k];
    *t1 = t;
    return (t > *t0);
}
