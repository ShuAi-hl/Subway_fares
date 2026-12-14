/**
 ******************************************************************************
 * @file    sccb.h
 * @brief   OV2640 SCCB(类I2C) 软件时序驱动
 * @note    移植自正点原子 HAL 版 sccb.c/sccb.h
 *          板上 SCCB_SCL = PD6, SCCB_SDA = PD7, SDA 使用开漏 + 上拉
 ******************************************************************************
 */
#ifndef __SCCB_H
#define __SCCB_H

#include "stm32f4xx_hal.h"

/* 引脚定义(与开发板原理图一致) */
#define SCCB_SCL_GPIO_PORT              GPIOD
#define SCCB_SCL_GPIO_PIN               GPIO_PIN_6
#define SCCB_SCL_GPIO_CLK_ENABLE()      do{ __HAL_RCC_GPIOD_CLK_ENABLE(); }while(0)

#define SCCB_SDA_GPIO_PORT              GPIOD
#define SCCB_SDA_GPIO_PIN               GPIO_PIN_7
/* 原版这里误写为 GPIOG 时钟(应为 GPIOD), 已修正 */
#define SCCB_SDA_GPIO_CLK_ENABLE()      do{ __HAL_RCC_GPIOD_CLK_ENABLE(); }while(0)

/* 1: SDA 推挽 + 输入/输出切换(模块无上拉时用); 0: 开漏 + 上拉 */
#define OV_SCCB_TYPE_NOD                0

#if OV_SCCB_TYPE_NOD
#define SCCB_SDA_IN()   do{ GPIOD->MODER &= ~(3U << (7 * 2)); GPIOD->MODER |= 0U << (7 * 2); }while(0)  /* PD7 输入 */
#define SCCB_SDA_OUT()  do{ GPIOD->MODER &= ~(3U << (7 * 2)); GPIOD->MODER |= 1U << (7 * 2); }while(0)  /* PD7 输出 */
#endif

/* IO 操作 */
#define SCCB_SCL(x)     do{ (x) ? HAL_GPIO_WritePin(SCCB_SCL_GPIO_PORT, SCCB_SCL_GPIO_PIN, GPIO_PIN_SET) \
                                : HAL_GPIO_WritePin(SCCB_SCL_GPIO_PORT, SCCB_SCL_GPIO_PIN, GPIO_PIN_RESET); }while(0)
#define SCCB_SDA(x)     do{ (x) ? HAL_GPIO_WritePin(SCCB_SDA_GPIO_PORT, SCCB_SDA_GPIO_PIN, GPIO_PIN_SET) \
                                : HAL_GPIO_WritePin(SCCB_SDA_GPIO_PORT, SCCB_SDA_GPIO_PIN, GPIO_PIN_RESET); }while(0)
#define SCCB_READ_SDA   HAL_GPIO_ReadPin(SCCB_SDA_GPIO_PORT, SCCB_SDA_GPIO_PIN)

/* 对外接口 */
void sccb_init(void);
void sccb_start(void);
void sccb_stop(void);
void sccb_nack(void);
uint8_t sccb_send_byte(uint8_t data);
uint8_t sccb_read_byte(void);

#endif /* __SCCB_H */
