/*
 * HE THONG BAO CHAY - PIC16F877A, thach anh 1MHz (XC8 / MPLAB X)
 *
 * Chan:
 *   RA0 : AO cam bien gas MQ-2
 *   RA1 : OUT LM35
 *   RA2 : D0 cam bien lua KY-026 (0 = co lua)
 *   RB1 : LED xanh     RB2 : LED do
 *   RC0 : Loa (qua R4 + Q1)
 *   RD1 : RS   RD2 : RW   RD3 : E   RD4..RD7 : D4..D7 (LCD 4-bit)
 */
#include <xc.h>
#include <stdint.h>

#pragma config FOSC = XT, WDTE = OFF, PWRTE = ON, BOREN = OFF
#pragma config LVP = OFF, CPD = OFF, WRT = OFF, CP = OFF

#define _XTAL_FREQ 4000000UL

#define LCD_RS RD1
#define LCD_RW RD2
#define LCD_EN RD3
#define LCD_D4 RD4
#define LCD_D5 RD5
#define LCD_D6 RD6
#define LCD_D7 RD7

#define LED_GREEN RB1
#define LED_RED   RB2
#define LOA       RC0
#define FLAME     RA2

#define TEMP_LIMIT_X10  500   /* 50.0 do C */
#define GAS_THRESHOLD   512   /* 0..1023, tren nguong = co gas */
#define FLAME_ACTIVE    0     /* KY-026: D0 = 0 khi co lua */

/* ---------- LCD ---------- */
static void lcd_nibble(uint8_t n)
{
    LCD_D4 = (n >> 0) & 1;
    LCD_D5 = (n >> 1) & 1;
    LCD_D6 = (n >> 2) & 1;
    LCD_D7 = (n >> 3) & 1;
    LCD_EN = 1; __delay_us(50);
    LCD_EN = 0; __delay_us(50);
}

static void lcd_send(uint8_t v, uint8_t rs)
{
    LCD_RS = rs;
    LCD_RW = 0;
    lcd_nibble(v >> 4);
    lcd_nibble(v & 0x0F);
    __delay_us(100);
}

static void lcd_cmd(uint8_t c)
{
    lcd_send(c, 0);
    __delay_ms(2);
}

static void lcd_char(char c)
{
    lcd_send((uint8_t)c, 1);
}

static void lcd_init(void)
{
    __delay_ms(50);
    LCD_RS = 0; LCD_RW = 0;
    lcd_nibble(0x03); __delay_ms(5);
    lcd_nibble(0x03); __delay_ms(1);
    lcd_nibble(0x03); __delay_ms(1);
    lcd_nibble(0x02);          /* chuyen sang 4-bit */
    lcd_cmd(0x28);             /* 4-bit, 2 dong */
    lcd_cmd(0x0C);             /* bat hien thi, tat con tro */
    lcd_cmd(0x06);             /* tang con tro */
    lcd_cmd(0x01);             /* xoa man hinh */
}

static void lcd_goto(uint8_t row, uint8_t col)
{
    lcd_cmd((row ? 0xC0 : 0x80) + col);
}

static void lcd_print(const char *s)
{
    while (*s) lcd_char(*s++);
}

static void lcd_num3(uint16_t n)   /* in 3 chu so, 000..999 */
{
    lcd_char('0' + (n / 100) % 10);
    lcd_char('0' + (n / 10) % 10);
    lcd_char('0' + n % 10);
}

/* ---------- ADC ---------- */
static uint16_t adc_read(uint8_t ch)
{
    ADCON0 = (uint8_t)(0x41 | (ch << 3));   /* Fosc/8, bat ADC */
    __delay_us(30);
    GO_nDONE = 1;
    while (GO_nDONE);
    return ((uint16_t)ADRESH << 8) | ADRESL;
}

/* ---------- Loa: song vuong ~1kHz ---------- */
static void loa_keu(uint16_t ms)
{
    for (uint16_t i = 0; i < ms; i++) {
        LOA = 1; __delay_us(500);
        LOA = 0; __delay_us(500);
    }
}

void main(void)
{
    uint16_t adc_temp, adc_gas, t_x10, gas_show;
    uint8_t gas, lua, nguy_hiem;

    /* AN0, AN1, AN3 la analog. RA2 la digital */
    ADCON1 = 0x84;
    TRISA  = 0xFF;
    TRISB  = 0x00;
    TRISC  = 0x00;
    TRISD  = 0x00;
    PORTB = 0; PORTC = 0; PORTD = 0;

    lcd_init();

    while (1) {
        /* LM35: 10 mV/do C. t_x10 = nhiet do x10 */
        adc_temp = adc_read(1);
        t_x10 = (uint16_t)(((uint32_t)adc_temp * 5000UL) / 1023UL);

        /* MQ-2 */
        adc_gas  = adc_read(0);
        gas      = (adc_gas > GAS_THRESHOLD);
        gas_show = adc_gas >> 2;          /* 0..255 de hien thi */

        /* KY-026 */
        lua = (FLAME == FLAME_ACTIVE);

        nguy_hiem = (t_x10 >= TEMP_LIMIT_X10) || gas || lua;

        /* Dong 1: T = nhiet do, G = gas, L = lua */
        lcd_goto(0, 0);
        lcd_print("T:");
        lcd_char('0' + (t_x10 / 100) % 10);
        lcd_char('0' + (t_x10 / 10) % 10);
        lcd_char('.');
        lcd_char('0' + t_x10 % 10);
        lcd_print(" G:");
        lcd_num3(gas_show);
        lcd_print(" L:");
        lcd_char(lua ? '0' : '1');        /* 1 = binh thuong, 0 = co lua */

        /* Dong 2: trang thai */
        lcd_goto(1, 0);
        if (nguy_hiem) {
            LED_GREEN = 0;
            LED_RED   = 1;
            lcd_print("   NGUY HIEM!   ");
            loa_keu(300);
        } else {
            LED_RED   = 0;
            LED_GREEN = 1;
            LOA       = 0;
            lcd_print("    AN TOAN     ");
            __delay_ms(300);
        }
    }
}