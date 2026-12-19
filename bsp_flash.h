/* bsp_flash.h  —— 片内 Data Flash(IAP) 扇区读写 */

#ifndef __BSP_FLASH_H
#define __BSP_FLASH_H

#include "config.h"

/* 参数区基址：IAP 区起始，512 字节一个扇区 */
#define FLASH_CFG_BASE   0x0000
#define FLASH_SECTOR     512

void    Flash_Erase(uint16 addr);
uint8   Flash_Read(uint16 addr);
void    Flash_Write(uint16 addr, uint8 *buf, uint8 len);

#endif
