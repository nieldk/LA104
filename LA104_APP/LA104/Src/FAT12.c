/**********************(C) COPYRIGHT 2017 e-Design Co.,Ltd.*********************
 * FileName    : FAT12.c
 * Description : File management system
 * Author      : SNAKE 
 * History     :
*******************************************************************************/
#include <string.h>
#include "FAT12.h"
#include "Bios.h"
#include "Func.h"
#include "Ext_Flash.h"


typedef struct
{
    u32 FAT1_BASE;          // FAT1Area start address
    u32 FAT2_BASE;          // FAT2Area start address
    u32 ROOT_BASE;          // Root directory start address
    u32 FILE_BASE;          // File area start address
    u32 FAT_LEN;
    u32 SEC_LEN;            // Sector length
    u32 FAT_END;            // End of chain
    u8  FAT1_SEC;           // FAT1Sector count
    u8  FAT2_SEC;
}FAT_InitTypeDef;

u8  Clash;

FAT_InitTypeDef FAT_V;

int Init_Fat_Value(void) 
{
    FAT_V.FAT1_BASE = FAT1_BASE_8M;
    FAT_V.FAT2_BASE = FAT2_BASE_8M;
    FAT_V.ROOT_BASE = ROOT_BASE_8M;
    FAT_V.FILE_BASE = FILE_BASE_8M;
    FAT_V.FAT1_SEC = FAT1_SEC_8M;
    FAT_V.FAT2_SEC = FAT1_SEC_8M;
    FAT_V.SEC_LEN = SEC_LEN_8M;
    FAT_V.FAT_LEN = FAT_LEN_8M;
    FAT_V.FAT_END = FAT_END_8M;

    return 0;
}

/*******************************************************************************
 * FunctionName : ReadDiskData
 * Description  : Read a disk page (256 Bytes), re-read after a USB read/write conflict
 * Param        : u8* pBuffer 
 * Param        : u32 ReadAddr 
 * Param        : u16 Lenght 
 * Return       : u8   
*******************************************************************************/
u8 ReadDiskData(u8 *pBuffer, u32 ReadAddr, u16 Lenght)
{
    u8 n = 0;

    while (1)
    {
        Clash = 0;
        ExtFlashDataRd(pBuffer, ReadAddr, Lenght);
        if (n++ > 6) return SEC_ERR;     // Return on timeout error
        if (Clash == 0) return OK;       // Return if no conflict occurred
    }
}

/*******************************************************************************
 * FunctionName : ProgDiskPage
 * Description  : Write a disk page (256 Bytes), rewrite after a USB read/write conflict
 * Param        : u8* pBuffer 
 * Param        : u32 ProgAddr 
 * Return       : u8   
*******************************************************************************/
u8 ProgDiskPage(u8 *pBuffer, u32 ProgAddr)
{
    u8   n = 0;

    while (1)
    {
        Clash = 0;
        ExtFlashSecWr(pBuffer, ProgAddr);
        if (n++ > 6) return SEC_ERR;     // Return on timeout error
        if (Clash == 0) return OK;       // Return if no conflict occurred
    }
}

/*******************************************************************************
 * FunctionName : NextCluster
 * Description  : Find the next linked cluster number and return, the current cluster number is saved at pointer+1
 * Param        : u16* pCluster 
 * Return       : u8   
*******************************************************************************/
u8 NextCluster(u16 *pCluster)
{
    u16 FatNum;
    u32 Addr;

    Addr = FAT_V.FAT1_BASE + (*pCluster + *pCluster / 2);

    *(pCluster + 1) = *pCluster;                                   // Save the previous cluster number
    *pCluster = 0;
    if ((*(pCluster + 1) >= FAT_V.FAT_END) || (*(pCluster + 1) < 2)) return SEC_ERR;
    if (ReadDiskData((u8 *)&FatNum, Addr, 2) != OK) return SEC_ERR;
    *pCluster = (*(pCluster + 1) & 1) ? (FatNum >> 4) : (FatNum & 0xFFF); //Point to the next cluster number
    return OK;
}

