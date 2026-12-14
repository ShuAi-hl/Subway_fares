/**
 * @file    key_task.c
 * @brief   按键任务: 收到 EXTI 信号后消抖, 站点+1, 发送数据
 */
#include "main.h"
#include "cmsis_os.h"
#include "Key.h"
#include "usart.h"

/* 定义在 freertos.c 的信号量句柄 */
extern osSemaphoreId_t Key_PressedHandle;

/**
 * @brief  按键任务入口(CubeMX 以弱函数声明, 此处给出强定义)
 */
void StartKeyTask(void *argument)
{
    (void)argument;

    for (;;)
    {
        /* 等待按键中断信号 */
        if (osSemaphoreAcquire(Key_PressedHandle, osWaitForever) != osOK)
        {
            continue;
        }

        osDelay(50);    /* 消抖 */

        /* 确认仍为低电平(按下) */
        if (HAL_GPIO_ReadPin(Key_GPIO_Port, Key_Pin) == GPIO_PIN_RESET)
        {
            station++;
            printf("Key已被按下\r\n");
            uint8_t txData[] = {0xAA, 0x55, 0x00, 0x55, 0xAA};
            HAL_UART_Transmit(&huart2, txData, sizeof(txData), HAL_MAX_DELAY);
            printf("完成发送语言数据\n");

            /* 等待按键松开(用 osDelay, 不再死等) */
            while (HAL_GPIO_ReadPin(Key_GPIO_Port, Key_Pin) == GPIO_PIN_RESET)
            {
                osDelay(10);
            }
        }
    }
}
