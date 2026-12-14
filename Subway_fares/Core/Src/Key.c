//
// Created by hlh on 2026/12/9.
//

#include "main.h"
#include "cmsis_os.h"

extern osSemaphoreId_t Key_PressedHandle;   /* 定义在 freertos.c */

uint8_t station = 0;
uint8_t cost = 0;

void Get_Substring(const char *src, char *dest, int start, int len)
{
    if (src == NULL || dest == NULL || len <= 0) {
        return;
    }
    // 使用 strncpy 拷贝
    strncpy(dest, src + start, len);
    // 【极其重要】strncpy 不会自动在末尾添加 '\0'，必须手动添加
    dest[len] = '\0';
}

uint8_t Charge()
{
    switch (station)
    {
        case 0:
            cost = 0;
        break;
        case 1 ... 5:
            cost = 2;
        break;
        default:
            cost = 2 + (station - 5 + 2 ) / 3;
    }
    if (cost > 5)
        cost = 5;
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    /* 只在按键引脚触发时发信号; 消抖/计数/发送等业务放到 KeyTask 执行,
     * 不再在中断里 HAL_Delay 或死等(会阻塞调度) */
    if ((GPIO_Pin == Key_Pin) && (Key_PressedHandle != NULL))
    {
        osSemaphoreRelease(Key_PressedHandle);
    }
}