/*******************************************************************************
 * FunctionName : ReadFileSec
 * Description  : Read a file sector (512 Bytes), on return the pointer points to the next cluster number, 
 *                the current cluster number is saved at pointer+1
 * Param        : u8* pBuffer 
 * Param        : u16* pCluster 
 * Return       : u8   
*******************************************************************************/
u8 ReadFileSec(u8 *pBuffer, u16 *pCluster)
{
    u32 ReadAddr = FAT_V.FILE_BASE + FAT_V.SEC_LEN * (*pCluster - 2);

    if (ReadDiskData(pBuffer, ReadAddr, FAT_V.SEC_LEN) != OK) return SEC_ERR;
    if (NextCluster(pCluster) != 0) return FAT_ERR;                 // Get the next cluster number
    return OK;
}

/*******************************************************************************
 * FunctionName : ProgFileSec
 * Description  : Write a file sector (512/4096 Bytes), fill in the current FAT table and return the next cluster number found
 * Param        : u8* pBuffer 
 * Param        : u16* pCluster 
 * Return       : u8   
*******************************************************************************/
u8 ProgFileSec(u8 *pBuffer, u16 *pCluster)
{
    u16 Tmp;
    u32 ProgAddr = FAT_V.FILE_BASE + FAT_V.SEC_LEN * (*pCluster - 2);
    if (ProgDiskPage(pBuffer, ProgAddr) != OK) return SEC_ERR;

    if (NextCluster(pCluster) != 0) return FAT_ERR;                 // Get the next cluster number
    Tmp = *(pCluster + 1);
    if (*pCluster == 0)
    {
        *pCluster = Tmp;
        if (SeekBlank(pBuffer, pCluster) != OK) return OVER;
        if (SetCluster(pBuffer, pCluster) != OK) return SEC_ERR;
    }
    return OK;
}

/*******************************************************************************
 * FunctionName : SeekBlank
 * Description  : Find a free cluster number, on return the pointer points to the next free cluster number, the current cluster number is saved at pointer+1
 * Param        : u8* pBuffer 
 * Param        : u16* pCluster 
 * Return       : u8   
*******************************************************************************/
u8 SeekBlank(u8 *pBuffer, u16 *pCluster)
{
    u16  Tmp;
    u8   Buffer[2];
    u8   Tmp_Flag = 1;

    *(pCluster + 1) = *pCluster;                                    // Save the current cluster number

    for (*pCluster = 0; (*pCluster) < 4095; (*pCluster)++)
    {
        if (ReadDiskData(Buffer, FAT_V.FAT1_BASE + (*pCluster) + (*pCluster) / 2, 2) != 0) return SEC_ERR;
        Tmp = ((*pCluster) & 1) ? ((*(u16 *)Buffer) >> 4) : ((*(u16 *)Buffer) & 0xFFF);

        if ((Tmp == 0) && (Tmp_Flag == 0) && (((*pCluster)) != *(pCluster + 1)))
        {
            Tmp_Flag = 1;
            return OK;
        }
        if ((Tmp == 0) && (Tmp_Flag == 1))
        {
            *(pCluster + 2) = *pCluster;
            Tmp_Flag = 0;
        }
    }
    return OK;
}

/*******************************************************************************
 * FunctionName : SetCluster
 * Description  : Write the next cluster number into the current cluster link of the FAT, on return the pointer points to the next cluster number, 
 *                pointer+1 is the current cluster number
 * Param        : u8* pBuffer 
 * Param        : u16* pCluster 
 * Return       : u8   
*******************************************************************************/
u8 SetCluster(u8 *pBuffer, u16 *pCluster)
{
    u16  Offset, i, k;
    u32  SecAddr;

    i = *(pCluster + 1);                  // Fetch the original current cluster number
    k = *pCluster;                        // Fetch the next cluster number
    Offset = i + i / 2;
    SecAddr = FAT_V.FAT1_BASE + (Offset & 0xF000);
    Offset &= 0x0FFF;
    if (ReadDiskData(pBuffer, SecAddr, FAT_V.SEC_LEN) != 0) return SEC_ERR;
    if (i & 1)
    {
        pBuffer[Offset] = (pBuffer[Offset] & 0x0F) + ((k << 4) & 0xF0);
        pBuffer[Offset + 1] = k >> 4;
    } else
    {
        pBuffer[Offset] = k & 0xFF;
        pBuffer[Offset + 1] = (pBuffer[Offset + 1] & 0xF0) + ((k >> 8) & 0x0F);
    }

    if (ProgDiskPage(pBuffer, SecAddr) != 0) return SEC_ERR;
    return OK;
}

