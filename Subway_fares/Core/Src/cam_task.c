/**
 * @file    cam_task.c
 * @brief   摄像头任务: 周期采集 + 二值化 + 显示 + 二维码解码, 解出新码时释放 QR_Ready
 */
#include "main.h"
#include "cmsis_os.h"
#include "cam_capture.h"

/* 定义在 freertos.c 的信号量句柄 */
extern osSemaphoreId_t QR_ReadyHandle;

/**
 * @brief  摄像头任务入口(CubeMX 以弱函数声明, 此处给出强定义)
 */
void StartCamTask(void *argument)
{
    uint32_t last_seq = 0U;
    (void)argument;

    for (;;)
    {
        cam_binary_task();          /* 内部按 CAM_BINARY_PERIOD_MS 限速 */

        /* 识别到新二维码内容时通知业务任务 */
        if (g_qr_result.seq != last_seq)
        {
            last_seq = g_qr_result.seq;
            osSemaphoreRelease(QR_ReadyHandle);
        }

        osDelay(10);                /* 让出 CPU */
    }
}
