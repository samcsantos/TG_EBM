#include "app_funcs.h"
#include "ad5933_stm32_2.h"
#include "usbd_cdc_if.h"
#include <math.h>
#include <string.h>

/* ========================================================================= */
/* USB TX                                                                    */
/* ========================================================================= */

void usb_putc(char c)
{
    uint32_t t0 = HAL_GetTick();
    for (;;)
    {
        uint8_t r = CDC_Transmit_FS((uint8_t *)&c, 1);
        if (r == USBD_OK) return;
        if (r != USBD_BUSY) return;
        if ((HAL_GetTick() - t0) > 500U) return;
    }
}

void usb_puts(const char *s)
{
    while (*s) usb_putc(*s++);
}

void usb_u32(uint32_t v)
{
    char buf[10];
    uint8_t i = 0;
    if (v == 0U) { usb_putc('0'); return; }
    while (v > 0U) { buf[i++] = (char)('0' + v % 10U); v /= 10U; }
    while (i > 0U) usb_putc(buf[--i]);
}

void usb_i32(int32_t v)
{
    if (v < 0) { usb_putc('-'); v = -v; }
    usb_u32((uint32_t)v);
}

void usb_fixed(float v, uint8_t dec)
{
    static const uint32_t p10[7] = {1,10,100,1000,10000,100000,1000000};
    if (dec > 6U) dec = 6U;
    if (v < 0.0f) { usb_putc('-'); v = -v; }
    uint32_t ip = (uint32_t)v;
    float fr = v - (float)ip;
    uint32_t sc = p10[dec];
    uint32_t fp = (uint32_t)(fr * (float)sc + 0.5f);
    if (fp >= sc) { ip++; fp -= sc; }
    usb_u32(ip);
    if (dec > 0U)
    {
        usb_putc('.');
        for (uint8_t i = dec; i > 0U; i--)
        {
            uint8_t d = (uint8_t)((fp / p10[i-1U]) % 10U);
            usb_putc((char)('0' + d));
        }
    }
}

/* ========================================================================= */
/* Range -> Vrms, Rout                                                       */
/* ========================================================================= */

float range_vrms(uint8_t range)
{
    switch (range)
    {
        case AD5933_RANGE_2000mVpp: return 0.707107f;
        case AD5933_RANGE_1000mVpp: return 0.353553f;
        case AD5933_RANGE_400mVpp:  return 0.141421f;
        case AD5933_RANGE_200mVpp:  return 0.070711f;
        default:                    return 0.353553f;
    }
}

float range_rout(uint8_t range)
{
#if AD5933_EXT_BUFFER
    (void)range;
    return 0.0f;      /* o buffer isola o ROUT do AD5933 do DUT */
#else
    switch (range)
    {
        case AD5933_RANGE_2000mVpp: return 200.0f;
        case AD5933_RANGE_1000mVpp: return 2400.0f;
        case AD5933_RANGE_400mVpp:  return 1000.0f;
        case AD5933_RANGE_200mVpp:  return 600.0f;
        default:                    return 2400.0f;
    }
#endif
}

/* ========================================================================= */
/* Complex impedance (static intermediates to save stack)                    */
/* ========================================================================= */

void calc_impedance(int16_t cal_re, int16_t cal_im, int16_t meas_re, int16_t meas_im,
                    uint32_t rcal, float rout, Sample_t *out)
{
    float a = cal_re, b = cal_im, c = meas_re, d = meas_im;
    float den = c*c + d*d;
    if (den < 1.0f) { memset(out, 0, sizeof(*out)); return; }

    float k = (float)rcal + rout;                 /* Rcal + ROUT */
    /* Z+ROUT = k * conj(Mcal/M) = k*(a-jb)(c+jd)/den */
    out->z_real = k * (a*c + b*d) / den - rout;
    out->z_imag = k * (a*d - b*c) / den;
    out->z_mag  = sqrtf(out->z_real*out->z_real + out->z_imag*out->z_imag);
    out->phase  = atan2f(out->z_imag, out->z_real) * 57.2957795f;
}
/* rout típico: 2000mV -> 200, 1000mV -> 2400, 400mV -> 1000, 200mV -> 600 */

/* ========================================================================= */
/* Simple integer parser (no sscanf)                                         */
/* ========================================================================= */

static uint32_t parse_u32(const char *s, uint8_t *ok)
{
    uint32_t v = 0;
    *ok = 0;
    while (*s == ' ') s++;
    if (*s < '0' || *s > '9') return 0;
    while (*s >= '0' && *s <= '9')
    {
        v = v * 10U + (uint32_t)(*s - '0');
        s++;
    }
    *ok = 1;
    return v;
}

static void to_upper(char *s)
{
    while (*s)
    {
        if (*s >= 'a' && *s <= 'z') *s -= 32;
        s++;
    }
}

/* ========================================================================= */
/* Command parser                                                            */
/* ========================================================================= */

