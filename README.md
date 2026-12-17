# 地铁闸机二维码计费系统

一个「单片机 + Linux 服务端」组合的项目。单片机端识别二维码，判断进站出站并计费，通过 WiFi 把数据发到 Linux 服务端，服务端再把记录推到物联网云平台上。

## 整体流程

```
STM32F407（FreeRTOS）
  OV2640 摄像头 --DCMI/DMA--> 二维码识别（quirc）
  业务任务：解析进站/出站，计费，显示，触发闸机舵机
  ESP8266 透传 --TCP--> Linux 服务端

Linux 服务端（ARM 交叉编译，跑在 GEC6818 板）
  Server.c    TCP 服务，接收单片机数据
  Bemfa.c     手写 HTTP 客户端，对接巴法云物联网平台
  Log.c       日志记录
```

## 单片机端

- FreeRTOS 多任务：摄像头采集、业务主控、舵机动作、WiFi 通信各自一个任务
- OV2640 通过 DCMI 接口 + DMA 采集图像，用 quirc 库解码二维码
- TFT LCD 走 FSMC 驱动，中文显示用字库
- 任务之间用信号量和互斥锁同步，比如摄像头解出二维码后释放信号量通知业务任务，printf 串口用互斥锁防止多任务抢占

## Linux 服务端

- 纯 C 手写 HTTP 客户端：socket 建连、域名解析、URL 编码、GET/POST 报文构造、超时处理
- 对接巴法云平台，设备名按日期自动生成（如 `log20261214`），跨天自动切换并创建新设备，超过 7 天的设备自动清理
- 交叉编译到 ARM，链接 pthread

## 构建

- 单片机端：STM32CubeMX 工程，Keil 或 STM32CubeIDE 编译
- 服务端：`Server` 目录下 CMake 交叉编译，工具链 arm-linux-gcc

## 说明

服务端目前是单连接阻塞式的，一次只处理一个客户端。多个闸机同时上报需要改成 select/epoll 加线程池，这块还没做。计费逻辑也比较简单。

# 单片机引脚设置：
<img width="917" height="849" alt="image" src="https://github.com/user-attachments/assets/d295516c-7fd7-481e-b7b8-ee2e05ea1b13" />
