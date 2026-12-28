#ifndef MOCHI_INPUT_H
#define MOCHI_INPUT_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

/*
 * Input fisik Mochi (tidak perlu mengubah .ioc, semua pin diatur di MochiInput_Init):
 *   KY-040 CLK -> PA8  (TIM1_CH1)
 *   KY-040 DT  -> PA9  (TIM1_CH2)
 *   KY-040 SW  -> PA10 (aktif LOW,  pull-up)
 *   Tombol     -> PB5  (aktif HIGH, pull-down, kaki lain ke 3,3 V)
 */

/* Kalau arah putar terbalik, ganti 1 menjadi -1 */
#define MOCHI_ENC_DIR       1

#define MOCHI_BTN_HOLD_MS   700U   /* tahan >= 700 ms dianggap tekan lama */

typedef struct {
    int8_t  step;       /* + = putar kanan, - = putar kiri, 0 = diam */
    uint8_t enc_click;  /* 1 = kenop KY-040 ditekan */
    uint8_t btn_tap;    /* 1 = tombol PB5 ditekan singkat */
    uint8_t btn_hold;   /* 1 = tombol PB5 ditahan >= 700 ms */
} MochiInput_t;

/** Siapkan TIM1 (mode encoder) serta pin PA8, PA9, PA10, PB5. */
void MochiInput_Init(void);

/** Dipanggil tiap 1 ms dari SysTick_Handler untuk menyaring pantulan kontak tombol. */
void MochiInput_Tick1ms(void);

/** Ambil kejadian input terbaru. Mengembalikan 1 kalau ada input. */
uint8_t MochiInput_Read(MochiInput_t *in);

#endif /* MOCHI_INPUT_H */