void parse_cmd(char *line, MeasCfg_t *cfg, uint8_t *cal_invalid)
{
    to_upper(line);

    if (strcmp(line, "HELP") == 0)
    {
        print_help();
        return;
    }

    if (strcmp(line, "STATUS") == 0)
    {
        print_cfg(cfg);
        return;
    }

    if (strcmp(line, "DEFAULT") == 0)
    {
        cfg->freq_hz  = 50000U;
        cfg->rcal_ohm = 1000U;
        cfg->range    = AD5933_RANGE_1000mVpp;
        cfg->gain     = AD5933_GAIN_X1;
        *cal_invalid  = 1;
        usb_puts("Defaults restored.\r\n");
        return;
    }

    if (strncmp(line, "FREQ ", 5) == 0)
    {
        uint8_t ok;
        uint32_t v = parse_u32(line + 5, &ok);
        if (ok && v >= FREQ_MIN && v <= FREQ_MAX)
        {
            cfg->freq_hz = v;
            *cal_invalid = 1;
            usb_puts("FREQ="); usb_u32(v); usb_puts(" Hz\r\n");
        }
        else usb_puts("ERR: FREQ 1..100000\r\n");
        return;
    }

    if (strncmp(line, "RCAL ", 5) == 0)
    {
        uint8_t ok;
        uint32_t v = parse_u32(line + 5, &ok);
        if (ok && v >= RCAL_MIN && v <= RCAL_MAX)
        {
            cfg->rcal_ohm = v;
            *cal_invalid = 1;
            usb_puts("RCAL="); usb_u32(v); usb_puts(" ohm\r\n");
        }
        else usb_puts("ERR: RCAL 1..1000000\r\n");
        return;
    }

    if (strncmp(line, "RANGE ", 6) == 0)
    {
        uint8_t ok;
        uint32_t v = parse_u32(line + 6, &ok);
        if (ok)
        {
            uint8_t r = 0xFF;
            if (v == 200)  r = AD5933_RANGE_200mVpp;
            if (v == 400)  r = AD5933_RANGE_400mVpp;
            if (v == 1000) r = AD5933_RANGE_1000mVpp;
            if (v == 2000) r = AD5933_RANGE_2000mVpp;
            if (r != 0xFF)
            {
                cfg->range = r;
                *cal_invalid = 1;
                usb_puts("RANGE="); usb_u32(v); usb_puts(" mVpp\r\n");
                return;
            }
        }
        usb_puts("ERR: RANGE 200|400|1000|2000\r\n");
        return;
    }

    if (strncmp(line, "GAIN ", 5) == 0)
    {
        uint8_t ok;
        uint32_t v = parse_u32(line + 5, &ok);
        if (ok && v == 1U)
        {
            cfg->gain = AD5933_GAIN_X1;
            *cal_invalid = 1;
            usb_puts("GAIN=x1\r\n");
        }
        else if (ok && v == 5U)
        {
            cfg->gain = AD5933_GAIN_X5;
            *cal_invalid = 1;
            usb_puts("GAIN=x5\r\n");
        }
        else usb_puts("ERR: GAIN 1|5\r\n");
        return;
    }

    usb_puts("ERR: unknown cmd. HELP?\r\n");
}

/* ========================================================================= */
/* Print helpers                                                             */
/* ========================================================================= */

void print_banner(void)
{
    usb_puts("\r\n=== AD5933 Impedance Meter ===\r\n");
    usb_puts("STM32F103 + FreeRTOS\r\n\r\n");
}

void print_help(void)
{
    usb_puts("Commands (CONFIG only):\r\n");
    usb_puts("HELP\r\nSTATUS\r\nFREQ <Hz>\r\nRCAL <ohm>\r\n");
    usb_puts("RANGE <200|400|1000|2000>\r\nGAIN <1|5>\r\nDEFAULT\r\n");
    usb_puts("Btn short: cal/start/stop\r\n");
    usb_puts("Btn long: defaults/back\r\n\r\n");
}

void print_cfg(const MeasCfg_t *cfg)
{
    usb_puts("FREQ=");  usb_u32(cfg->freq_hz);  usb_puts(" Hz\r\n");
    usb_puts("RCAL=");  usb_u32(cfg->rcal_ohm); usb_puts(" ohm\r\n");
    usb_puts("RANGE=");
    switch (cfg->range)
    {
        case AD5933_RANGE_200mVpp:  usb_puts("200");  break;
        case AD5933_RANGE_400mVpp:  usb_puts("400");  break;
        case AD5933_RANGE_1000mVpp: usb_puts("1000"); break;
        case AD5933_RANGE_2000mVpp: usb_puts("2000"); break;
        default: usb_puts("?"); break;
    }
    usb_puts(" mVpp\r\n");
    usb_puts("ROUT=");
    usb_fixed(range_rout(cfg->range), 0);
    usb_puts(" ohm\r\n");
    usb_puts("GAIN=x");
    usb_u32((cfg->gain == AD5933_GAIN_X1) ? 1U : 5U);
    usb_puts("\r\n");
}

void print_csv(const Sample_t *s)
{
    usb_fixed(s->z_real, 2); usb_putc(',');
    usb_fixed(s->z_imag, 2); usb_putc(',');
    usb_fixed(s->v_rms,  4); usb_putc(',');
    usb_fixed(s->i_ma,   4); usb_putc(',');
    usb_fixed(s->z_mag,  2); usb_putc(',');
    usb_fixed(s->phase,  2); usb_puts("\r\n");
}
