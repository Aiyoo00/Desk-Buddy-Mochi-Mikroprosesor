#include "mochi_input.h"

#define COUNTS_PER_DETENT   4      /* 1 klik putaran KY-040 = 4 hitungan TIM1 */
#define ENC_SETTLE_MS       120U   /* sisa hitungan dirapikan setelah kenop diam */
#define DEBOUNCE_MS         15U    /* level harus stabil 15 ms baru dianggap sah */

typedef struct {
    uint8_t  stable;   /* 1 = sedang ditekan */
    uint8_t  cnt;
    uint16_t held_ms;
    uint8_t  hold_sent;
} Debounce_t;

static TIM_HandleTypeDef s_htim1;
static volatile uint8_t s_ready = 0;

static Debounce_t s_sw;
static Debounce_t s_btn;
static volatile uint8_t s_ev_click = 0;
static volatile uint8_t s_ev_tap = 0;
static volatile uint8_t s_ev_hold = 0;

static int16_t  s_enc_ref = 0;
static int16_t  s_enc_prev = 0;
static uint32_t s_enc_move_ms = 0;

void MochiInput_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    TIM_Encoder_InitTypeDef enc = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_TIM1_CLK_ENABLE();

    /* CLK dan DT ke TIM1 */
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF1_TIM1;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* SW kenop: aktif LOW */
    gpio.Pin = GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    gpio.Alternate = 0;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* Tombol: aktif HIGH */
    gpio.Pin = GPIO_PIN_5;
    gpio.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOB, &gpio);

    s_htim1.Instance = TIM1;
    s_htim1.Init.Prescaler = 0;
    s_htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
    s_htim1.Init.Period = 65535;
    s_htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV4;
    s_htim1.Init.RepetitionCounter = 0;
    s_htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    enc.EncoderMode = TIM_ENCODERMODE_TI12;
    enc.IC1Polarity = TIM_ICPOLARITY_RISING;
    enc.IC1Selection = TIM_ICSELECTION_DIRECTTI;
    enc.IC1Prescaler = TIM_ICPSC_DIV1;
    enc.IC1Filter = 15;
    enc.IC2Polarity = TIM_ICPOLARITY_RISING;
    enc.IC2Selection = TIM_ICSELECTION_DIRECTTI;
    enc.IC2Prescaler = TIM_ICPSC_DIV1;
    enc.IC2Filter = 15;
    if (HAL_TIM_Encoder_Init(&s_htim1, &enc) != HAL_OK) {
        return; /* Mochi tetap berjalan tanpa input fisik */
    }
    __HAL_TIM_SET_COUNTER(&s_htim1, 0);
    HAL_TIM_Encoder_Start(&s_htim1, TIM_CHANNEL_ALL);

    s_ready = 1;
}

/* Mengembalikan 1 saat baru ditekan, 2 saat baru dilepas, 0 kalau tidak berubah */
static uint8_t debounce(Debounce_t *b, uint8_t pressed)
{
    uint8_t edge = 0;
    if (pressed != b->stable) {
        if (++b->cnt >= DEBOUNCE_MS) {
            b->cnt = 0;
            b->stable = pressed;
            edge = pressed ? 1U : 2U;
        }
    } else {
        b->cnt = 0;
    }
    return edge;
}

void MochiInput_Tick1ms(void)
{
    if (!s_ready) {
        return;
    }

    if (debounce(&s_sw, HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_10) == GPIO_PIN_RESET) == 1U) {
        s_ev_click = 1;
    }

    uint8_t edge = debounce(&s_btn, HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_SET);
    if (edge == 1U) {
        s_btn.held_ms = 0;
        s_btn.hold_sent = 0;
    } else if (edge == 2U) {
        if (!s_btn.hold_sent) {
            s_ev_tap = 1;
        }
    } else if (s_btn.stable && !s_btn.hold_sent) {
        if (++s_btn.held_ms >= MOCHI_BTN_HOLD_MS) {
            s_btn.hold_sent = 1;
            s_ev_hold = 1;
        }
    }
}

static int8_t encoder_steps(void)
{
    uint32_t now = HAL_GetTick();
    int16_t cur = (int16_t)__HAL_TIM_GET_COUNTER(&s_htim1);
    if (cur != s_enc_prev) {
        s_enc_prev = cur;
        s_enc_move_ms = now;
    }

    int16_t diff = (int16_t)(cur - s_enc_ref); /* aman saat pencacah 16-bit berputar */
    int16_t steps = (int16_t)(diff / COUNTS_PER_DETENT);
    s_enc_ref = (int16_t)(s_enc_ref + steps * COUNTS_PER_DETENT);

    /* Kenop sudah diam tapi ada sisa hitungan: bulatkan supaya titik acuan tidak bergeser */
    int16_t rest = (int16_t)(cur - s_enc_ref);
    if (rest != 0 && (now - s_enc_move_ms) >= ENC_SETTLE_MS) {
        if (rest >= COUNTS_PER_DETENT / 2) {
            steps++;
        } else if (rest <= -(COUNTS_PER_DETENT / 2)) {
            steps--;
        }
        s_enc_ref = cur;
    }

    steps = (int16_t)(steps * MOCHI_ENC_DIR);
    if (steps > 20) steps = 20;
    if (steps < -20) steps = -20;
    return (int8_t)steps;
}

uint8_t MochiInput_Read(MochiInput_t *in)
{
    in->step = 0;
    in->enc_click = 0;
    in->btn_tap = 0;
    in->btn_hold = 0;
    if (!s_ready) {
        return 0;
    }

    in->step = encoder_steps();
    if (s_ev_click) { s_ev_click = 0; in->enc_click = 1; }
    if (s_ev_tap)   { s_ev_tap = 0;   in->btn_tap = 1; }
    if (s_ev_hold)  { s_ev_hold = 0;  in->btn_hold = 1; }

    return (in->step != 0 || in->enc_click || in->btn_tap || in->btn_hold) ? 1U : 0U;
}
