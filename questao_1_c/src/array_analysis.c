#include "array_analysis.h"

#include <stdint.h>
#include <stdlib.h>

void array_analysis_init(array_analysis_t *analysis)
{
    if (analysis == NULL) {
        return;
    }

    *analysis = (array_analysis_t){0};
}

void array_analysis_destroy(array_analysis_t *analysis)
{
    if (analysis == NULL) {
        return;
    }

    free(analysis->even_values);
    array_analysis_init(analysis);
}

array_analysis_status_t array_analyze(
    const int *values,
    size_t count,
    array_analysis_t *output)
{
    /* O resultado temporário evita modificar output antes do sucesso. */
    array_analysis_t result = {0};
    long double sum = 0.0L;
    size_t even_count = 0U;
    size_t even_index = 0U;

    if ((values == NULL) || (output == NULL)) {
        return ARRAY_ANALYSIS_INVALID_ARGUMENT;
    }
    if (count == 0U) {
        return ARRAY_ANALYSIS_EMPTY_INPUT;
    }

    result.minimum = values[0];
    result.maximum = values[0];

    /* A primeira passagem calcula as estatísticas e o tamanho necessário. */
    for (size_t index = 0U; index < count; ++index) {
        const int value = values[index];

        sum += (long double)value;
        result.minimum = (value < result.minimum) ? value : result.minimum;
        result.maximum = (value > result.maximum) ? value : result.maximum;
        even_count += ((value % 2) == 0) ? 1U : 0U;
    }

    /* Valida a multiplicação usada para calcular o tamanho do malloc. */
    if (even_count > (SIZE_MAX / sizeof(*result.even_values))) {
        return ARRAY_ANALYSIS_SIZE_OVERFLOW;
    }

    if (even_count > 0U) {
        result.even_values = malloc(even_count * sizeof(*result.even_values));
        if (result.even_values == NULL) {
            return ARRAY_ANALYSIS_ALLOCATION_FAILED;
        }

        /* Só percorre para copiar quando existe um buffer alocado. */
        for (size_t index = 0U; index < count; ++index) {
            if ((values[index] % 2) == 0) {
                result.even_values[even_index++] = values[index];
            }
        }
    }

    result.average = (double)(sum / (long double)count);
    result.even_count = even_count;

    /* Somente agora o resultado anterior pode ser descartado com segurança. */
    array_analysis_destroy(output);
    *output = result;
    return ARRAY_ANALYSIS_OK;
}

const char *array_analysis_status_string(array_analysis_status_t status)
{
    switch (status) {
    case ARRAY_ANALYSIS_OK: return "sucesso";
    case ARRAY_ANALYSIS_INVALID_ARGUMENT: return "argumento invalido";
    case ARRAY_ANALYSIS_EMPTY_INPUT: return "vetor vazio";
    case ARRAY_ANALYSIS_SIZE_OVERFLOW: return "tamanho excedido";
    case ARRAY_ANALYSIS_ALLOCATION_FAILED: return "falha de alocacao";
    default: return "status desconhecido";
    }
}