/*******************************************************************************
 * FunctionName : OpenFileRd
 * Description  : Open a file in read mode: return the first cluster number of the file and the directory entry address 
 *                or cluster 0 and the first blank directory entry address
 * Param        : u8* pBuffer 
 * Param        : u8* pFileName 
 * Param        : u16* pCluster 
 * Param        : u32* pDirAddr 
 * Return       : u8   
*******************************************************************************/
u8 OpenFileRd(u8 *pBuffer, u8 *pFileName, u16 *pCluster, u32 *pDirAddr)
{
    u16 i, n;

    *pCluster = 0;
    for (*pDirAddr = FAT_V.ROOT_BASE; *pDirAddr < FAT_V.FILE_BASE;)
    {
        if (ReadDiskData(pBuffer, *pDirAddr, FAT_V.SEC_LEN) != OK) return SEC_ERR;
        for (n = 0; n < FAT_V.SEC_LEN; n += 32)
        {
            for (i = 0; i < 11; i++)
            {
                if (pBuffer[n + i] != 0)
                {
                    if (pBuffer[n + i] != pFileName[i]) break;
                    if (i == 10)                                  // File name found
                    {
                        *pCluster = *(u16 *)(pBuffer + n + 0x1A); // First cluster number of the file
                        return OK;
                    }
                } else return NEW;               // Return on the first blank directory entry
            }
            *pDirAddr += 32;
        }
    }
    return OVER;
}

/*******************************************************************************
 * FunctionName : OpenFileWr
 * Description  : Open a file in write mode: return the first cluster number of the file and the directory entry address
 * Param        : u8* pBuffer 
 * Param        : u8* pFileName 
 * Param        : u16* pCluster 
 * Param        : u32* pDirAddr 
 * Return       : u8   
*******************************************************************************/
u8 OpenFileWr(u8 *pBuffer, u8 *pFileName, u16 *pCluster, u32 *pDirAddr)
{
    u32 i, n, offset;

    i = OpenFileRd(pBuffer, pFileName, pCluster, pDirAddr);
    if (i != NEW) return i;
    else                                                     // The current entry is a blank directory entry
    {
        if (SeekBlank(pBuffer, pCluster) != OK) return OVER; // Return if the FAT is full
        n = *pDirAddr & 0xFFF;
        offset = *pDirAddr - n;
        if (ReadDiskData(pBuffer, offset, FAT_V.SEC_LEN) != OK) return SEC_ERR;
        for (i = 0; i < 11; i++) pBuffer[n + i] = pFileName[i]; // Create a new directory entry offset +
        *(u16 *)(pBuffer + n + 0x1A) = *pCluster;
        if (ProgDiskPage(pBuffer, offset) != OK) return SEC_ERR;
        return OK;
    }
}

/*******************************************************************************
 * FunctionName : CloseFile
 * Description  : Close the file, write the end marker into the FAT, 
 *                write the file length into the directory entry, copy FAT1 to FAT2
 * Param        : u8* pBuffer 
 * Param        : u32 Lenght 
 * Param        : u16* pCluster 
 * Param        : u32* pDirAddr 
 * Return       : u8   
*******************************************************************************/
u8 CloseFile(u8 *pBuffer, u32 Lenght, u16 *pCluster, u32 *pDirAddr)
{
    u32 n;
    n = 0xFFF;
    *pCluster = 0xFFF;
    SetCluster(pBuffer, pCluster);

    if (ReadDiskData(pBuffer, (*pDirAddr & (~n)), FAT_V.SEC_LEN) != OK) return SEC_ERR;
    *(u8 *)(pBuffer + (*pDirAddr & n) + 0x0B) = 0x20;
    *(u32 *)(pBuffer + (*pDirAddr & n) + 0x1C) = Lenght;
    if (ProgDiskPage(pBuffer, (*pDirAddr & (~n))) != OK) return SEC_ERR;
    if (ReadDiskData(pBuffer, FAT_V.FAT1_BASE, FAT_V.SEC_LEN) != OK) return SEC_ERR;
    if (ProgDiskPage(pBuffer, FAT_V.FAT2_BASE) != OK) return SEC_ERR;

    return OK;
}


/*********************************  END OF FILE  ******************************/