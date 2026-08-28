#ifndef BUTTON_FSM_H
#define BUTTON_FSM_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BUTTON_STATE_OFF = 0,   /* Entrada pronta para uma nova pressão. */
    BUTTON_STATE_ON,        /* Pressão confirmada e sendo cronometrada. */
    BUTTON_STATE_PROTECTED  /* Bloqueio temporário após a liberação. */
} button_state_t;

/* Todos os tempos são expressos em milissegundos. */
typedef struct {
    uint32_t debounce_ms;
    uint32_t protected_ms;
} button_fsm_config_t;

/* Eventos permitem que a aplicação reaja sem consultar campos internos. */
typedef struct {
    bool state_changed;
    button_state_t previous_state;
    button_state_t current_state;
    bool press_completed;
    uint32_t press_duration_ms;
} button_fsm_event_t;

/* Contexto persistente da FSM; uma instância deve existir por botão. */
typedef struct {
    button_fsm_config_t config;
    button_state_t state;
    bool stable_pressed;
    bool candidate_pressed;
    bool initialized;
    uint32_t candidate_since_ms;
    uint32_t pressed_since_ms;
    uint32_t protected_since_ms;
    uint32_t last_press_duration_ms;
} button_fsm_t;

button_fsm_config_t button_fsm_default_config(void);

/* O nível inicial evita publicar uma transição falsa durante o boot. */
bool button_fsm_init(
    button_fsm_t *fsm,
    button_fsm_config_t config,
    bool initial_pressed,
    uint32_t now_ms);

/*
 * Atualização não bloqueante. raw_pressed é um estado lógico: true significa
 * pressionado, independentemente de o circuito ser ativo alto ou baixo.
 */
button_fsm_event_t button_fsm_update(
    button_fsm_t *fsm,
    bool raw_pressed,
    uint32_t now_ms);

button_state_t button_fsm_state(const button_fsm_t *fsm);
uint32_t button_fsm_last_press_duration_ms(const button_fsm_t *fsm);
const char *button_state_string(button_state_t state);

#endif
