/**
 * @file    app_task.c
 * @brief   业务主控任务: 消费二维码结果, 解析进出站, 计费, 显示, 触发闸机
 */
#include "main.h"
#include "cmsis_os.h"
#include <string.h>
#include "cam_capture.h"
#include "Key.h"
#include "lcd.h"
#include "lcd_zh.h"
#include "usart.h"

/* 定义在 freertos.c 的信号量句柄 */
extern osSemaphoreId_t QR_ReadyHandle;
extern osSemaphoreId_t Gate_OpenHandle;

/**
 * @brief  业务任务入口(CubeMX 以弱函数声明, 此处给出强定义)
 */
void StartAppTask(void *argument)
{
    (void)argument;

    for (;;)
    {
        char payload[CAM_QR_PAYLOAD_MAX];
        char buf[CAM_QR_PAYLOAD_MAX + 16] = {0};
        char buf2[32] = {0};
        uint16_t len;
        char *p;

        /* 等待摄像头任务解出新二维码 */
        if (osSemaphoreAcquire(QR_ReadyHandle, osWaitForever) != osOK)
        {
            continue;
        }

        /* 先把 payload 拷贝到本地, 避免与摄像头任务并发访问全局结构 */
        len = g_qr_result.len;
        if (len >= CAM_QR_PAYLOAD_MAX)
        {
            len = CAM_QR_PAYLOAD_MAX - 1U;
        }
        memcpy(payload, g_qr_result.payload, (size_t)len);
        payload[len] = '\0';

        printf("QR new[%lu]: %s\r\n", (unsigned long)g_qr_result.seq, payload);

        p = strchr(payload, ' ');
        if (p != NULL)
        {
            /* 进站: 清空 station */
            if (strcmp(p + 1, "input") == 0)
            {
                station = 0;
                Charge();
                sprintf(buf, "%s %d", payload, cost);
                lcd_clear(WHITE);
            }
            /* 出站: 计算并显示收费 */
            else if (strcmp(p + 1, "output") == 0)
            {
                Charge();
                sprintf(buf, "%s %d", payload, cost);
                sprintf(buf2, "共计%d元", cost);
                lcd_show_chinese_16(100, 250, buf2, BLACK);
            }
            else
            {
                sprintf(buf, "%s", payload);
            }
        }
        else
        {
            sprintf(buf, "%s", payload);
        }

        /* 触发闸机动作(舵机), 交给 G90 任务执行, 避免 4 秒阻塞本任务 */
        osSemaphoreRelease(Gate_OpenHandle);

        printf("%s\r\n", buf);
        HAL_UART_Transmit(&huart3, (uint8_t *)buf, strlen(buf), HAL_MAX_DELAY);
    }
}
