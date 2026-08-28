#include "power_ramp.h"

#include <stddef.h>

static uint16_t move_toward(
    uint16_t current,
    uint16_t target,
    uint64_t maximum_change)
{
    /* Satura no alvo para nunca ultrapassá-lo em uma atualização atrasada. */
    if (current < target) {
        const uint16_t distance = (uint16_t)(target - current);
        return maximum_change >= distance
            ? target
            : (uint16_t)(current + (uint16_t)maximum_change);
    }
    if (current > target) {
        const uint16_t distance = (uint16_t)(current - target);
        return maximum_change >= distance
            ? target
            : (uint16_t)(current - (uint16_t)maximum_change);
    }
    return current;
}

bool power_ramp_init(
    power_ramp_t *ramp,
    power_ramp_config_t config,
    uint16_t initial_permille,
    uint32_t now_ms)
{
    if ((ramp == NULL) ||
        (config.update_period_ms == 0U) ||
        (config.rise_step_permille == 0U) ||
        (config.fall_step_permille == 0U) ||
        (initial_permille > POWER_RAMP_FULL_SCALE_PERMILLE)) {
        return false;
    }

    *ramp = (power_ramp_t){0};
    ramp->config = config;
    /* Saída e alvo começam iguais para evitar um salto na inicialização. */
    ramp->current_permille = initial_permille;
    ramp->target_permille = initial_permille;
    ramp->last_update_ms = now_ms;
    ramp->initialized = true;
    return true;
}

bool power_ramp_set_target(power_ramp_t *ramp, uint16_t target_permille)
{
    if ((ramp == NULL) || !ramp->initialized ||
        (target_permille > POWER_RAMP_FULL_SCALE_PERMILLE)) {
        return false;
    }
    ramp->target_permille = target_permille;
    return true;
}

uint16_t power_ramp_update(power_ramp_t *ramp, uint32_t now_ms)
{
    if ((ramp == NULL) || !ramp->initialized) {
        return 0U;
    }

    /* Compensa chamadas atrasadas sem repetir loops ou bloquear a task. */
    const uint32_t elapsed_ms = (uint32_t)(now_ms - ramp->last_update_ms);
    const uint32_t steps = elapsed_ms / ramp->config.update_period_ms;
    if (steps == 0U) {
        return ramp->current_permille;
    }

    /* Avança pela grade temporal nominal e preserva o restante do período. */
    ramp->last_update_ms += steps * ramp->config.update_period_ms;
    const uint16_t step_size = ramp->current_permille < ramp->target_permille
        ? ramp->config.rise_step_permille
        : ramp->config.fall_step_permille;
    const uint64_t maximum_change = (uint64_t)steps * step_size;
    ramp->current_permille = move_toward(
        ramp->current_permille, ramp->target_permille, maximum_change);
    return ramp->current_permille;
}
