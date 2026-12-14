/**
 ******************************************************************************
 * @file    sccb.c
 * @brief   OV2640 SCCB(类I2C) 软件时序驱动
 * @note    移植自正点原子 HAL 版 sccb.c, 延时改为 DWT 实现, 不依赖 delay_us()
 ******************************************************************************
 */
#include "sccb.h"

/* 约 50us, SCCB 时钟约 10kHz(引脚内部上拉较弱时更可靠) */
#define SCCB_DELAY_US   50U

/**
 * @brief  DWT 微秒级延时
 */
static void sccb_delay(void)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = (SystemCoreClock / 1000000U) * SCCB_DELAY_US;

    while ((DWT->CYCCNT - start) < ticks)
    {
    }
}

/**
 * @brief  初始化 SCCB
 */
void sccb_init(void)
{
    GPIO_InitTypeDef gpio_init = {0};

    /* 使能 DWT 周期计数器用于微秒延时 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    SCCB_SCL_GPIO_CLK_ENABLE();
    SCCB_SDA_GPIO_CLK_ENABLE();

    /* SCL: 推挽输出, 上拉 */
    gpio_init.Pin   = SCCB_SCL_GPIO_PIN;
    gpio_init.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio_init.Pull  = GPIO_PULLUP;
    gpio_init.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(SCCB_SCL_GPIO_PORT, &gpio_init);

    /* SDA: 开漏输出, 上拉(开漏输出(=1)时也可以读取外部信号高低电平) */
    gpio_init.Pin   = SCCB_SDA_GPIO_PIN;
#if OV_SCCB_TYPE_NOD
    gpio_init.Mode  = GPIO_MODE_OUTPUT_PP;
#else
    gpio_init.Mode  = GPIO_MODE_OUTPUT_OD;
#endif
    HAL_GPIO_Init(SCCB_SDA_GPIO_PORT, &gpio_init);

#if OV_SCCB_TYPE_NOD
    SCCB_SDA_OUT();
    sccb_delay();
#endif

    sccb_stop();    /* 停止总线上所有设备 */
}

/**
 * @brief  产生 SCCB 起始信号: SCL 为高时 SDA 由高变低
 */
void sccb_start(void)
{
    SCCB_SDA(1);
    SCCB_SCL(1);
    sccb_delay();
    SCCB_SDA(0);
    sccb_delay();
    SCCB_SCL(0);    /* 钳住总线, 准备发送或接收数据 */
}

/**
 * @brief  产生 SCCB 停止信号: SCL 为高时 SDA 由低变高
 */
void sccb_stop(void)
{
    SCCB_SDA(0);
    sccb_delay();
    SCCB_SCL(1);
    sccb_delay();
    SCCB_SDA(1);
    sccb_delay();
}

/**
 * @brief  不产生 ACK 应答(读操作最后一个字节)
 */
void sccb_nack(void)
{
    sccb_delay();
    SCCB_SDA(1);
    SCCB_SCL(1);
    sccb_delay();
    SCCB_SCL(0);
    sccb_delay();
    SCCB_SDA(0);
    sccb_delay();
}

/**
 * @brief  SCCB 发送一个字节, 高位在前
 * @retval 0: 收到 ACK; 1: 未收到 ACK
 */
uint8_t sccb_send_byte(uint8_t data)
{
    uint8_t t;
    uint8_t res;

    for (t = 0; t < 8; t++)
    {
        SCCB_SDA((data & 0x80U) >> 7);
        sccb_delay();
        SCCB_SCL(1);
        sccb_delay();
        SCCB_SCL(0);
        data <<= 1;
    }

#if OV_SCCB_TYPE_NOD
    SCCB_SDA_IN();
    sccb_delay();
#endif

    SCCB_SDA(1);            /* 释放 SDA, 读第 9 位 ACK */
    sccb_delay();
    SCCB_SCL(1);
    sccb_delay();
    res = (SCCB_READ_SDA == GPIO_PIN_SET) ? 1U : 0U;
    SCCB_SCL(0);

#if OV_SCCB_TYPE_NOD
    SCCB_SDA_OUT();
    sccb_delay();
#endif

    return res;
}

/**
 * @brief  SCCB 读取一个字节, 高位在前
 */
uint8_t sccb_read_byte(void)
{
    uint8_t i;
    uint8_t receive = 0;

#if OV_SCCB_TYPE_NOD
    SCCB_SDA_IN();
    sccb_delay();
#endif

    for (i = 0; i < 8; i++)
    {
        sccb_delay();
        receive <<= 1;
        SCCB_SCL(1);
        if (SCCB_READ_SDA == GPIO_PIN_SET)
        {
            receive++;
        }
        sccb_delay();
        SCCB_SCL(0);
    }

#if OV_SCCB_TYPE_NOD
    SCCB_SDA_OUT();
    sccb_delay();
#endif

    return receive;
}
