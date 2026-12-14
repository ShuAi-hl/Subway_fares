/**
 ******************************************************************************
 * @file    cam_capture.c
 * @brief   OV2640 YUV422 分块流式采集 + Y 提取 + 二值化 + 黑白显示 + quirc
 *
 * 内存规划(CAM_BINARY_W x CAM_BINARY_H = 240x180):
 *   DMA 环形小缓冲: 2 块 x 4 行 x 480B = 1920 x 2 = 3840 B
 *   1bpp 位图     : 30 * 180 = 5400 B
 *   Y 平面        : 直接写 quirc 的 image(堆上 43,200 B), 不占静态 SRAM
 *
 * 采集方式:
 *   连续模式 + 循环 DMA 指向 3,840B 环形缓冲; CPU 轮询 NDTR, 每收满一块(4 行)
 *   就地把 Y 抽到 quirc image / 二值图, 处理速度远快于 930KB/s 的数据率.
 *   启动前等 VSYNC 空闲(垂直消隐), 保证第一块从帧首行开始.
 ******************************************************************************
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "cam_capture.h"
#include "dcmi.h"
#include "lcd.h"
#include "quirc_internal.h"   /* 需要 struct quirc 完整定义以静态分配; 对外接口仍是 quirc.h */

#define CAM_W                   CAM_BINARY_W
#define CAM_H                   CAM_BINARY_H
#define CAM_LINE_BYTES          (CAM_W * 2U)                        /* YUV422: 每行 2 字节/像素 */
#define CAM_BITMAP_STRIDE       ((CAM_W + 7U) / 8U)
#define CAM_CHUNK_BYTES         (CAM_CHUNK_LINES * CAM_LINE_BYTES)  /* 一块 = N 行 */
#define CAM_CHUNK_WORDS         (CAM_CHUNK_BYTES / 4U)
#define CAM_RING_BYTES          (2U * CAM_CHUNK_BYTES)              /* 环形缓冲 = 双块 */
#define CAM_RING_WORDS          (2U * CAM_CHUNK_WORDS)

/* VSYNC 空闲电平: 极性 LOW 时帧间(消隐)为高; 极性 HIGH 时帧间为低 */
#define CAM_VS_IDLE_LEVEL       GPIO_PIN_SET

extern DMA_HandleTypeDef hdma_dcmi;     /* 定义在 dcmi.c, CubeMX 头文件未导出 */

/* 环形 DMA 小缓冲: 只存 2 块原始 YUV422 数据, 不再保留整帧 */
static uint8_t s_chunk_buf[CAM_RING_BYTES] __attribute__((aligned(4)));
/* 1bpp 二值图 */
static uint8_t s_bitmap[CAM_BITMAP_STRIDE * CAM_H];

/* quirc 解码器: 静态分配, 不用 quirc_new() 的 malloc, 内存占用可预测 */
static struct quirc       s_qr;
static struct quirc_code  s_qr_code;      /* quirc_extract 输出(~4KB), 不能放栈上 */
static struct quirc_data  s_qr_data;      /* 解码结果(~9KB), 不能放栈上 */
static uint8_t            s_qr_ready;     /* 1 = quirc_resize 成功 */
static uint32_t           s_frame_cnt;    /* 用于 CAM_DECODE_EVERY_N 节流 */

/* 最近一次成功解码的结果(静态存储期, 上电零初始化: seq = 0, len = 0).
 * 只在主循环上下文(cam_binary_task -> cam_qr_decode)写, 解码不在中断里执行,
 * 因此无需临界区; 请勿改成从 ISR 调用解码 */
cam_qr_result_t g_qr_result;

#if ((CAM_CHUNK_BYTES % 4U) != 0U)
#error "CAM_CHUNK_BYTES 必须是 4 的倍数(DCMI 8 位模式每个 32 位字打包 4 字节)"
#endif
#if ((CAM_H % CAM_CHUNK_LINES) != 0U)
#error "CAM_H 必须是 CAM_CHUNK_LINES 的整数倍, 否则最后一块会跨行"
#endif
#if (CAM_CHUNK_LINES == 0U)
#error "CAM_CHUNK_LINES 必须 >= 1"
#endif
#if (CAM_DECODE_EVERY_N == 0U)
#error "CAM_DECODE_EVERY_N 必须 >= 1"
#endif

/**
 * @brief  设置传感器输出尺寸 + 初始化 quirc
 */
