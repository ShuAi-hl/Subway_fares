#ifndef __WIFI_H
#define __WIFI_H

#include <stdint.h>

#include "string.h"
#include "stdio.h"

// 替换为你实验室的路由器/热点信息
#define WIFI_SSID       "JS5"
#define WIFI_PASSWORD   "yq123456789"

// GEC6818 服务器信息
#define SERVER_IP       "192.168.126.113"
#define SERVER_PORT     "10000"

// 串口3的接收缓冲区（建议放在全局，由中断或DMA填充）
extern uint8_t rx1_buf[512];
extern uint8_t rx3_buf[512];
extern volatile uint8_t rx_flag; // 接收完成标志位

uint8_t WIFI_Init(void);
void WIFI_SendString(char *str);

#endif
