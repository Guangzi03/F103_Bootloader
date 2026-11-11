/**
 * @file Int_bootloader.h
 * @author your name (you@domain.com)
 * @brief
 * @version 0.1
 * @date 2026-11-07
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef __Int_bootloader_H
#define __Int_bootloader_H

#include "stm32f1xx_hal.h"

#define BOOTLOADER_UART_REC_BUFF_LEN 512
#define BOOTLOADER_SIZE 0x00004000UL
#define APP_ADDR_BASE (FLASH_BASE + BOOTLOADER_SIZE)

void Int_bootloader_init(void);

#endif