void cam_capture_init(void)
{
    (void)ov2640_outsize_set((uint16_t)CAM_W, (uint16_t)CAM_H);

    /* 初始化 quirc 解码器(内部 malloc image + flood_fill_vars, 240x180 共 45120B) */
    memset(&s_qr, 0, sizeof(s_qr));
    if (quirc_resize(&s_qr, (int)CAM_W, (int)CAM_H) != 0)
    {
        s_qr_ready = 0U;
        printf("QR: quirc_resize failed, display only\r\n");
    }
    else
    {
        s_qr_ready = 1U;
    }
}

/**
 * @brief  等 VSYNC 进入帧间空闲(垂直消隐), 此时启动 DMA 就能从帧首字节开始写
 * @note   PB7 是 DCMI_VSYNC(AF 输入), GPIO IDR 始终反映引脚电平
 * @retval 0: 已进入消隐; 1: 超时(没有 VSYNC 跳变/摄像头没输出)
 */
static uint8_t cam_wait_vblank(void)
{
    uint32_t start = HAL_GetTick();

    while (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_7) != CAM_VS_IDLE_LEVEL)
    {
        if ((HAL_GetTick() - start) > CAM_VBLANK_TIMEOUT_MS)
        {
            return 1U;
        }
    }
    return 0U;
}

/**
 * @brief  处理一块原始数据: 抽 Y 生成 1bpp 位图, 同时填 quirc 输入平面
 * @param  blk    : 一块原始 YUV422 数据(rows 行, 每行 CAM_LINE_BYTES)
 * @param  row0   : 该块第一行在整帧中的行号
 * @param  rows   : 本块行数
 * @param  yplane : 输出平面(可为 NULL), 写二值化结果 0/255
 * @param  thr    : 二值化阈值
 */
static void cam_process_rows(const uint8_t *blk, uint16_t row0, uint16_t rows,
                             uint8_t *yplane, uint8_t thr)
{
    uint16_t r;
    uint16_t x;

    for (r = 0U; r < rows; r++)
    {
        const uint8_t *src = blk + (uint32_t)r * CAM_LINE_BYTES;
        uint8_t *bits = s_bitmap + (uint32_t)(row0 + r) * CAM_BITMAP_STRIDE;
        uint8_t *dst_y = (yplane != NULL) ? (yplane + (uint32_t)(row0 + r) * CAM_W) : NULL;

        for (x = 0U; x < CAM_W; x++)
        {
            uint8_t yv = src[2U * x + CAM_Y_BYTE_OFFSET];
            uint8_t bin = (yv >= thr) ? 255U : 0U;

            /* 一次比较, 同时生成位图和 quirc 输入 */
            if (bin != 0U)
            {
                bits[x >> 3] |= (uint8_t)(0x80U >> (x & 7U));
            }
            else
            {
                bits[x >> 3] &= (uint8_t)~(0x80U >> (x & 7U));
            }
            if (dst_y != NULL)
            {
                dst_y[x] = bin;
            }
        }
    }
}

/**
 * @brief  分块流式采集一帧: 环形 DMA 双块, 轮询 NDTR 逐块抽取
 * @param  yplane : Y 平面目标(可为 NULL)
 * @param  thr    : 二值化阈值
 * @retval 0: 成功; 2: DMA 配置失败; 3: 启动失败; 4: 超时;
 *         5: 等不到 VSYNC 消隐; 6: 本帧无效(DMA 追上/溢出/同步错误)
 */
