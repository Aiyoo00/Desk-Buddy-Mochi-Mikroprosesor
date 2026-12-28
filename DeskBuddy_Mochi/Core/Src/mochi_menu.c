#include "mochi_menu.h"
#include "mochi_oled.h"
#include <stdio.h>
#include <string.h>

#define MENU_TIMEOUT_MS 20000U

typedef enum {
    PAGE_CLOSED = 0,
    PAGE_MAIN,
    PAGE_HOUR,
    PAGE_MINUTE,
    PAGE_LABEL,
    PAGE_CONFIRM
} MenuPage_t;

enum { ITEM_FOCUS = 0, ITEM_SET_TIME, ITEM_ADD, ITEM_CLEAR, ITEM_EXIT, ITEM_COUNT };

static const char *const s_labels[4] = {"MINUM AIR", "ISTIRAHAT", "RAPAT", "BELAJAR"};

static MenuPage_t s_page = PAGE_CLOSED;
static MochiMenuAction_t s_task = MENU_ACT_NONE; /* tugas yang sedang diisi */
static uint8_t s_main_sel = 0;
static uint8_t s_label_sel = 0;
static uint8_t s_yes = 0;
static uint8_t s_hour = 0;
static uint8_t s_minute = 0;
static uint8_t s_focus_on = 0;
static uint8_t s_dirty = 0;
static uint32_t s_last_ms = 0;

static uint8_t wrap(int32_t value, int32_t count)
{
    value %= count;
    if (value < 0) {
        value += count;
    }
    return (uint8_t)value;
}

void MochiMenu_Open(uint8_t cur_hour, uint8_t cur_min, uint8_t focus_active)
{
    s_page = PAGE_MAIN;
    s_task = MENU_ACT_NONE;
    s_main_sel = 0;
    s_label_sel = 0;
    s_yes = 0;
    s_hour = cur_hour;
    s_minute = cur_min;
    s_focus_on = focus_active;
    s_dirty = 1;
    s_last_ms = HAL_GetTick();
}

void MochiMenu_Close(void)
{
    s_page = PAGE_CLOSED;
}

uint8_t MochiMenu_IsOpen(void)
{
    return (s_page != PAGE_CLOSED) ? 1U : 0U;
}

static MochiMenuResult_t finish(MochiMenuAction_t action)
{
    MochiMenuResult_t res = {action, s_hour, s_minute, (uint8_t)(s_label_sel + 1U)};
    s_page = PAGE_CLOSED;
    return res;
}

MochiMenuResult_t MochiMenu_Update(int8_t step, uint8_t click)
{
    MochiMenuResult_t none = {MENU_ACT_NONE, 0, 0, 0};
    if (s_page == PAGE_CLOSED) {
        return none;
    }

    uint32_t now = HAL_GetTick();
    if (step == 0 && !click) {
        return ((now - s_last_ms) >= MENU_TIMEOUT_MS) ? finish(MENU_ACT_EXIT) : none;
    }
    s_last_ms = now;
    s_dirty = 1;

    if (step != 0) {
        switch (s_page) {
        case PAGE_MAIN:    s_main_sel = wrap((int32_t)s_main_sel + step, ITEM_COUNT); break;
        case PAGE_HOUR:    s_hour = wrap((int32_t)s_hour + step, 24); break;
        case PAGE_MINUTE:  s_minute = wrap((int32_t)s_minute + step, 60); break;
        case PAGE_LABEL:   s_label_sel = wrap((int32_t)s_label_sel + step, 4); break;
        case PAGE_CONFIRM: s_yes = wrap((int32_t)s_yes + step, 2); break;
        default: break;
        }
    }
    if (!click) {
        return none;
    }

    switch (s_page) {
    case PAGE_MAIN:
        switch (s_main_sel) {
        case ITEM_FOCUS:
            return finish(MENU_ACT_FOCUS_TOGGLE);
        case ITEM_SET_TIME:
            s_task = MENU_ACT_SET_TIME;
            s_page = PAGE_HOUR;
            break;
        case ITEM_ADD:
            s_task = MENU_ACT_ADD_SCHEDULE;
            s_page = PAGE_HOUR;
            break;
        case ITEM_CLEAR:
            s_task = MENU_ACT_CLEAR_SCHEDULE;
            s_yes = 0;
            s_page = PAGE_CONFIRM;
            break;
        default:
            return finish(MENU_ACT_EXIT);
        }
        break;
    case PAGE_HOUR:
        s_page = PAGE_MINUTE;
        break;
    case PAGE_MINUTE:
        if (s_task == MENU_ACT_SET_TIME) {
            return finish(MENU_ACT_SET_TIME);
        }
        s_page = PAGE_LABEL;
        break;
    case PAGE_LABEL:
        s_yes = 1;
        s_page = PAGE_CONFIRM;
        break;
    case PAGE_CONFIRM:
        return finish(s_yes ? s_task : MENU_ACT_EXIT);
    default:
        break;
    }
    return none;
}

