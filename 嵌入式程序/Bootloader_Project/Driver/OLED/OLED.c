/************************************************************
 * 文件：OLED.c
 * 平台：CIMC IHD V1.0
 * 说明：SSD1306 128x32 — PB8=SCL, PB9=SDA, 软件 I2C
 ************************************************************/

#include "oled.h"
#include "oledfont.h"

u8 OLED_GRAM[144][4];

/************************************************************
 * Function :       IIC_delay
 * Comment  :       软件 I2C 延时, volatile 防编译器优化
 ************************************************************/
void IIC_delay(void)
{
    volatile uint16_t t = 120;
    while (t--);
}

/************************************************************
 * Function :       I2C_Start
 * Comment  :       I2C 起始信号: SCL高时 SDA 高→低
 ************************************************************/
void I2C_Start(void)
{
    gpio_mode_set(OLED_SDA_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, OLED_SDA_PIN);
    gpio_output_options_set(OLED_SDA_PORT, GPIO_OTYPE_OD, GPIO_OSPEED_50MHZ, OLED_SDA_PIN);

    OLED_SDIN_Set();
    OLED_SCLK_Set();
    IIC_delay();
    OLED_SDIN_Clr();
    IIC_delay();
    OLED_SCLK_Clr();
    IIC_delay();
}

/************************************************************
 * Function :       I2C_Stop
 * Comment  :       I2C 停止信号: SCL高时 SDA 低→高
 ************************************************************/
void I2C_Stop(void)
{
    gpio_mode_set(OLED_SDA_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, OLED_SDA_PIN);
    gpio_output_options_set(OLED_SDA_PORT, GPIO_OTYPE_OD, GPIO_OSPEED_50MHZ, OLED_SDA_PIN);

    OLED_SDIN_Clr();
    OLED_SCLK_Set();
    IIC_delay();
    OLED_SDIN_Set();
}

/************************************************************
 * Function :       I2C_WaitAck
 * Comment  :       等待从机 ACK, 超时 254 次后发 STOP
 ************************************************************/
void I2C_WaitAck(void)
{
    u8 t;

    OLED_SDIN_Set();
    IIC_delay();
    OLED_SCLK_Set();
    IIC_delay();

    gpio_mode_set(OLED_SDA_PORT, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, OLED_SDA_PIN);
    while (IIC_READ_SDA)
    {
        t++;
        if (t > 254)
        {
            I2C_Stop();
        }
    }
    OLED_SCLK_Clr();
    IIC_delay();

    gpio_mode_set(OLED_SDA_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, OLED_SDA_PIN);
    gpio_output_options_set(OLED_SDA_PORT, GPIO_OTYPE_OD, GPIO_OSPEED_50MHZ, OLED_SDA_PIN);
}

/************************************************************
 * Function :       Send_Byte
 * Comment  :       发送一个字节, MSB first
 ************************************************************/
void Send_Byte(u8 dat)
{
    u8 i;
    for (i = 0; i < 8; i++)
    {
        OLED_SCLK_Clr();
        if (dat & 0x80)
        {
            OLED_SDIN_Set();
        }
        else
        {
            OLED_SDIN_Clr();
        }
        IIC_delay();
        OLED_SCLK_Set();
        IIC_delay();
        OLED_SCLK_Clr();
        dat <<= 1;
    }
}

/************************************************************
 * Function :       OLED_WR_Byte
 * Comment  :       SSD1306 写一字节: 从地址 0x78, mode=0命令/1数据
 ************************************************************/
void OLED_WR_Byte(u8 dat, u8 mode)
{
    I2C_Start();
    Send_Byte(0x78);
    I2C_WaitAck();
    if (mode) { Send_Byte(0x40); }
    else { Send_Byte(0x00); }
    I2C_WaitAck();
    Send_Byte(dat);
    I2C_WaitAck();
    I2C_Stop();
}

/************************************************************
 * Function :       OLED_DisPlay_On
 * Comment  :       开启 OLED 显示 (charge pump + display on)
 ************************************************************/
void OLED_DisPlay_On(void)
{
    OLED_WR_Byte(0x8D, OLED_CMD);
    OLED_WR_Byte(0x14, OLED_CMD);
    OLED_WR_Byte(0xAF, OLED_CMD);
}

/************************************************************
 * Function :       OLED_Refresh
 * Comment  :       将 GRAM 全部写入 SSD1306 (4页 x 128列)
 ************************************************************/
void OLED_Refresh(void)
{
    u8 i, n;
    for (i = 0; i < 4; i++)
    {
        OLED_WR_Byte(0xb0 + i, OLED_CMD);
        OLED_WR_Byte(0x00, OLED_CMD);
        OLED_WR_Byte(0x10, OLED_CMD);
        for (n = 0; n < 128; n++)
            OLED_WR_Byte(OLED_GRAM[n][i], OLED_DATA);
    }
}

/************************************************************
 * Function :       OLED_Clear
 * Comment  :       清空 GRAM 并刷新显示
 ************************************************************/
void OLED_Clear(void)
{
    u8 i, n;
    for (i = 0; i < 4; i++)
    {
        for (n = 0; n < 128; n++)
        {
            OLED_GRAM[n][i] = 0;
        }
    }
    OLED_Refresh();
}

/************************************************************
 * Function :       OLED_DrawPoint
 * Comment  :       在 (x:0~127, y:0~31) 画一个点
 ************************************************************/
void OLED_DrawPoint(u8 x, u8 y)
{
    u8 i, m, n;
    i = y / 8;
    m = y % 8;
    n = 1 << m;
    OLED_GRAM[x][i] |= n;
}

/************************************************************
 * Function :       OLED_ClearPoint
 * Comment  :       清除 (x:0~127, y:0~31) 的一个点
 ************************************************************/
