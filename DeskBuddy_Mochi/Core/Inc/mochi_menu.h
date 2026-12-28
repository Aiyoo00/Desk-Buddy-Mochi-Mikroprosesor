#ifndef MOCHI_MENU_H
#define MOCHI_MENU_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

typedef enum {
    MENU_ACT_NONE = 0,
    MENU_ACT_EXIT,          /* menu ditutup tanpa perubahan */
    MENU_ACT_FOCUS_TOGGLE,  /* mulai / hentikan mode fokus */
    MENU_ACT_SET_TIME,      /* pakai hour, minute */
    MENU_ACT_ADD_SCHEDULE,  /* pakai hour, minute, label_id */
    MENU_ACT_CLEAR_SCHEDULE /* kosongkan semua jadwal */
} MochiMenuAction_t;

typedef struct {
    MochiMenuAction_t action;
    uint8_t hour;
    uint8_t minute;
    uint8_t label_id;       /* 1: Minum Air, 2: Istirahat, 3: Rapat, 4: Belajar */
} MochiMenuResult_t;

/** Buka menu utama. Jam sekarang dipakai sebagai nilai awal pengaturan waktu. */
void MochiMenu_Open(uint8_t cur_hour, uint8_t cur_min, uint8_t focus_active);
void MochiMenu_Close(void);
uint8_t MochiMenu_IsOpen(void);

/** Proses putaran & tekanan kenop. Menu menutup sendiri setelah 20 detik tanpa input. */
MochiMenuResult_t MochiMenu_Update(int8_t step, uint8_t click);

/** Gambar menu ke OLED, hanya kalau tampilannya berubah. */
void MochiMenu_Render(I2C_HandleTypeDef *hi2c);

#endif /* MOCHI_MENU_H */