static uint8_t cam_stream_frame(uint8_t *yplane, uint8_t thr)
{
    uint32_t start;
    uint32_t last;
    uint32_t consumed = 0U;     /* DMA 累计写入的字数 */
    uint32_t processed = 0U;    /* 已经处理掉的字数 */
    uint16_t rows_done = 0U;
    uint8_t rc = 0U;

    HAL_DCMI_Stop(&hdcmi);
    (void)HAL_DMA_Abort(&hdma_dcmi);

    hdma_dcmi.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_dcmi.Init.MemInc = DMA_MINC_ENABLE;
    hdma_dcmi.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    hdma_dcmi.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
    hdma_dcmi.Init.Mode = DMA_CIRCULAR;
    hdma_dcmi.Init.FIFOMode = DMA_FIFOMODE_ENABLE;
    hdma_dcmi.Init.FIFOThreshold = DMA_FIFO_THRESHOLD_HALFFULL;
    if (HAL_DMA_Init(&hdma_dcmi) != HAL_OK)
    {
        return 2U;
    }

    if (cam_wait_vblank() != 0U)
    {
        return 5U;
    }

    if (HAL_DCMI_Start_DMA(&hdcmi, DCMI_MODE_CONTINUOUS,
                           (uint32_t)s_chunk_buf, CAM_RING_WORDS) != HAL_OK)
    {
        HAL_DCMI_Stop(&hdcmi);
        return 3U;
    }

    /* HAL_DCMI_Start_DMA 会重新打开 FRAME/ERR/OVR 中断; 本模块纯轮询,
     * 关掉它们, 否则一次同步错误/溢出就会让 HAL 的 IRQHandler 直接 Abort DMA */
    __HAL_DCMI_DISABLE_IT(&hdcmi, DCMI_IT_FRAME | DCMI_IT_ERR | DCMI_IT_OVR);
    __HAL_DCMI_CLEAR_FLAG(&hdcmi, DCMI_FLAG_FRAMERI | DCMI_FLAG_ERRRI | DCMI_FLAG_OVRRI);

    start = HAL_GetTick();
    last = hdma_dcmi.Instance->NDTR;    /* 环形模式初值 = CAM_RING_WORDS */

    while (rows_done < CAM_H)
    {
        uint32_t now = hdma_dcmi.Instance->NDTR;
        uint32_t delta;

        /* 循环模式下 NDTR 会回绕: last >= now 为正常递减, 否则加上一整圈 */
        if (last >= now)
        {
            delta = last - now;
        }
        else
        {
            delta = last + CAM_RING_WORDS - now;
        }
        consumed += delta;
        last = now;

        if ((consumed - processed) < CAM_CHUNK_WORDS)
        {
            /* 还没收满一块; OVR/同步错误用 RISR 判断, 不能拿 DCMI_FLAG_* 去与 SR */
            if (__HAL_DCMI_GET_FLAG(&hdcmi, DCMI_FLAG_OVRRI) != RESET)
            {
                rc = 6U;
                break;
            }
            if ((HAL_GetTick() - start) > CAM_CAPTURE_TIMEOUT_MS)
            {
                rc = 4U;
                break;
            }
            continue;
        }

        if ((consumed - processed) > CAM_RING_WORDS)
        {
            rc = 6U;                    /* DMA 已套圈, 当前块被覆盖 */
            break;
        }

        {
            const uint8_t *blk = s_chunk_buf +
                ((processed / CAM_CHUNK_WORDS) & 1U) * CAM_CHUNK_BYTES;
            uint16_t rows = (uint16_t)CAM_CHUNK_LINES;

            if ((uint16_t)(rows_done + rows) > CAM_H)
            {
                rows = (uint16_t)(CAM_H - rows_done);
            }
            cam_process_rows(blk, rows_done, rows, yplane, thr);
            rows_done = (uint16_t)(rows_done + rows);
            processed += CAM_CHUNK_WORDS;
        }
    }

    HAL_DCMI_Stop(&hdcmi);
    (void)HAL_DMA_Abort(&hdma_dcmi);

    if ((rc == 0U) &&
        (__HAL_DCMI_GET_FLAG(&hdcmi, DCMI_FLAG_OVRRI | DCMI_FLAG_ERRRI) != RESET))
    {
        rc = 6U;        /* 帧内出现溢出/同步错误, 整帧作废 */
    }
    return rc;
}

/**
 * @brief  采集一帧并二值化
 * @param  out : 输出帧描述(bitmap/luma/width/height/stride/threshold)
 * @retval 0: 成功; 1: 参数错误; 2: DMA 配置失败; 3: DCMI 启动失败;
 *         4: 采集超时; 5: 等不到 VSYNC 消隐; 6: 本帧无效(DMA 追上/溢出)
 */
uint8_t cam_binary_capture(cam_binary_frame_t *out)
{
    uint8_t thr = CAM_BINARY_THRESHOLD;
    uint8_t *img = NULL;
    uint8_t rc;

    if (out == NULL)
    {
        return 1U;
    }

    /* quirc 输入直接写进它的 image(堆上 240x180=43200B), 不占静态 SRAM;
     * 写入的是二值化后的 0/255, 与 LCD 显示一致.
     * quirc 未就绪时 img 为 NULL, 仍能生成二值图供显示. */
    if (s_qr_ready != 0U)
    {
        img = quirc_begin(&s_qr, NULL, NULL);
    }

    rc = cam_stream_frame(img, thr);
    if (rc != 0U)
    {
        return rc;
    }

    out->bitmap = s_bitmap;
    out->luma = img;
    out->width = CAM_W;
    out->height = CAM_H;
    out->stride = CAM_BITMAP_STRIDE;
    out->threshold = thr;

    return 0U;
}