void OLED_ClearPoint(u8 x, u8 y)
{
    u8 i, m, n;
    i = y / 8;
    m = y % 8;
    n = 1 << m;
    OLED_GRAM[x][i] = ~OLED_GRAM[x][i];
    OLED_GRAM[x][i] |= n;
    OLED_GRAM[x][i] = ~OLED_GRAM[x][i];
}

/************************************************************
 * Function :       OLED_ShowChar
 * Comment  :       显示一个 ASCII 字符, size1=12/16/24
 ************************************************************/
void OLED_ShowChar(u8 x, u8 y, u8 chr, u8 size1)
{
    u8 i, m, temp, size2, chr1;
    u8 y0 = y;
    size2 = (size1 / 8 + ((size1 % 8) ? 1 : 0)) * (size1 / 2);
    chr1 = chr - ' ';
    for (i = 0; i < size2; i++)
    {
        if (size1 == 12)
        {
            temp = asc2_1206[chr1][i];
        }
        else if (size1 == 16)
        {
            temp = asc2_1608[chr1][i];
        }
        else if (size1 == 24)
        {
            temp = asc2_2412[chr1][i];
        }
        else return;
        for (m = 0; m < 8; m++)
        {
            if (temp & 0x80) OLED_DrawPoint(x, y);
            else OLED_ClearPoint(x, y);
            temp <<= 1;
            y++;
            if ((y - y0) == size1)
            {
                y = y0;
                x++;
                break;
            }
        }
    }
}

/************************************************************
 * Function :       OLED_ShowString
 * Comment  :       显示字符串, 支持自动换行
 ************************************************************/
void OLED_ShowString(u8 x, u8 y, u8* chr, u8 size1)
{
    while ((*chr >= ' ') && (*chr <= '~'))
    {
        OLED_ShowChar(x, y, *chr, size1);
        x += size1 / 2;
        if (x > 128 - size1)
        {
            x = 0;
            y += 2;
        }
        chr++;
    }
}

/************************************************************
 * Function :       OLED_Init
 * Comment  :       SSD1306 初始化序列, PB8=SCL/PB9=SDA 开漏输出
 *                   上电延时 500ms 等待 OLED 硬件复位
 ************************************************************/
void OLED_Init(void)
{
    rcu_periph_clock_enable(RCU_GPIOB);

    gpio_mode_set(OLED_SCL_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, OLED_SCL_PIN);
    gpio_output_options_set(OLED_SCL_PORT, GPIO_OTYPE_OD, GPIO_OSPEED_50MHZ, OLED_SCL_PIN);
    OLED_SCLK_Set();
    gpio_mode_set(OLED_SDA_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_PULLUP, OLED_SDA_PIN);
    gpio_output_options_set(OLED_SDA_PORT, GPIO_OTYPE_OD, GPIO_OSPEED_50MHZ, OLED_SDA_PIN);
    OLED_SDIN_Set();

    delay_1ms(500);

    OLED_WR_Byte(0xAE, OLED_CMD);//--turn off oled panel
    OLED_WR_Byte(0x00, OLED_CMD);//---set low column address
    OLED_WR_Byte(0x10, OLED_CMD);//---set high column address
    OLED_WR_Byte(0x40, OLED_CMD);//--set start line address
    OLED_WR_Byte(0x81, OLED_CMD);//--set contrast control register
    OLED_WR_Byte(0xCF, OLED_CMD);// Set SEG Output Current Brightness
    OLED_WR_Byte(0xA1, OLED_CMD);//--Set SEG/Column Mapping 0xa0左右反置 0xa1正常
    OLED_WR_Byte(0xC8, OLED_CMD);//Set COM/Row Scan Direction 0xc0上下反置 0xc8正常
    OLED_WR_Byte(0xA6, OLED_CMD);//--set normal display
    OLED_WR_Byte(0xA8, OLED_CMD);//--set multiplex ratio(1 to 64)
    OLED_WR_Byte(0x1f, OLED_CMD);//--1/64 duty
    OLED_WR_Byte(0xD3, OLED_CMD);//-set display offset
    OLED_WR_Byte(0x00, OLED_CMD);//-not offset
    OLED_WR_Byte(0xd5, OLED_CMD);//--set display clock divide ratio/oscillator frequency
    OLED_WR_Byte(0x80, OLED_CMD);//--set divide ratio, Set Clock as 100 Frames/Sec
    OLED_WR_Byte(0xD9, OLED_CMD);//--set pre-charge period
    OLED_WR_Byte(0xF1, OLED_CMD);//Set Pre-Charge as 15 Clocks & Discharge as 1 Clock
    OLED_WR_Byte(0xDA, OLED_CMD);//--set com pins hardware configuration
    OLED_WR_Byte(0x00, OLED_CMD);
    OLED_WR_Byte(0xDB, OLED_CMD);//--set vcomh
    OLED_WR_Byte(0x40, OLED_CMD);//Set VCOM Deselect Level
    OLED_WR_Byte(0x20, OLED_CMD);//-Set Page Addressing Mode (0x00/0x01/0x02)
    OLED_WR_Byte(0x02, OLED_CMD);//
    OLED_WR_Byte(0x8D, OLED_CMD);//--set Charge Pump enable/disable
    OLED_WR_Byte(0x14, OLED_CMD);//--set(0x10) disable
    OLED_WR_Byte(0xA4, OLED_CMD);// Disable Entire Display On (0xa4/0xa5)
    OLED_WR_Byte(0xA6, OLED_CMD);// Disable Inverse Display On (0xa6/a7)
    OLED_WR_Byte(0xAF, OLED_CMD);
    OLED_Clear();
}

/****************************End*****************************/
