#include "../Inc/Int_bootloader.h"
#include "stm32_hal_legacy.h"
#include "stm32f1xx_hal_flash.h"
#include "stm32f1xx_hal_flash_ex.h"
#include "stm32f1xx_hal_uart.h"
#include "usart.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

// 接收程序的缓冲区
uint8_t uart_rec_buff[BOOTLOADER_UART_REC_BUFF_LEN] = {0};
uint16_t uart_rec_len = 0;
uint32_t uart_rec_full_len = 0;
uint32_t flash_write_offset = 0;
uint8_t last_byte_flag = 0;
uint8_t last_byte = 0;

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size) {
  if (huart->Instance == USART1) {
    uart_rec_len = Size;
    uart_rec_full_len = uart_rec_full_len + uart_rec_len;
    printf("buff:%d\n", uart_rec_len);
    // TODO:将接收的数据写入到flash
    HAL_FLASH_Unlock();

    uint8_t is_erase = 0;
    uint32_t page_addr = 0;
    for (uint16_t i = 0; i < uart_rec_len; i++) {
      uint8_t data =
          *(volatile uint32_t *)(APP_ADDR_BASE + i + flash_write_offset);
      if (data != 0xff) {
        is_erase = 1;
        page_addr = (APP_ADDR_BASE + i + flash_write_offset) -
                    (APP_ADDR_BASE + i + flash_write_offset) % FLASH_PAGE_SIZE;
        break;
      }
    }
    if (is_erase) {
      FLASH_EraseInitTypeDef erase_init;
      erase_init.TypeErase = FLASH_TYPEERASE_PAGES;
      erase_init.NbPages = 1;
      erase_init.Banks = FLASH_BANK_1;
      erase_init.PageAddress = page_addr;
      uint32_t page_error = 0;
      HAL_FLASHEx_Erase(&erase_init, &page_error);
      is_erase = 0;
    }
    if (0 == (uart_rec_len + last_byte_flag) % 2) {
      if (last_byte_flag) {
        // 上次遗留一字节，这次需要作为第一个字节写入
        for (uint16_t i = 0; i < uart_rec_len; i += 2) {
          uint32_t flash_addr = APP_ADDR_BASE + i + flash_write_offset;
          uint16_t data16;
          if (0 == i) {
            data16 = last_byte | (uart_rec_buff[i] << 8);
          } else {
            data16 = uart_rec_buff[i - 1] | (uart_rec_buff[i] << 8);
          }
          HAL_FLASH_Program(TYPEPROGRAM_HALFWORD, flash_addr, data16);
        }
        flash_write_offset += uart_rec_len + 1;
        last_byte_flag = 0;
      } else {
        // 正好完全写入
        for (uint16_t i = 0; i < uart_rec_len; i += 2) {
          uint32_t flash_addr = APP_ADDR_BASE + i + flash_write_offset;
          uint16_t data16 = 0xFFFF;
          data16 = uart_rec_buff[i] | (uart_rec_buff[i + 1] << 8);
          HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, flash_addr, data16);
        }
        flash_write_offset += uart_rec_len;
      }
    } else {
      if (last_byte_flag) {
        // 上次有遗留字节，这次数量是偶数
        for (uint16_t i = 0; i < uart_rec_len; i += 2) {
          uint32_t flash_addr = APP_ADDR_BASE + flash_write_offset + i;
          uint16_t data16 = 0xFF;
          if (0 == i) {
            data16 = last_byte | (uart_rec_buff[i] << 8);
          } else {
            data16 = uart_rec_buff[i - 1] | (uart_rec_buff[i]);
          }
          HAL_FLASH_Program(TYPEPROGRAM_HALFWORD, flash_addr, data16);
          last_byte = uart_rec_buff[uart_rec_len - 1];
          flash_write_offset += uart_rec_len;
        }
      } else {
        // 上次没有遗留自己饿 这次会留下一个
        // TODO: 待修正，当第一次发送单字节时会书写0x00XX
        if (1 == uart_rec_len && 0 == last_byte_flag) {
          last_byte_flag = 1;
          last_byte = uart_rec_buff[0];
        } else {
          for (uint16_t i = 0; i + 1 < uart_rec_len; i += 2) {
            uint32_t flash_addr = APP_ADDR_BASE + flash_write_offset + i;
            uint16_t data16 = 0xFF;
            data16 = uart_rec_buff[i] | (uart_rec_buff[1 + i] << 8);
            HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, flash_addr, data16);
          }
          last_byte_flag = 1;
          last_byte = uart_rec_buff[uart_rec_len - 1];
          flash_write_offset += uart_rec_len - 1;
        }
      }
    }
    HAL_FLASH_Lock();
    memset(uart_rec_buff, 0, BOOTLOADER_UART_REC_BUFF_LEN);
    __HAL_UART_CLEAR_IDLEFLAG(&huart1);
    __HAL_UART_CLEAR_OREFLAG(&huart1);
    HAL_UARTEx_ReceiveToIdle_IT(&huart1, uart_rec_buff,
                                BOOTLOADER_UART_REC_BUFF_LEN);
  }
}

/**
 * @brief 串口接收 => 准备接收A程序
 *
 */
void Int_bootloader_init(void) {
  // 带有中断的串口接收函数
  __HAL_UART_CLEAR_IDLEFLAG(&huart1);
  __HAL_UART_CLEAR_OREFLAG(&huart1);
  HAL_UARTEx_ReceiveToIdle_IT(&huart1, uart_rec_buff,
                              BOOTLOADER_UART_REC_BUFF_LEN);
}