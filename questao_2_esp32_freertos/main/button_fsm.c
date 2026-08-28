#include "button_fsm.h"

#include <stddef.h>

static bool elapsed(uint32_t now_ms, uint32_t since_ms, uint32_t duration_ms)
{
    /* A subtração sem sinal continua válida após o wraparound do contador. */
    return (uint32_t)(now_ms - since_ms) >= duration_ms;
}

static button_fsm_event_t empty_event(const button_fsm_t *fsm)
{
    /* Sem transição, estado anterior e atual permanecem iguais. */
    button_fsm_event_t event = {0};
    if (fsm != NULL) {
        event.previous_state = fsm->state;
        event.current_state = fsm->state;
    }
    return event;
}

static void transition(
    button_fsm_t *fsm,
    button_fsm_event_t *event,
    button_state_t next_state)
{
    if (fsm->state != next_state) {
        event->state_changed = true;
        event->previous_state = fsm->state;
        event->current_state = next_state;
        fsm->state = next_state;
    }
}

button_fsm_config_t button_fsm_default_config(void)
{
    return (button_fsm_config_t){.debounce_ms = 20U, .protected_ms = 10000U};
}

bool button_fsm_init(
    button_fsm_t *fsm,
    button_fsm_config_t config,
    bool initial_pressed,
    uint32_t now_ms)
{
    if ((fsm == NULL) || (config.protected_ms == 0U)) {
        return false;
    }

    *fsm = (button_fsm_t){0};
    fsm->config = config;
    fsm->state = initial_pressed ? BUTTON_STATE_ON : BUTTON_STATE_OFF;
    fsm->stable_pressed = initial_pressed;
    fsm->candidate_pressed = initial_pressed;
    fsm->candidate_since_ms = now_ms;
    fsm->pressed_since_ms = now_ms;
    fsm->protected_since_ms = now_ms;
    fsm->initialized = true;
    return true;
}

button_fsm_event_t button_fsm_update(
    button_fsm_t *fsm,
    bool raw_pressed,
    uint32_t now_ms)
{
    button_fsm_event_t event = empty_event(fsm);

    if ((fsm == NULL) || !fsm->initialized) {
        return event;
    }

    /* Reinicia o debounce sempre que o nível bruto oscila. */
    if (raw_pressed != fsm->candidate_pressed) {
        fsm->candidate_pressed = raw_pressed;
        fsm->candidate_since_ms = now_ms;
    }

    if ((fsm->candidate_pressed != fsm->stable_pressed) &&
        elapsed(now_ms, fsm->candidate_since_ms, fsm->config.debounce_ms)) {
        /* Somente um nível estável pode gerar eventos para a FSM. */
        fsm->stable_pressed = fsm->candidate_pressed;

        if ((fsm->state == BUTTON_STATE_OFF) && fsm->stable_pressed) {
            fsm->pressed_since_ms = now_ms;
            transition(fsm, &event, BUTTON_STATE_ON);
        } else if ((fsm->state == BUTTON_STATE_ON) && !fsm->stable_pressed) {
            /* A duração usa as duas bordas já confirmadas pelo debounce. */
            fsm->last_press_duration_ms = (uint32_t)(now_ms - fsm->pressed_since_ms);
            fsm->protected_since_ms = now_ms;
            event.press_completed = true;
            event.press_duration_ms = fsm->last_press_duration_ms;
            transition(fsm, &event, BUTTON_STATE_PROTECTED);
        }
    }

    if ((fsm->state == BUTTON_STATE_PROTECTED) &&
        elapsed(now_ms, fsm->protected_since_ms, fsm->config.protected_ms)) {
        /* O tempo de proteção não é interrompido por novas pressões. */
        transition(fsm, &event, BUTTON_STATE_OFF);

        /* Uma pressão mantida durante a proteção precisa de novo debounce. */
        fsm->stable_pressed = false;
        fsm->candidate_pressed = raw_pressed;
        fsm->candidate_since_ms = now_ms;
    }

    return event;
}

button_state_t button_fsm_state(const button_fsm_t *fsm)
{
    return ((fsm != NULL) && fsm->initialized) ? fsm->state : BUTTON_STATE_OFF;
}

uint32_t button_fsm_last_press_duration_ms(const button_fsm_t *fsm)
{
    return ((fsm != NULL) && fsm->initialized) ? fsm->last_press_duration_ms : 0U;
}

const char *button_state_string(button_state_t state)
{
    switch (state) {
    case BUTTON_STATE_OFF: return "OFF";
    case BUTTON_STATE_ON: return "ON";
    case BUTTON_STATE_PROTECTED: return "PROTECTED";
    default: return "UNKNOWN";
    }
}
