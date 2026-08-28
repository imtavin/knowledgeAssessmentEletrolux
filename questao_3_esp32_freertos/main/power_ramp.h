#ifndef POWER_RAMP_H
#define POWER_RAMP_H

#include <stdbool.h>
#include <stdint.h>

#define POWER_RAMP_FULL_SCALE_PERMILLE 1000U

/* Velocidades em permilagem por período: 10 equivale a 1%. */
typedef struct {
    uint32_t update_period_ms;      /* Intervalo nominal entre atualizações. */
    uint16_t rise_step_permille;    /* Limite de subida por intervalo. */
    uint16_t fall_step_permille;    /* Limite de descida por intervalo. */
} power_ramp_config_t;

/* Estado persistente da rampa; não utiliza heap. */
typedef struct {
    power_ramp_config_t config;
    uint16_t current_permille;
    uint16_t target_permille;
    uint32_t last_update_ms;
    bool initialized;
} power_ramp_t;

/* Inicializa a rampa no valor informado, entre 0 e 1000. */
bool power_ramp_init(
    power_ramp_t *ramp,
    power_ramp_config_t config,
    uint16_t initial_permille,
    uint32_t now_ms);

/* Altera somente o alvo; a saída continua avançando gradualmente. */
bool power_ramp_set_target(power_ramp_t *ramp, uint16_t target_permille);

/* Retorna o novo valor entre 0 e 1000 sem realizar espera bloqueante. */
uint16_t power_ramp_update(power_ramp_t *ramp, uint32_t now_ms);

#endif
