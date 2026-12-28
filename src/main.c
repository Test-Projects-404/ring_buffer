#include "filters.h"
#include "ring_buffer.h"
#include "sensor_hub.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#define SENSOR_CHANNEL_COUNT 8U

typedef union {
  struct {
    uint16_t ch1;
    uint16_t ch2;
    uint16_t ch3;
    uint16_t ch4;
    uint16_t ch5;
    uint16_t ch6;
    uint16_t ch7;
    uint16_t ch8;
  };
  uint16_t ch[SENSOR_CHANNEL_COUNT];
} data_t;

static void test_sma_temperature(void) {
  uint16_t storage[4];
  sma_filter_t sma;
  assert(sma_filter_init(&sma, storage, 4U, SMA_TYPE_U16));
  filter_t f = sma_filter_make(&sma);

  /* Прогрев окна (window = 4, степень двойки):
   * 100 -> 100
   * 104 -> (100+104)/2 = 102
   * 102 -> (100+104+102)/3 = 102
   * 106 -> (100+104+102+106)/4 = 103
   * 108 -> (104+102+106+108)/4 = 105 (установившийся режим, сдвиг >> 2)
   */
  const int32_t samples[] = {100, 104, 102, 106, 108, 100};
  const int32_t expected[] = {100, 102, 102, 103, 105, 104};

  printf("[TEST 1] SMA (window=4, u16):\n");
  for (size_t i = 0U; i < sizeof(samples) / sizeof(samples[0]); i++) {
    int32_t out = filter_apply(&f, samples[i]);
    printf("  step %zu: in=%4d -> out=%4d (expected=%4d)\n", i, samples[i], out,
           expected[i]);
    assert(out == expected[i]);
  }

  filter_reset(&f);
  assert(filter_apply(&f, 200) == 200);
}

static void test_adaptive_ema_confirm_1(void) {
  adaptive_ema_filter_t ema;
  assert(adaptive_ema_init(&ema, 2U, 20,
                           1U)); /* alpha = 1/4, threshold = 20, confirm = 1 */
  filter_t f = adaptive_ema_make(&ema);

  printf("[TEST 2] Adaptive EMA (shift=2, threshold=20, confirm_count=1):\n");

  /* Первый сэмпл инициализирует фильтр */
  assert(filter_apply(&f, 1000) == 1000);

  /* Небольшой шум (<= 20) сглаживается */
  int32_t y1 = filter_apply(&f, 1008);
  int32_t y2 = filter_apply(&f, 1004);
  printf("  noise: 1008 -> %d, 1004 -> %d\n", y1, y2);
  assert((y1 > 1000) && (y1 < 1008));
  assert((y2 >= 1000) && (y2 <= 1008));

  /* Резкий скачок (> 20) с confirm_count = 1 сбрасывает фильтр мгновенно */
  int32_t y_jump = filter_apply(&f, 2500);
  printf("  jump : 2500 -> %d (expected=2500)\n", y_jump);
  assert(y_jump == 2500);
}

static void test_adaptive_ema_confirm_multi(void) {
  adaptive_ema_filter_t ema;
  assert(adaptive_ema_init(&ema, 2U, 30,
                           3U)); /* alpha = 1/4, threshold = 30, confirm = 3 */
  filter_t f = adaptive_ema_make(&ema);

  printf("[TEST 3] Adaptive EMA (shift=2, threshold=30, confirm_count=3):\n");
  assert(filter_apply(&f, 1000) == 1000);

  /* Одиночный импульс-помеха игнорируется и не сбрасывает фильтр */
  int32_t y_glitch = filter_apply(&f, 3000);
  printf("  single glitch 3000 -> %d (expected=1000)\n", y_glitch);
  assert(y_glitch == 1000);

  /* Возврат в норму сбрасывает счётчик выбросов */
  int32_t y_norm = filter_apply(&f, 1004);
  printf("  back to norm  1004 -> %d\n", y_norm);
  assert((y_norm >= 1000) && (y_norm <= 1004));

  /* Реальный скачок: 2 отсчёта удерживается прошлое значение, на 3-м — сброс */
  int32_t s1 = filter_apply(&f, 2000);
  int32_t s2 = filter_apply(&f, 2010);
  int32_t s3 = filter_apply(&f, 2020);
  printf("  real step: 2000->%d, 2010->%d, 2020->%d (expected=2020)\n", s1, s2,
         s3);
  assert(s1 == y_norm);
  assert(s2 == y_norm);
  assert(s3 == 2020);
}

