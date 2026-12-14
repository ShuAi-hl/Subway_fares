/**
 * @file    g90_task.c
 * @brief   舵机闸机任务: 收到开闸信号后驱动舵机(开 -> 关)
 */
#include "main.h"
#include "cmsis_os.h"
#include "tim.h"

/* 定义在 freertos.c 的信号量句柄 */
extern osSemaphoreId_t Gate_OpenHandle;

/**
 * @brief  舵机任务入口(CubeMX 以弱函数声明, 此处给出强定义)
 */
void StartG90Task(void *argument)
{
    (void)argument;

    for (;;)
    {
        /* 等待开闸信号(来自业务任务) */
        if (osSemaphoreAcquire(Gate_OpenHandle, osWaitForever) != osOK)
        {
            continue;
        }

        /* 开闸: 90度(150) -> 0度(50), 用 osDelay 替代阻塞的 HAL_Delay */
        __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, 150);
        osDelay(3000);
        __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, 50);
        osDelay(1000);
    }
}