/**
 * @brief  把 1bpp 位图按黑(0x0000)/白(0xFFFF)推到 LCD(CPU 逐点写, 单帧足够快)
 */
void cam_binary_display(const cam_binary_frame_t *frame)
{
    uint16_t x;
    uint16_t y;

    if ((frame == NULL) || (frame->bitmap == NULL))
    {
        return;
    }

    lcd_set_window(0U, 0U, frame->width, frame->height);
    lcd_wr_regno(lcddev.wramcmd);       /* 关键: 进入 GRAM 写模式, 少了这条像素不会更新 */
    for (y = 0U; y < frame->height; y++)
    {
        const uint8_t *row = frame->bitmap + (uint32_t)y * frame->stride;

        for (x = 0U; x < frame->width; x++)
        {
            LCD->LCD_RAM = (row[x >> 3] & (0x80U >> (x & 7U))) ? 0xFFFFU : 0x0000U;
        }
    }

    /* 恢复全屏窗口: lcd_set_cursor 只写起始坐标, 结束坐标沿用上次窗口设置,
     * 若停在小窗口上, y>=180 的文字会落进非法窗口而不显示 */
    lcd_set_window(0U, 0U, lcddev.width, lcddev.height);
}

/**
 * @brief  一次检测 + 逐码解码
 * @param  last_err : 输出, 最后一个码的解码错误
 * @retval 0 = 没有检测到码, 1 = 解出, 2 = 检测到码但全部解码失败
 */
static uint8_t cam_qr_attempt(quirc_decode_error_t *last_err)
{
    int count;
    int i;
    uint8_t found = 0U;

    /* 每次重新检测前必须 quirc_begin: 它把 num_regions/num_capstones/num_grids 归零,
     * 否则第二次 quirc_end 会沿用上次的 region 计数, 直接检测不到码 */
    (void)quirc_begin(&s_qr, NULL, NULL);
    quirc_end(&s_qr);
    count = quirc_count(&s_qr);
    for (i = 0; i < count; i++)
    {
        quirc_decode_error_t err;

        quirc_extract(&s_qr, i, &s_qr_code);
        err = quirc_decode(&s_qr_code, &s_qr_data);
        if (err == QUIRC_SUCCESS)
        {
            return 1U;
        }
        *last_err = err;
        found = 2U;
    }

    return found;
}

/**
 * @brief  把解码结果写入全局 g_qr_result(仅内容变化时刷新)
 * @note   解码只在主循环上下文执行, 不在 ISR 里, 所以不做临界区保护;
 *         字段先写、seq 最后自增, 读到新 seq 时其余字段已完整
 * @retval 0: 与上一次识别内容相同(重复码, 已忽略); 1: 新内容, 已写入
 */
static uint8_t cam_qr_store(const struct quirc_data *data)
{
    static uint8_t  last_payload[CAM_QR_PAYLOAD_MAX];
    static uint16_t last_len = 0U;
    static uint8_t  has_last = 0U;
    static uint32_t last_tick = 0U;  /* 记录上次成功处理的时间戳 */

    uint16_t len = (uint16_t)data->payload_len;
    uint32_t now = HAL_GetTick();

    /* 超过缓冲时截断 */
    if (len > (uint16_t)CAM_QR_PAYLOAD_MAX)
    {
        len = (uint16_t)CAM_QR_PAYLOAD_MAX;
    }

    /* 与上一次识别内容完全一致 */
    if ((has_last != 0U) && (len == last_len) &&
        ((len == 0U) || (memcmp(data->payload, last_payload, (size_t)len) == 0)))
    {
        /* 关键修改：如果距离上次成功处理时间不足 3000ms，则视为重复，不更新 seq */
        if ((now - last_tick) < 3000U)
        {
            return 0U;
        }
        /* 超过 3 秒，允许再次触发，更新时间戳并继续向下执行以更新 seq */
        last_tick = now;
    }
    else
    {
        /* 内容不同，记录新内容并更新时间戳 */
        if (len != 0U)
        {
            memcpy(g_qr_result.payload, data->payload, (size_t)len);
            memcpy(last_payload, data->payload, (size_t)len);
        }
        last_len = len;
        has_last = 1U;
        last_tick = now;
    }

    g_qr_result.len = len;
    g_qr_result.version = (uint8_t)data->version;
    g_qr_result.ecc = (uint8_t)data->ecc_level;
    g_qr_result.data_type = (uint8_t)data->data_type;
    g_qr_result.tick = HAL_GetTick();
    g_qr_result.seq++;

    return 1U;
}


