/**
 ******************************************************************************
 * @file    cam_capture.h
 * @brief   OV2640 YUV422 单帧采集 + Y 提取 + 二值化 + 黑白显示
 * @note    DMA 目标为 SRAM 缓冲区(不是 LCD), 与 RGB565 直写预览互不干扰
 ******************************************************************************
 */
#ifndef __CAM_CAPTURE_H
#define __CAM_CAPTURE_H

#include "stm32f4xx_hal.h"
#include "ov2640.h"

/* 二值化阈值(0~255), 可在编译选项里覆盖 */
#ifndef CAM_BINARY_THRESHOLD
#define CAM_BINARY_THRESHOLD        128U
#endif

/* 采集输出分辨率(必须是 4 的倍数) */
#ifndef CAM_BINARY_W
#define CAM_BINARY_W                240U
#endif
#ifndef CAM_BINARY_H
#define CAM_BINARY_H                180U
#endif

/* 二值化采集周期(ms) */
#ifndef CAM_BINARY_PERIOD_MS
#define CAM_BINARY_PERIOD_MS        100U
#endif

/* 每 N 帧做一次二维码解码(二值化显示不受影响) */
#ifndef CAM_DECODE_EVERY_N
#define CAM_DECODE_EVERY_N          3U
#endif

/* 二维码结果打印间隔(ms): 成功/失败都按此限流; 0 = 每次都打印(不限流) */
#ifndef CAM_QR_REPORT_MS
#define CAM_QR_REPORT_MS            3000U
#endif

/* Y 在 YUV422 包里的字节偏移: 0 = Y0 U Y1 V, 1 = U Y0 V Y1
 * 0xDA=0x00(YUV422)下实测 Y 在偶数偏移, 保持 0 */
#ifndef CAM_Y_BYTE_OFFSET
#define CAM_Y_BYTE_OFFSET           0U
#endif

/* 分块流式采集: 环形 DMA 缓冲 = 2 块, 每块 CAM_CHUNK_LINES 行
 * CAM_H 必须是 CAM_CHUNK_LINES 的整数倍 */
#ifndef CAM_CHUNK_LINES
#define CAM_CHUNK_LINES             4U
#endif

/* 采集超时 / 等待 VSYNC 空闲(垂直消隐)超时, 单位 ms */
#ifndef CAM_CAPTURE_TIMEOUT_MS
#define CAM_CAPTURE_TIMEOUT_MS      1000U
#endif
#ifndef CAM_VBLANK_TIMEOUT_MS
#define CAM_VBLANK_TIMEOUT_MS       100U
#endif

/* 帧结构: 1bpp 位图(供 LCD) + 8bpp 图像(供 quirc) */
typedef struct
{
    const uint8_t *bitmap;      /* 1bpp, 每行 stride 字节, MSB 在左, 1=白 0=黑 */
    const uint8_t *luma;        /* quirc 输入(二值 0/255), 每行 width 字节 */
    uint16_t width;
    uint16_t height;
    uint16_t stride;            /* bitmap 每行字节数 = (width + 7) / 8 */
    uint8_t  threshold;         /* 本次实际使用的阈值 */
} cam_binary_frame_t;

/* 对外暴露的 payload 缓冲大小. 公共头不引入 quirc.h(其 QUIRC_MAX_PAYLOAD=8896
 * 会白占约 8.7KB RAM), 统一取 128 字节; 超长结果会被截断, len 记录实际可用长度 */
#ifndef CAM_QR_PAYLOAD_MAX
#define CAM_QR_PAYLOAD_MAX          128U
#endif

/* 最近一次解码成功的结果 */
typedef struct
{
    uint8_t  payload[CAM_QR_PAYLOAD_MAX];  /* 原始字节, 不保证以 '\0' 结尾时也安全 */
    uint16_t len;        /* payload 有效字节数(可能含 '\0', 不要用 strlen) */
    uint32_t seq;        /* 每识别到一个"新内容"自增(同一码重复出现不自增) */
    uint32_t tick;       /* 成功解码时的 HAL_GetTick() */
    uint8_t  version;    /* QR 版本 */
    uint8_t  ecc;        /* 纠错等级 */
    uint8_t  data_type;  /* quirc 的数据类型 */
} cam_qr_result_t;

/* 上电初值全 0(seq = 0, len = 0); 主循环可用 seq != 0 判断是否解到过 */
extern cam_qr_result_t g_qr_result;

void cam_capture_init(void);       /* 设置传感器输出尺寸(与采集缓冲一致) */
uint8_t cam_binary_capture(cam_binary_frame_t *out);
void cam_binary_display(const cam_binary_frame_t *frame);
void cam_binary_task(void);        /* 主循环周期调用: 采集 + 二值化 + 显示 */

#endif /* __CAM_CAPTURE_H */
