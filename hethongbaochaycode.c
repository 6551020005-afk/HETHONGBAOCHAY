/*
 * HE THONG BAO CHAY - PIC16F877A, thach anh 1MHz (XC8 / MPLAB X)
 *
 * Chan:
 *   RA0 : OUT cam bien khi gas MQ-2 (LogicState, 1 = nguy hiem)
 *   RA1 : OUT LM35 (analog)
 *   RA2 : OUT cam bien lua Flame (LogicState, 1 = nguy hiem)
 *   RB1 : LED xanh        RB2 : LED do
 *   RC0 : Loa (qua R4 + Q1)
 *   RD1 : RS   RD2 : RW   RD3 : E   RD4..RD7 : D4..D7 (LCD 4-bit)
 *
 * Logic:
 *   Nhiet do < 50 C, gas = 0, lua = 0 -> LCD "AN TOAN", LED xanh sang
 *   Nhiet do >= 50 C hoac gas = 1 hoac lua = 1 -> LCD "NGUY HIEM", LED do sang + loa keu
 */
#include <xc.h>
#include <stdint.h>

#pragma config FOSC = XT, WDTE = OFF, PWRTE = ON, BOREN = OFF
#pragma config LVP = OFF, CPD = OFF, WRT = OFF, CP = OFF

#define _XTAL_FREQ 1000000UL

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

#define TEMP_LIMIT_X10 500   /* 50.0 do C */

/* Muc logic ma cam bien xuat ra khi CO nguy hiem (1 hoac 0).
   Neu khong co gi ma van bao nguy hiem thi doi 1 -> 0 */
/* Nguong ADC (0..1023) de coi chan gas la muc 1. Xem so G tren LCD roi chinh lai */
#define GAS_THRESHOLD 512
#define GAS_ACTIVE   1
#define FLAME_ACTIVE 1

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
    if (!rs && v < 4) __delay_ms(2);
}

static void lcd_init(void)
{
    __delay_ms(50);
    LCD_RS = 0; LCD_RW = 0;
    lcd_nibble(0x03); __delay_ms(5);
    lcd_nibble(0x03); __delay_ms(1);
    lcd_nibble(0x03); __delay_ms(1);
    lcd_nibble(0x02);
    lcd_send(0x28, 0);   /* 4-bit, 2 dong */
    lcd_send(0x0C, 0);   /* bat hien thi */
    lcd_send(0x06, 0);
    lcd_send(0x01, 0);   /* xoa */
}

static void lcd_goto(uint8_t row, uint8_t col)
{
    lcd_send((row ? 0xC0 : 0x80) + col, 0);
}

static void lcd_print(const char *s)
{
    while (*s) lcd_send((uint8_t)*s++, 1);
}

/* ---------- ADC (LM35 o RA1 = AN1) ---------- */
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
    uint16_t t_x10;
    uint16_t gas_adc;
    uint8_t gas_raw, lua_raw, gas, lua, nguy_hiem;

    /* ADCON1 = 0x84: ket qua can phai, AN0/AN1/AN3 analog, con lai (RA2, RA5, RE) la digital */
    ADCON1 = 0x84;
    TRISA  = 0xFF;      /* RA0, RA1, RA2 : ngo vao */
    TRISB  = 0x00;      /* RB1, RB2 : LED */
    TRISC  = 0x00;      /* RC0 : loa */
    TRISD  = 0x00;      /* LCD */
    PORTB = 0; PORTC = 0; PORTD = 0;

    lcd_init();

    while (1) {
        /* LM35: 10mV/do C ; mV = adc*5000/1023 ; (do C x10) = mV */
        t_x10 = (uint16_t)(((uint32_t)adc_read(1) * 5000UL) / 1023UL);

        /* RA0 dang cau hinh analog (de RA1 doc duoc ADC) nen doc muc logic bang ADC: > 2.5V = 1 */
        gas_adc = adc_read(0);
        gas_raw = (gas_adc > GAS_THRESHOLD) ? 1 : 0;
        lua_raw = FLAME ? 1 : 0;
        gas = (gas_raw == GAS_ACTIVE);
        lua = (lua_raw == FLAME_ACTIVE);

        nguy_hiem = (t_x10 >= TEMP_LIMIT_X10) || gas || lua;

        /* Dong 1: nhiet do + muc that cua chan gas (G) va lua (L) */
        lcd_goto(0, 0);
        lcd_print("T:");
        lcd_send('0' + (t_x10 / 100) % 10, 1);
        lcd_send('0' + (t_x10 / 10) % 10, 1);
        lcd_send('.', 1);
        lcd_send('0' + t_x10 % 10, 1);
        lcd_print(" G:");
        /* hien gas_adc/4 (000..255) de du 3 chu so: 255 ~ 5V, 128 ~ 2.5V */
        lcd_send('0' + ((gas_adc >> 2) / 100) % 10, 1);
        lcd_send('0' + ((gas_adc >> 2) / 10) % 10, 1);
        lcd_send('0' + (gas_adc >> 2) % 10, 1);
        lcd_print(" L:");
        lcd_send('0' + lua_raw, 1);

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
