#include "power_ramp.h"

#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define PWM_MODE LEDC_LOW_SPEED_MODE
#define PWM_TIMER LEDC_TIMER_0
#define PWM_CHANNEL LEDC_CHANNEL_0
#define PWM_DUTY_RESOLUTION LEDC_TIMER_10_BIT
#define PWM_MAX_DUTY 1023U

/* Adaptador ESP-IDF: a rampa calcula potência e o LEDC aplica o duty. */
static const char *TAG = "question_3";

static uint32_t monotonic_ms(void)
{
    /* A rampa usa 32 bits e trata o wraparound por subtração modular. */
    return (uint32_t)((uint64_t)esp_timer_get_time() / 1000ULL);
}

static uint32_t permille_to_duty(uint16_t permille)
{
    /* Converte permilagem para 10 bits, arredondando para o duty mais próximo. */
    return ((uint32_t)permille * PWM_MAX_DUTY + 500U) /
           POWER_RAMP_FULL_SCALE_PERMILLE;
}

static esp_err_t configure_pwm(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = PWM_MODE,
        /* Dez bits suportam toda a faixa configurável até 40 kHz no ESP32. */
        .duty_resolution = PWM_DUTY_RESOLUTION,
        .timer_num = PWM_TIMER,
        .freq_hz = (uint32_t)CONFIG_Q3_PWM_FREQUENCY_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
        .deconfigure = false,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "Falha no timer LEDC");

    const ledc_channel_config_t channel = {
        .gpio_num = CONFIG_Q3_PWM_GPIO,
        .speed_mode = PWM_MODE,
        .channel = PWM_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = PWM_TIMER,
        .duty = 0U,
        .hpoint = 0U,
        .flags.output_invert = 0U,
    };
    return ledc_channel_config(&channel);
}

static void power_task(void *context)
{
    (void)context;
    power_ramp_t ramp;
    const power_ramp_config_t config = {
        .update_period_ms = (uint32_t)CONFIG_Q3_RAMP_PERIOD_MS,
        .rise_step_permille = (uint16_t)CONFIG_Q3_RISE_STEP_PERMILLE,
        .fall_step_permille = (uint16_t)CONFIG_Q3_FALL_STEP_PERMILLE,
    };
    const uint16_t target = (uint16_t)(CONFIG_Q3_TARGET_PERCENT * 10U);
    const TickType_t configured_ticks = pdMS_TO_TICKS(CONFIG_Q3_RAMP_PERIOD_MS);
    const TickType_t period_ticks = configured_ticks > 0U ? configured_ticks : 1U;
    TickType_t last_wake = xTaskGetTickCount();
    uint16_t last_reported_bucket = UINT16_MAX;

    if (!power_ramp_init(&ramp, config, 0U, monotonic_ms()) ||
        !power_ramp_set_target(&ramp, target)) {
        ESP_LOGE(TAG, "Configuracao invalida da rampa de potencia");
        vTaskDelete(NULL);
        return;
    }

    for (;;) {
        const uint16_t output = power_ramp_update(&ramp, monotonic_ms());
        ESP_ERROR_CHECK(ledc_set_duty_and_update(
            PWM_MODE, PWM_CHANNEL, permille_to_duty(output), 0U));

        const uint16_t percent = (uint16_t)(output / 10U);
        const uint16_t bucket = (uint16_t)(percent / 10U);
        /* Limita logs a cada 10% para não afetar a periodicidade da task. */
        if (bucket != last_reported_bucket) {
            ESP_LOGI(TAG, "Potencia solicitada: %u%%", (unsigned int)percent);
            last_reported_bucket = bucket;
        }
        vTaskDelayUntil(&last_wake, period_ticks);
    }
}

void app_main(void)
{
    ESP_ERROR_CHECK(configure_pwm());

    /* O GPIO deve acionar um driver/MOSFET dimensionado, nunca a carga direta. */
    const BaseType_t created = xTaskCreate(
        power_task, "power_ramp", 3072U, NULL, 5U, NULL);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
