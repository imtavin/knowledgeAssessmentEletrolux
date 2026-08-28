#include "button_fsm.h"

#include <inttypes.h>

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Adaptador ESP-IDF: GPIO e scheduler ficam separados da regra da FSM. */
static const char *TAG = "question_2";
static const gpio_num_t BUTTON_GPIO = (gpio_num_t)CONFIG_Q2_BUTTON_GPIO;

static uint32_t monotonic_ms(void)
{
    /* A FSM usa 32 bits e trata naturalmente o wraparound desse contador. */
    return (uint32_t)((uint64_t)esp_timer_get_time() / 1000ULL);
}

static bool button_is_pressed(void)
{
    /* A camada de hardware converte o nível elétrico em estado lógico. */
    const bool high_level = gpio_get_level(BUTTON_GPIO) != 0;
#if CONFIG_Q2_BUTTON_ACTIVE_LOW
    return !high_level;
#else
    return high_level;
#endif
}

static esp_err_t configure_button_gpio(void)
{
    /* Polling periódico dispensa interrupção e simplifica o debounce. */
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << (uint32_t)BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
#if CONFIG_Q2_BUTTON_PULL_UP
        .pull_up_en = GPIO_PULLUP_ENABLE,
#else
        .pull_up_en = GPIO_PULLUP_DISABLE,
#endif
#if CONFIG_Q2_BUTTON_PULL_DOWN
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
#else
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
#endif
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&config);
}

static void button_task(void *context)
{
    (void)context;
    button_fsm_t fsm;
    const button_fsm_config_t config = {
        .debounce_ms = (uint32_t)CONFIG_Q2_DEBOUNCE_MS,
        .protected_ms = (uint32_t)CONFIG_Q2_PROTECTED_MS,
    };
    const TickType_t configured_ticks = pdMS_TO_TICKS(CONFIG_Q2_SAMPLE_MS);
    const TickType_t sample_ticks = configured_ticks > 0U ? configured_ticks : 1U;

    if (!button_fsm_init(
            &fsm, config, button_is_pressed(), monotonic_ms())) {
        ESP_LOGE(TAG, "Configuracao invalida da maquina de estados");
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "Estado inicial: %s", button_state_string(button_fsm_state(&fsm)));

    for (;;) {
        const button_fsm_event_t event = button_fsm_update(
            &fsm, button_is_pressed(), monotonic_ms());

        if (event.state_changed) {
            ESP_LOGI(TAG, "Estado: %s -> %s",
                     button_state_string(event.previous_state),
                     button_state_string(event.current_state));
        }
        if (event.press_completed) {
            ESP_LOGI(TAG, "Botao pressionado por %" PRIu32 " ms",
                     event.press_duration_ms);
        }
        /* Libera a CPU até a próxima amostra; não há espera ocupada. */
        vTaskDelay(sample_ticks);
    }
}

void app_main(void)
{
    ESP_ERROR_CHECK(configure_button_gpio());

    /* app_main inicia a task e devolve o controle ao scheduler do FreeRTOS. */
    const BaseType_t created = xTaskCreate(
        button_task, "button_fsm", 3072U, NULL, 5U, NULL);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
