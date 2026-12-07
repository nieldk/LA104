#ifndef __ANALYZE_H
#define __ANALYZE_H

#include "STM32F10x.h"

#define  ASCII_WIDTH   7   // 6
#define  DEX_WIDTH     21  // 18
#define  HEX_WIDTH     28  // 24

#define  ASCII         0
#define  DEX           1
#define  HEX           2

#define  LSB           0   // Low-order transfer
#define  MSB           1   // High-order transfer

void SPI_AnalyzeFrame(void);
void IIC_AnalyzeFrame(void);
void UART_AnalyzeFrame(void);
void Show_UART_AnalyzeData(void);
void Show_SPI_AnalyzeData(void);
void Show_I2C_AnalyzeData(void);
void DMX_AnalyzeFrame(void);
void Show_DMX_AnalyzeData(void);
void SWD_AnalyzeFrame(void);
void Show_SWD_AnalyzeData(void);
void CAN_AnalyzeFrame(void);
extern uc32 CanBitTime[];
extern uc16 BaudRate[];
#define DMX_BREAK   8800    // minimum break, 88 us, 10 ns units
void Show_CAN_AnalyzeData(void);
void USB_AnalyzeFrame(void);
void Show_USB_AnalyzeData(void);
void ClearFrameMarks(void);
u16  FrCount(void);
extern uc8 HexCh[];
u8   FrSpan(u64 *t0, u64 *t1);
const char *FrCsvHead(u8 Type);
u16  FrCsvLine(u8 Type, u16 k, u8 *s);
void AnalyzeFrame(u8 Type);
void Show_AnalyzeData(u8 Type);


#endif