static void draw_title(const char *title)
{
    MochiOLED_DrawString(2, 0, title, 1, 1);
    MochiOLED_DrawHLine(0, 9, 128, 1);
}

static void draw_row(int y, const char *text, uint8_t selected)
{
    if (selected) {
        MochiOLED_FillRoundRect(0, y - 2, 128, 11, 2, 1);
    }
    MochiOLED_DrawString(6, y, text, selected ? 0U : 1U, 1);
}

static void draw_center(int y, const char *text)
{
    int x = (128 - (int)strlen(text) * 6) / 2;
    MochiOLED_DrawString((x < 0) ? 0 : x, y, text, 1, 1);
}

void MochiMenu_Render(I2C_HandleTypeDef *hi2c)
{
    if (s_page == PAGE_CLOSED || !s_dirty) {
        return;
    }
    s_dirty = 0;
    MochiOLED_Clear();

    char buf[24];
    if (s_page == PAGE_MAIN) {
        const char *items[ITEM_COUNT] = {
            s_focus_on ? "HENTIKAN FOKUS" : "FOKUS 25 MENIT",
            "ATUR JAM", "TAMBAH JADWAL", "HAPUS JADWAL", "KELUAR"
        };
        draw_title("MENU MOCHI");
        for (uint8_t i = 0; i < ITEM_COUNT; i++) {
            draw_row(13 + (int)i * 10, items[i], (i == s_main_sel) ? 1U : 0U);
        }
    } else if (s_page == PAGE_HOUR || s_page == PAGE_MINUTE) {
        uint8_t on_hour = (s_page == PAGE_HOUR) ? 1U : 0U;
        snprintf(buf, sizeof(buf), "%s: %s",
                 (s_task == MENU_ACT_SET_TIME) ? "ATUR JAM" : "JADWAL",
                 on_hour ? "PILIH JAM" : "PILIH MENIT");
        draw_title(buf);
        snprintf(buf, sizeof(buf), "%02u:%02u", (unsigned)s_hour, (unsigned)s_minute);
        MochiOLED_DrawString(20, 18, buf, 1, 3);
        MochiOLED_FillRoundRect(on_hour ? 20 : 74, 42, 33, 3, 0, 1);
        draw_center(54, "TEKAN KENOP: LANJUT");
    } else if (s_page == PAGE_LABEL) {
        draw_title("JADWAL: KEGIATAN");
        for (uint8_t i = 0; i < 4U; i++) {
            draw_row(15 + (int)i * 12, s_labels[i], (i == s_label_sel) ? 1U : 0U);
        }
    } else {
        if (s_task == MENU_ACT_ADD_SCHEDULE) {
            draw_title("SIMPAN JADWAL?");
            snprintf(buf, sizeof(buf), "%02u:%02u %s", (unsigned)s_hour, (unsigned)s_minute, s_labels[s_label_sel]);
            draw_center(20, buf);
        } else {
            draw_title("HAPUS JADWAL?");
            draw_center(20, "SEMUA AKAN HILANG");
        }
        draw_row(38, "TIDAK", s_yes ? 0U : 1U);
        draw_row(51, "YA", s_yes ? 1U : 0U);
    }
    MochiOLED_Update(hi2c);
}