static void test_sensor_hub_and_null_channel(void) {
  uint16_t sma_buf[4];
  sma_filter_t sma;
  adaptive_ema_filter_t ema;

  assert(sma_filter_init(&sma, sma_buf, 4U, SMA_TYPE_U16));
  assert(adaptive_ema_init(&ema, 2U, 50, 1U));

  filter_t hub_filters[SENSOR_CHANNEL_COUNT];
  sensor_hub_t hub;
  assert(sensor_hub_init(&hub, hub_filters, SENSOR_CHANNEL_COUNT, true));

  filter_t f_sma = sma_filter_make(&sma);
  filter_t f_ema = adaptive_ema_make(&ema);

  /* ch1 (idx 0): SMA, ch2 (idx 1): Adaptive EMA, ch3..ch8: NULL (pass-through)
   */
  assert(sensor_hub_set_filter(&hub, 0U, &f_sma));
  assert(sensor_hub_set_filter(&hub, 1U, &f_ema));
  assert(sensor_hub_set_filter(&hub, 2U, NULL));

  data_t raw = {0};
  data_t out = {0};

  raw.ch1 = 1000U;
  raw.ch2 = 2000U;
  raw.ch3 = 3456U;
  raw.ch8 = 4095U;

  assert(sensor_hub_process_u16(&hub, raw.ch, out.ch));
  assert(out.ch1 == 1000U);
  assert(out.ch2 == 2000U);
  assert(out.ch3 == 3456U);
  assert(out.ch8 == 4095U);

  raw.ch1 = 1040U;
  raw.ch2 = 2012U;
  raw.ch3 = 1234U;
  assert(sensor_hub_process_u16(&hub, raw.ch, out.ch));
  assert(out.ch1 == 1020U);
  assert((out.ch2 > 2000U) && (out.ch2 < 2012U));
  assert(out.ch3 == 1234U); /* pass-through */

  printf("[TEST 4] Sensor hub (data_t union + NULL pass-through): OK\n");
}

static void test_negative_i16(void) {
  int16_t sma_buf[4];
  sma_filter_t sma;
  adaptive_ema_filter_t ema;

  assert(sma_filter_init(&sma, sma_buf, 4U, SMA_TYPE_I16));
  assert(adaptive_ema_init(&ema, 2U, 20, 2U));

  filter_t hub_filters[3];
  sensor_hub_t hub;
  assert(sensor_hub_init(&hub, hub_filters, 3U, true));

  filter_t f_sma = sma_filter_make(&sma);
  filter_t f_ema = adaptive_ema_make(&ema);
  assert(sensor_hub_set_filter(&hub, 0U, &f_sma));
  assert(sensor_hub_set_filter(&hub, 1U, &f_ema));
  /* канал 2 оставляем NULL */

  const int16_t seq[][3] = {
      {-200, -100, -55}, //
      {-220, -108, -60}, //
      {-240, -104, -65}, //
      {-260, -112, -70}, //
      {-280, -300, -75}, /* 1-й выброс для EMA */
      {-300, -320, -80}, /* 2-й выброс -> сброс EMA на -320 */
  };

  int16_t out[3] = {0, 0, 0};

  printf("[TEST 5] Signed int16_t (negative temperatures):\n");
  for (size_t i = 0U; i < sizeof(seq) / sizeof(seq[0]); i++) {
    assert(sensor_hub_process_i16(&hub, seq[i], out));
    printf("  step %zu: SMA=%d, EMA=%d, RAW=%d\n", i, out[0], out[1], out[2]);
    assert(out[2] == seq[i][2]);
  }

  /* На шаге 5 окно SMA: {-240, -260, -280, -300} -> среднее -270 */
  assert(out[0] == -270);
  /* На шаге 5 EMA подтвердил скачок (confirm_count=2) -> -320 */
  assert(out[1] == -320);
}

/* ==========================================================================
 * Эмуляция АЦП (8 каналов, 12 бит: 0..4095) и пример использования в реальном коде
 * ========================================================================== */

static void adc_emulate_read(data_t *out, uint32_t tick) {
    /* Детерминированный "шум" для наглядности и воспроизводимости */
    static const int16_t noise[10] = { 4, -6, 8, -4, 5, -7, 3, -5, 6, -3 };
    int16_t n = noise[tick % 10U];

    /* ch1: стабильный сигнал (например, датчик температуры) + шум */
    out->ch1 = (uint16_t)(1000 + n * 2);

    /* ch2: сигнал АЦП + шум, на шаге 5 — резкий скачок с 2000 до 3200 */
    out->ch2 = (uint16_t)(((tick < 5U) ? 2000 : 3200) + n);

    /* ch3: на шаге 3 — одиночный выброс (помеха), с шага 6 — реальный скачок */
    if (tick == 3U) {
        out->ch3 = 3900U;
    } else if (tick >= 6U) {
        out->ch3 = (uint16_t)(2800 + n);
    } else {
        out->ch3 = (uint16_t)(1500 + n);
    }

    /* ch4: без фильтра (сырой канал) */
    out->ch4 = (uint16_t)(500 + (int16_t)(tick * 25U) + n);

    /* ch5: шумный канал под SMA(8) */
    out->ch5 = (uint16_t)(2500 + n * 4);

    /* ch6: канал с плавным изменением и ступенькой на шаге 7 */
    out->ch6 = (uint16_t)(((tick < 7U) ? 1200 : 1800) + n);

    /* ch7: плавно растущий сигнал под SMA(4) */
    out->ch7 = (uint16_t)(800 + (int16_t)(tick * 40U));

    /* ch8: без фильтра (например, опорное напряжение Vref) */
    out->ch8 = (uint16_t)(4090 + (n / 2));
}

