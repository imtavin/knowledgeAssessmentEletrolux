#include "button_fsm.h"

#include <stdint.h>
#include <stdio.h>

static int failures;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Falha linha %d: %s\n", __LINE__, #condition); \
        ++failures; \
    } \
} while (0)

static void test_debounce_duration_and_protection(void)
{
    button_fsm_t fsm;
    const button_fsm_config_t config = {.debounce_ms = 20U, .protected_ms = 10000U};

    CHECK(button_fsm_init(&fsm, config, false, 0U));
    (void)button_fsm_update(&fsm, true, 100U);
    (void)button_fsm_update(&fsm, false, 105U); /* Bounce. */
    (void)button_fsm_update(&fsm, true, 110U);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_OFF);
    const button_fsm_event_t pressed = button_fsm_update(&fsm, true, 130U);
    CHECK(pressed.state_changed);
    CHECK(pressed.previous_state == BUTTON_STATE_OFF);
    CHECK(pressed.current_state == BUTTON_STATE_ON);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_ON);

    (void)button_fsm_update(&fsm, false, 1130U);
    const button_fsm_event_t released = button_fsm_update(&fsm, false, 1150U);
    CHECK(released.press_completed);
    CHECK(released.press_duration_ms == 1020U);
    CHECK(released.previous_state == BUTTON_STATE_ON);
    CHECK(released.current_state == BUTTON_STATE_PROTECTED);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_PROTECTED);

    (void)button_fsm_update(&fsm, false, 11149U);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_PROTECTED);
    (void)button_fsm_update(&fsm, false, 11150U);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_OFF);
}

static void test_held_press_requires_new_debounce(void)
{
    button_fsm_t fsm;
    const button_fsm_config_t config = {.debounce_ms = 10U, .protected_ms = 100U};

    CHECK(button_fsm_init(&fsm, config, true, 0U));
    (void)button_fsm_update(&fsm, false, 10U);
    (void)button_fsm_update(&fsm, false, 20U);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_PROTECTED);
    (void)button_fsm_update(&fsm, true, 100U);
    (void)button_fsm_update(&fsm, true, 110U);
    (void)button_fsm_update(&fsm, true, 120U);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_OFF);
    (void)button_fsm_update(&fsm, true, 130U);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_ON);
}

static void test_validation_and_wraparound(void)
{
    button_fsm_t fsm;
    const button_fsm_config_t defaults = button_fsm_default_config();
    const button_fsm_config_t invalid = {.debounce_ms = 20U, .protected_ms = 0U};
    const button_fsm_config_t valid = {.debounce_ms = 20U, .protected_ms = 10U};

    CHECK(defaults.debounce_ms == 20U);
    CHECK(defaults.protected_ms == 10000U);
    CHECK(!button_fsm_init(NULL, valid, false, 0U));
    CHECK(!button_fsm_init(&fsm, invalid, false, 0U));
    CHECK(button_fsm_init(&fsm, valid, false, UINT32_MAX - 10U));
    (void)button_fsm_update(&fsm, true, UINT32_MAX - 10U);
    (void)button_fsm_update(&fsm, true, 15U);
    CHECK(button_fsm_state(&fsm) == BUTTON_STATE_ON);
}

int main(void)
{
    test_debounce_duration_and_protection();
    test_held_press_requires_new_debounce();
    test_validation_and_wraparound();
    printf("Questao 2: %s\n", failures == 0 ? "testes aprovados" : "falhas");
    return failures == 0 ? 0 : 1;
}
