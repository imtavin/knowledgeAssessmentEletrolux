#include "array_analysis.h"

#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Falha linha %d: %s\n", __LINE__, #condition); \
        ++failures; \
    } \
} while (0)

static void test_complete_analysis(void)
{
    const int values[] = {-5, 2, 8, 3, 0};
    const int expected[] = {2, 8, 0};
    array_analysis_t result;

    array_analysis_init(&result);
    CHECK(array_analyze(values, 5U, &result) == ARRAY_ANALYSIS_OK);
    CHECK(fabs(result.average - 1.6) < 0.000001);
    CHECK(result.minimum == -5);
    CHECK(result.maximum == 8);
    CHECK(result.even_count == 3U);
    for (size_t index = 0U; index < result.even_count; ++index) {
        CHECK(result.even_values[index] == expected[index]);
    }
    array_analysis_destroy(&result);
}

static void test_edges_and_errors(void)
{
    const int odd_values[] = {-3, 1, 7};
    const int values_with_negative_even[] = {-6, 3};
    array_analysis_t result;

    array_analysis_init(&result);
    CHECK(array_analyze(odd_values, 3U, &result) == ARRAY_ANALYSIS_OK);
    CHECK(result.even_count == 0U);
    CHECK(result.even_values == NULL);

    /* O mesmo resultado pode ser reutilizado sem vazar a alocação anterior. */
    CHECK(array_analyze(values_with_negative_even, 2U, &result) ==
          ARRAY_ANALYSIS_OK);
    CHECK(result.even_count == 1U);
    CHECK(result.even_values[0] == -6);
    int *const owned_buffer = result.even_values;

    /* Uma chamada inválida deve preservar o último resultado válido. */
    CHECK(array_analyze(odd_values, 0U, &result) == ARRAY_ANALYSIS_EMPTY_INPUT);
    CHECK(result.even_values == owned_buffer);
    CHECK(result.even_count == 1U);
    CHECK(array_analyze(NULL, 3U, &result) == ARRAY_ANALYSIS_INVALID_ARGUMENT);
    CHECK(array_analyze(odd_values, 3U, NULL) == ARRAY_ANALYSIS_INVALID_ARGUMENT);
    array_analysis_destroy(&result);
}

int main(void)
{
    test_complete_analysis();
    test_edges_and_errors();
    printf("Questao 1: %s\n", failures == 0 ? "testes aprovados" : "falhas");
    return failures == 0 ? 0 : 1;
}
