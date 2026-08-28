#include "power_ramp.h"

#include <stdint.h>
#include <stdio.h>

static int failures;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Falha linha %d: %s\n", __LINE__, #condition); \
        ++failures; \
    } \
} while (0)

static void test_non_blocking_rise_and_fall(void)
{
    power_ramp_t ramp;
    const power_ramp_config_t config = {
        .update_period_ms = 100U,
        .rise_step_permille = 100U,
        .fall_step_permille = 50U,
    };

    CHECK(power_ramp_init(&ramp, config, 0U, 0U));
    CHECK(power_ramp_set_target(&ramp, 500U));
    CHECK(power_ramp_update(&ramp, 99U) == 0U);
    CHECK(power_ramp_update(&ramp, 100U) == 100U);
    CHECK(power_ramp_update(&ramp, 350U) == 300U);
    CHECK(power_ramp_update(&ramp, 500U) == 500U);

    CHECK(power_ramp_set_target(&ramp, 350U));
    CHECK(power_ramp_update(&ramp, 600U) == 450U);
    CHECK(power_ramp_update(&ramp, 800U) == 350U);
}

static void test_delayed_call_and_clamping(void)
{
    power_ramp_t ramp;
    const power_ramp_config_t config = {
        .update_period_ms = 10U,
        .rise_step_permille = 90U,
        .fall_step_permille = 100U,
    };

    CHECK(power_ramp_init(&ramp, config, 0U, 0U));
    CHECK(power_ramp_set_target(&ramp, 1000U));
    CHECK(power_ramp_update(&ramp, 1000U) == 1000U);
    CHECK(!power_ramp_set_target(&ramp, 1001U));
}

static void test_validation_and_wraparound(void)
{
    power_ramp_t ramp;
    const power_ramp_config_t valid = {10U, 10U, 10U};
    const power_ramp_config_t invalid = {0U, 10U, 10U};

    CHECK(!power_ramp_init(NULL, valid, 0U, 0U));
    CHECK(!power_ramp_init(&ramp, invalid, 0U, 0U));
    CHECK(!power_ramp_init(&ramp, valid, 1001U, 0U));
    CHECK(power_ramp_init(&ramp, valid, 0U, UINT32_MAX - 5U));
    CHECK(power_ramp_set_target(&ramp, 100U));
    CHECK(power_ramp_update(&ramp, 14U) == 20U);
}

int main(void)
{
    test_non_blocking_rise_and_fall();
    test_delayed_call_and_clamping();
    test_validation_and_wraparound();
    printf("Questao 3: %s\n", failures == 0 ? "testes aprovados" : "falhas");
    return failures == 0 ? 0 : 1;
}
