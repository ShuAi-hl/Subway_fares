/**
 ****************************************************************************************************
 * @file        lcd_zh.c
 * @brief       索引式中文显示: 字库数据在 zhfont.h, 本文件只负责"查表 + 绘制"
 *   @note      对应关系: zh_utf8 里第 N 个汉字 <-> zh_mat 第 N 组 32 字节点阵(顺序必须一致).
 *              点阵格式: 阴码, 逐列式, 每列 2 字节(上半/下半), 低位在前(bit0 为该列最上方像素).
 *              ASCII 字符自动复用 lcd.c 的 16 号字库; 背景色由全局 g_back_color 控制.
 ****************************************************************************************************
 */
#include "lcd_zh.h"
#include "lcd.h"
#include "zhfont.h"     /* zh_utf8[] + zh_mat[][32] + ZH_MAT_COUNT */

/*============================ 内部函数声明 ============================*/
static int  utf8_decode(const char *s, uint32_t *out_cp);
static void lcd_draw_chinese_16(uint16_t x, uint16_t y, const uint8_t *bmp, uint16_t color);

/**
 * @brief  UTF-8 解码单个码点
 * @retval 占用字节数(1~4), 非法时按 1 字节处理
 */
static int utf8_decode(const char *s, uint32_t *out_cp)
{
    uint8_t b0 = (uint8_t)s[0];

    if (b0 < 0x80)
    {
        *out_cp = b0;
        return 1;
    }
    if ((b0 & 0xE0) == 0xC0)
    {
        *out_cp = ((uint32_t)(b0 & 0x1F) << 6) | (uint32_t)((uint8_t)s[1] & 0x3F);
        return 2;
    }
    if ((b0 & 0xF0) == 0xE0)
    {
        *out_cp = ((uint32_t)(b0 & 0x0F) << 12)
                  | ((uint32_t)((uint8_t)s[1] & 0x3F) << 6)
                  | (uint32_t)((uint8_t)s[2] & 0x3F);
        return 3;
    }
    if ((b0 & 0xF8) == 0xF0)
    {
        *out_cp = ((uint32_t)(b0 & 0x07) << 18)
                  | ((uint32_t)((uint8_t)s[1] & 0x3F) << 12)
                  | ((uint32_t)((uint8_t)s[2] & 0x3F) << 6)
                  | (uint32_t)((uint8_t)s[3] & 0x3F);
        return 4;
    }

    *out_cp = b0;       /* 非法序列, 退化为单字节 */
    return 1;
}

/**
 * @brief  按 Unicode 码点查找 16x16 汉字点阵(索引式: 遍历 zh_utf8 比对顺序)
 * @retval 找到返回 32 字节点阵指针, 未找到返回 NULL
 */
const uint8_t *lcd_zh_find_glyph(uint32_t unicode_cp)
{
    const char *p = zh_utf8;
    uint32_t i = 0;

    while (*p && (i < ZH_MAT_COUNT))
    {
        uint32_t cp;
        int n = utf8_decode(p, &cp);

        if (cp == unicode_cp)
        {
            return zh_mat[i];       /* 第 i 个字 -> 第 i 组点阵 */
        }

        p += n;
        i++;
    }

    return (const uint8_t *)0;
}

/**
 * @brief  在 (x,y) 绘制一个 16x16 汉字
 *   @note  低位在前(LSB): bit0 是该列最上方像素; 每列 2 字节 = 上 8 行 + 下 8 行
 */
static void lcd_draw_chinese_16(uint16_t x, uint16_t y, const uint8_t *bmp, uint16_t color)
{
    uint8_t col, half, bit, temp;
    uint16_t y0 = y;

    for (col = 0; col < 16; col++)                 /* 16 列 */
    {
        for (half = 0; half < 2; half++)            /* 每列 2 字节 */
        {
            temp = bmp[col * 2 + half];
            for (bit = 0; bit < 8; bit++)           /* 1 字节 8 个点 */
            {
                if (temp & 0x01)
                {
                    lcd_draw_point(x, y, color);        /* 笔画 */
                }
                else
                {
                    lcd_draw_point(x, y, g_back_color); /* 背景 */
                }
                temp >>= 1;
                y++;
            }
        }
        y = y0;                                     /* 该列画完, y 复位 */
        x++;                                        /* 下一列 */
        if (x >= lcddev.width)
        {
            return;
        }
    }
}

/**
 * @brief  显示一串中英文混合字符串(16px), 自动换行到下一行(同 x 起点)
 * @param  x,y  : 起始坐标
 * @param  str  : UTF-8 字符串, 可含中文/英文/数字/标点
 * @param  color: 文字颜色
 */
void lcd_show_chinese_16(uint16_t x, uint16_t y, const char *str, uint16_t color)
{
    uint16_t x0 = x;

    while (*str)
    {
        uint32_t cp;
        int n = utf8_decode(str, &cp);

        if (cp < 0x80)
        {
            /* ASCII 字符: 复用 lcd.c 的 16 号字库 (宽 8, 高 16) */
            if (cp >= ' ' && cp <= '~')
            {
                lcd_show_char(x, y, (char)cp, 16, 0, color);
            }
            x += 8;
        }
        else
        {
            /* 汉字/全角字符: 查字库绘制 16x16 */
            const uint8_t *bmp = lcd_zh_find_glyph(cp);
            if (bmp != (const uint8_t *)0)
            {
                lcd_draw_chinese_16(x, y, bmp, color);
            }
            x += 16;    /* 未命中也步进 16, 保持排版 */
        }

        str += n;

        if (x + 8 > lcddev.width)      /* 简单换行: 右边留不足 8 像素就换行 */
        {
            x = x0;
            y += 16;
        }
        if (y + 16 > lcddev.height)
        {
            break;
        }
    }
}