static void demo_adc_10_ticks(void) {
    /* 1. Статическое выделение памяти (как на Cortex-M0, без malloc) */
    static uint16_t ch1_buf[4];
    static uint16_t ch5_buf[8];
    static uint16_t ch7_buf[4];

    static sma_filter_t          f_ch1_ctx;
    static adaptive_ema_filter_t f_ch2_ctx;
    static adaptive_ema_filter_t f_ch3_ctx;
    static sma_filter_t          f_ch5_ctx;
    static adaptive_ema_filter_t f_ch6_ctx;
    static sma_filter_t          f_ch7_ctx;

    static filter_t     hub_filters[SENSOR_CHANNEL_COUNT];
    static sensor_hub_t hub;

    /* 2. Инициализация фильтров и привязка к каналам хаба */
    assert(sma_filter_init(&f_ch1_ctx, ch1_buf, 4U, SMA_TYPE_U16));
    assert(adaptive_ema_init(&f_ch2_ctx, 2U, 30, 1U)); /* alpha=1/4, порог=30, мгновенный сброс */
    assert(adaptive_ema_init(&f_ch3_ctx, 2U, 40, 3U)); /* alpha=1/4, порог=40, подтверждение 3 тика */
    assert(sma_filter_init(&f_ch5_ctx, ch5_buf, 8U, SMA_TYPE_U16));
    assert(adaptive_ema_init(&f_ch6_ctx, 3U, 40, 2U)); /* alpha=1/8, порог=40, подтверждение 2 тика */
    assert(sma_filter_init(&f_ch7_ctx, ch7_buf, 4U, SMA_TYPE_U16));

    assert(sensor_hub_init(&hub, hub_filters, SENSOR_CHANNEL_COUNT, true));

    filter_t f1 = sma_filter_make(&f_ch1_ctx);
    filter_t f2 = adaptive_ema_make(&f_ch2_ctx);
    filter_t f3 = adaptive_ema_make(&f_ch3_ctx);
    filter_t f5 = sma_filter_make(&f_ch5_ctx);
    filter_t f6 = adaptive_ema_make(&f_ch6_ctx);
    filter_t f7 = sma_filter_make(&f_ch7_ctx);

    assert(sensor_hub_set_filter(&hub, 0U, &f1));   /* ch1: SMA(4) */
    assert(sensor_hub_set_filter(&hub, 1U, &f2));   /* ch2: EMA(confirm=1) */
    assert(sensor_hub_set_filter(&hub, 2U, &f3));   /* ch3: EMA(confirm=3) */
    assert(sensor_hub_set_filter(&hub, 3U, NULL));  /* ch4: без фильтра */
    assert(sensor_hub_set_filter(&hub, 4U, &f5));   /* ch5: SMA(8) */
    assert(sensor_hub_set_filter(&hub, 5U, &f6));   /* ch6: EMA(confirm=2) */
    assert(sensor_hub_set_filter(&hub, 6U, &f7));   /* ch7: SMA(4) */
    assert(sensor_hub_set_filter(&hub, 7U, NULL));  /* ch8: без фильтра */

    printf("\n=== DEMO: ADC Emulation (10 ticks x 8 channels) ===\n");
    printf("Channels:\n");
    printf("  ch1: SMA(4)           | ch2: EMA(shift=2,thr=30,c=1)\n");
    printf("  ch3: EMA(shift=2,thr=40,c=3) | ch4: NULL (raw)\n");
    printf("  ch5: SMA(8)           | ch6: EMA(shift=3,thr=40,c=2)\n");
    printf("  ch7: SMA(4)           | ch8: NULL (raw)\n\n");

    /* 3. Основной цикл сбора и фильтрации (10 опросов АЦП) */
    data_t raw = {0};
    data_t filtered = {0};

    for (uint32_t tick = 0U; tick < 10U; tick++) {
        adc_emulate_read(&raw, tick);
        assert(sensor_hub_process_u16(&hub, raw.ch, filtered.ch));

        printf("Tick %u:\n", tick);
        printf("  RAW :");
        for (size_t i = 0U; i < SENSOR_CHANNEL_COUNT; i++) {
            printf(" ch%zu=%4u", i + 1U, raw.ch[i]);
        }
        printf("\n  FILT:");
        for (size_t i = 0U; i < SENSOR_CHANNEL_COUNT; i++) {
            printf(" ch%zu=%4u", i + 1U, filtered.ch[i]);
        }
        printf("\n");
    }
}

int main(void) {
    test_sma_temperature();
    test_adaptive_ema_confirm_1();
    test_adaptive_ema_confirm_multi();
    test_sensor_hub_and_null_channel();
    test_negative_i16();

    printf("\nAll tests passed.\n");

    demo_adc_10_ticks();
    return 0;
}
