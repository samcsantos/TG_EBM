#ifndef APP_FUNCS_H
#define APP_FUNCS_H

#include "stm32f1xx_hal.h"
#include <stdint.h>

/* ========================================================================= */
/* Constants                                                                 */
/* ========================================================================= */

#define BTN_DEBOUNCE_MS         50U
#define BTN_LONG_PRESS_MS       1500U
#define BTN_POLL_MS             10U

#define AD5933_DATA_TIMEOUT_MS  5000U
#define AD5933_SAMPLE_GAP_MS    0U
#define AD5933_SETTLING_CYCLES  32U

#define FREQ_MIN    1U
#define FREQ_MAX    100000U
#define RCAL_MIN    1U
#define RCAL_MAX    1000000U


/* 1 = DUT ligado atraves do buffer externo (circuito da Fig. 35 do datasheet) */
#define AD5933_EXT_BUFFER   0

/* Razao tensao_no_DUT / tensao_em_VOUT. Use 1.0f sem buffer.
 * Com buffer: R1/R2 (ou a razao medida no osciloscopio). 1.0f aqui e so
 * um valor provisorio: v_rms e i_ma ficam errados ate voce preencher. */
#define AD5933_EXT_ATTEN    1.0f

/* ========================================================================= */
/* States                                                                    */
/* ========================================================================= */

typedef enum
{
    ST_CONFIG = 0,
    ST_CALIBRATING,
    ST_READY,
    ST_MEASURING,
    ST_STOPPING,
    ST_ERROR
} AppState_t;

/* ========================================================================= */
/* Button events (uint8_t to save queue space)                               */
/* ========================================================================= */

#define BTN_EV_NONE   0U
#define BTN_EV_SHORT  1U
#define BTN_EV_LONG   2U

/* ========================================================================= */
/* Command (TaskApp -> TaskMeasure)                                          */
/* ========================================================================= */

#define CMD_NONE  0U
#define CMD_CAL   1U
#define CMD_START 2U
#define CMD_STOP  3U

typedef struct
{
    uint32_t freq_hz;
    uint32_t rcal_ohm;
    uint8_t  range;
    uint8_t  gain;
} MeasCfg_t;

typedef struct
{
    uint8_t   cmd;
    MeasCfg_t cfg;
} Ad5933Cmd_t;

/* ========================================================================= */
/* Message (TaskMeasure -> TaskApp)                                          */
/* ========================================================================= */

#define MSG_HW_OK       0U
#define MSG_HW_ERR      1U
#define MSG_CAL_OK      2U
#define MSG_CAL_ERR     3U
#define MSG_SAMPLE      4U
#define MSG_STOPPED     5U
#define MSG_ERR         6U

typedef struct
{
    float z_real;
    float z_imag;
    float v_rms;
    float i_ma;
    float z_mag;
    float phase;
} Sample_t;

typedef struct
{
    uint8_t  type;
    uint32_t err;
    Sample_t smp;
} Ad5933Msg_t;

/* ========================================================================= */
/* Calibration                                                               */
/* ========================================================================= */

typedef struct
{
    uint8_t  valid;
    int16_t  real;
    int16_t  imag;
    uint32_t rcal;
    uint32_t freq;
    uint8_t  range;
    uint8_t  gain;
} CalData_t;

/* ========================================================================= */
/* USB TX helpers (called only by AppTask)                                   */
/* ========================================================================= */

void usb_putc(char c);
void usb_puts(const char *s);
void usb_u32(uint32_t v);
void usb_i32(int32_t v);
void usb_fixed(float v, uint8_t dec);

/* ========================================================================= */
/* Range -> Vrms, Rout                                                       */
/* ========================================================================= */

float range_vrms(uint8_t range);
float range_rout(uint8_t range);

/* ========================================================================= */
/* Complex impedance calculation (uses static vars, no big stack)            */
/* ========================================================================= */

void calc_impedance(int16_t cal_re, int16_t cal_im,
                    int16_t meas_re, int16_t meas_im,
                    uint32_t rcal, float rout, Sample_t *out);

/* ========================================================================= */
/* Command parser (called only in CONFIG state)                              */
/* ========================================================================= */

void parse_cmd(char *line, MeasCfg_t *cfg, uint8_t *cal_invalid);

/* ========================================================================= */
/* Print helpers                                                             */
/* ========================================================================= */

void print_banner(void);
void print_help(void);
void print_cfg(const MeasCfg_t *cfg);
void print_csv(const Sample_t *s);

#endif /* APP_FUNCS_H */
