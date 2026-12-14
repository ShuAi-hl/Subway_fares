#include "WIFI.h"
#include "main.h"
#include <stdio.h>
#include "cmsis_os.h"

extern osMutexId_t UART1_TX_MutexHandle;   /* 定义在 freertos.c, 保护 printf 调试串口 */

uint8_t rx1_buf[512] = {0};
uint8_t rx3_buf[512] = {0};
volatile uint8_t rx_flag = 0; // 接收完成标志位

int _write(int fd, char *ptr, int len) {
    /* 多任务 printf 会争用 huart1, 用互斥锁串行化;
     * 调度器启动前(UART1_TX_MutexHandle 为 NULL)直接发送 */
    if (UART1_TX_MutexHandle != NULL)
    {
        osMutexAcquire(UART1_TX_MutexHandle, osWaitForever);
        HAL_UART_Transmit(&huart1, (uint8_t *)ptr, len, HAL_MAX_DELAY);
        osMutexRelease(UART1_TX_MutexHandle);
    }
    else
    {
        HAL_UART_Transmit(&huart1, (uint8_t *)ptr, len, HAL_MAX_DELAY);
    }
    return len;
}

// 清空串口接收缓冲区
void WIFI_ClearRxBuf(void)
{
    memset(rx3_buf, 0, sizeof(rx3_buf));
    rx_flag = 0;
}

// 串口发送字符串（重定向或直接调用）
void WIFI_SendString(char *str)
{
    HAL_UART_Transmit_DMA(&huart3, (uint8_t *)str, strlen(str));
}

// 发送指令并等待期望的回复
// cmd: AT指令; expected_ack: 期望收到的回复; timeout_ms: 超时时间
uint8_t ESP_SendCmdAndWait(char *cmd, char *expected_ack, uint32_t timeout_ms)
{
    WIFI_ClearRxBuf();  // 发送前必须清空，防止上一次残留数据干扰
    WIFI_SendString(cmd); // 发送指令（指令必须自带 \r\n）

    uint32_t start_tick = HAL_GetTick();
    while (HAL_GetTick() - start_tick < timeout_ms)
    {
        if (rx_flag) // 收到了数据
        {
            rx_flag = 0; // 清除标志
            if (strstr((char *)rx3_buf, expected_ack) != NULL)
            {
                printf("ACK 成功: [%s]\r\n", rx3_buf); // 调试打印
                return 1; // 成功匹配
            }
            WIFI_ClearRxBuf(); // 如果没匹配上，继续清空等待下一次
        }
        HAL_Delay(10); // 让出CPU
    }

    printf("指令 [%s] 等待 [%s] 超时\r\n", cmd, expected_ack);
    return 0; // 超时失败
}

uint8_t WIFI_Init(void)
{
    WIFI_SendString("+++");
    HAL_Delay(500);
    printf("开始初始化 ESP8266...\r\n");

    // 1. 硬件复位（如果接了 RST 引脚，拉低再拉高；如果没接，发软复位指令）
    WIFI_SendString("AT+RST\r\n");
    HAL_Delay(2000); // 等待模块重启，重启后会打印一堆乱码，这是正常的

    // 2. 测试通讯，发送 AT
    if (!ESP_SendCmdAndWait("AT\r\n", "OK", 1000)) return 1;

    // 3. 关闭回显（非常重要的步骤！否则模块会把发过去的AT指令也返回回来，干扰判断）
    if (!ESP_SendCmdAndWait("ATE0\r\n", "OK", 1000)) return 2;

    // 4. 设置为 STA 模式（客户端模式）
    if (!ESP_SendCmdAndWait("AT+CWMODE=1\r\n", "OK", 2000)) return 3;

    // 5. 连接指定的 WiFi 路由器
    // 构造指令: AT+CWJAP="SSID","PWD"\r\n
    char wifi_cmd[128];
    sprintf(wifi_cmd, "AT+CWJAP=\"%s\",\"%s\"\r\n", WIFI_SSID, WIFI_PASSWORD);
    // 连WiFi可能比较慢，超时时间给长一点（15秒）
    if (!ESP_SendCmdAndWait(wifi_cmd, "WIFI GOT IP", 15000)) {
        // 有的固件返回的是 "OK" 而不是 "WIFI GOT IP"，可尝试匹配 "OK"
        // if (!ESP_SendCmdAndWait(wifi_cmd, "OK", 15000)) return 4;
        return 4;
    }

    // 6. 开启单连接模式（注意：如果之前开过服务器模式，这里可能会报错，需先发 AT+CIPSERVER=0）
    if (!ESP_SendCmdAndWait("AT+CIPMUX=0\r\n", "OK", 2000)) return 5;

    // 7. 连接 GEC6818 服务器 TCP
    char tcp_cmd[128];
    sprintf(tcp_cmd, "AT+CIPSTART=\"TCP\",\"%s\",%s\r\n", SERVER_IP, SERVER_PORT);
    if (!ESP_SendCmdAndWait(tcp_cmd, "CONNECT", 5000)) return 6;

    // 8. 开启透传模式
    if (!ESP_SendCmdAndWait("AT+CIPMODE=1\r\n", "OK", 2000)) return 7;

    // 9. 进入透传发送状态
    if (!ESP_SendCmdAndWait("AT+CIPSEND\r\n", ">", 2000)) return 8;

    printf("ESP8266 初始化完成，已进入透传模式！\r\n");
    return 0; // 全部成功，返回 0
}

// 串口3中断回调（在 stm32f4xx_it.c 中触发，或在 HAL_UART_RxCpltCallback 中处理）
// 这里提供一个简易的接收逻辑：一旦收到完整一帧（或者利用 IDLE 空闲中断）
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART1)
    {
        HAL_UART_Transmit_DMA(&huart3, rx1_buf, sizeof(rx1_buf));
        HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx1_buf, sizeof(rx1_buf));
        __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
    }

    if (huart->Instance == USART3)
    {
        rx3_buf[Size] = '\0'; // 确保字符串截断
        rx_flag = 1;         // 置位接收标志
        // 重新开启DMA/中断接收
        HAL_UARTEx_ReceiveToIdle_DMA(&huart3, rx3_buf, sizeof(rx3_buf));
        __HAL_DMA_DISABLE_IT(huart3.hdmarx, DMA_IT_HT);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
        /* 清掉 FE/NE/ORE/PE 标志（F4 需先读 SR 再读 DR） */
        __IO uint32_t tmp = huart->Instance->SR;
        tmp = huart->Instance->DR;
        (void)tmp;

        huart->ErrorCode = HAL_UART_ERROR_NONE;
        if (huart->Instance == USART1)
            /* 错误发生时 HAL 已把 RxState 置 READY 并 abort 了 DMA，这里可以直接重装甲 */
            HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx1_buf, sizeof(rx1_buf));
        else if (huart->Instance == USART3)
            HAL_UARTEx_ReceiveToIdle_DMA(&huart3, rx3_buf, sizeof(rx3_buf));

}