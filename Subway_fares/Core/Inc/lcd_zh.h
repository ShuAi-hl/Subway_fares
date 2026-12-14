/**
 ****************************************************************************************************
 * @file        lcd_zh.h
 * @brief       16x16 中文点阵字库 + 中文显示函数 (字库数据与实现在 lcd_zh.c, 由生成脚本产出)
 * @note        显示字符串编码固定为 UTF-8 (现代编辑器默认). 背景色由全局 g_back_color 决定.
 ****************************************************************************************************
 */
#ifndef __LCD_ZH_H
#define __LCD_ZH_H

#include "main.h"

/**
 * @brief  显示一串中英文混合字符串 (16px, UTF-8 编码), 自动换行
 * @param  x,y  : 起始坐标
 * @param  str  : UTF-8 字符串, 可含中文/英文/数字/标点
 * @param  color: 文字颜色
 */
void lcd_show_chinese_16(uint16_t x, uint16_t y, const char *str, uint16_t color);

/**
 * @brief  按 Unicode 码点查找 16x16 汉字点阵
 * @retval 找到返回 32 字节点阵指针, 未找到返回 NULL
 */
const uint8_t *lcd_zh_find_glyph(uint32_t unicode_cp);

#endif /* __LCD_ZH_H */
