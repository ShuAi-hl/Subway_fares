/**
 * @file    wifi_task.c
 * @brief   WiFi 任务: 首次执行 ESP8266 初始化, 之后周期发送心跳
 */
#include "main.h"
#include "cmsis_os.h"
#include "WIFI.h"

/**
 * @brief  WiFi 任务入口(CubeMX 以弱函数声明, 此处给出强定义)
 */
void StartWifiTask(void *argument)
{
    uint8_t ret;
    (void)argument;

    /* 串口接收已在 main 里使能, 这里执行阻塞式 WiFi 初始化(在任务中不阻塞其他任务) */
    ret = WIFI_Init();
    printf("CAM: WIFI_Init ret=%d\r\n", ret);
    if (ret != 0)
    {
        printf("WiFi 初始化失败，错误代码: %d，继续运行\r\n", ret);
    }

    for (;;)
    {
        osDelay(3000);
        WIFI_SendString("HELLO_FROM_STM32\r\n");
    }
}