/**
 * @brief  成功解出时的打印: 不比较内容, 按 CAM_QR_REPORT_MS 限流(0 = 每次打印)
 * @param  data    : 解码结果
 * @param  took_ms : 本次检测 + 解码耗时
 */
static void cam_qr_report(const struct quirc_data *data, uint32_t took_ms)
{
    static uint32_t last_tick = 0U;
    static uint8_t  seen = 0U;
    uint32_t now = HAL_GetTick();
    uint16_t len = (uint16_t)data->payload_len;

    if ((seen != 0U) && (CAM_QR_REPORT_MS != 0U) &&
        ((uint32_t)(now - last_tick) < (uint32_t)CAM_QR_REPORT_MS))
    {
        return;                             /* 距上次成功打印不足间隔, 跳过 */
    }
    seen = 1U;
    last_tick = now;

    if (len > 64U)
    {
        len = 64U;
    }
    printf("QR: %.*s (took %lums)\r\n", (int)len, (const char *)data->payload,
           (unsigned long)took_ms);
}

/**
 * @brief  检测到码但解码失败时的提示, 同样按 CAM_QR_REPORT_MS 限流
 */
static void cam_qr_report_fail(quirc_decode_error_t err, uint32_t took_ms)
{
    static uint32_t last_tick = 0U;
    static uint8_t  seen = 0U;
    uint32_t now = HAL_GetTick();

    if ((seen != 0U) && (CAM_QR_REPORT_MS != 0U) &&
        ((uint32_t)(now - last_tick) < (uint32_t)CAM_QR_REPORT_MS))
    {
        return;
    }
    seen = 1U;
    last_tick = now;

    printf("QR: code found, decode failed: %s (took %lums)\r\n",
           quirc_strerror(err), (unsigned long)took_ms);
}

/**
 * @brief  用当前采集帧(Y 平面)做一次 quirc 检测 + 逐码解码
 */
static void cam_qr_decode(const cam_binary_frame_t *frame)
{
    uint8_t *img;
    uint32_t t0 = HAL_GetTick();
    uint8_t st;
    quirc_decode_error_t err = QUIRC_ERROR_DATA_ECC;

    img = quirc_begin(&s_qr, NULL, NULL);
    if (img == NULL)
    {
        return;
    }
    /* Y 平面已经在采集时就写进 img, 只有不一致时才需要拷贝 */
    if ((frame->luma != NULL) && (frame->luma != img))
    {
        memcpy(img, frame->luma, (size_t)frame->width * (size_t)frame->height);
    }

    st = cam_qr_attempt(&err);

    if (st == 1U)
    {
        /* 只有识别到新内容才更新全局结果并打印; 同一个码重复出现会被忽略 */
        if (cam_qr_store(&s_qr_data) != 0U)
        {
            cam_qr_report(&s_qr_data, HAL_GetTick() - t0);
        }
    }
    else if (st == 2U)
    {
        cam_qr_report_fail(err, HAL_GetTick() - t0);
    }
}

/**
 * @brief  二值化采集/显示任务, 主循环里反复调用(内部按 CAM_BINARY_PERIOD_MS 限速)
 * @note   采不到数据时静默处理: 首次失败把屏幕刷白, 之后继续按周期重试
 */
void cam_binary_task(void)
{
    static uint32_t last_bin = 0U;
    static uint8_t  bin_white_done = 0U;
    uint32_t now = HAL_GetTick();
    cam_binary_frame_t frame;

    if ((now - last_bin) < CAM_BINARY_PERIOD_MS)     /* 无符号相减, 天然防溢出 */
    {
        return;
    }
    last_bin = now;

    if (cam_binary_capture(&frame) == 0U)
    {
        cam_binary_display(&frame);
        bin_white_done = 0U;

        if (s_qr_ready != 0U)
        {
            s_frame_cnt++;
            if ((s_frame_cnt % CAM_DECODE_EVERY_N) == 0U)
            {
                cam_qr_decode(&frame);
            }
        }
    }
    else if (bin_white_done == 0U)
    {
        /* 采集失败: 刷白, 避免屏幕停留在半帧画面上 */
        lcd_clear(WHITE);
        bin_white_done = 1U;
    }
}
