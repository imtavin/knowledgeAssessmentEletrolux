#include "array_analysis.h"

#include <stdio.h>

int main(void)
{
    const int values[] = {7, -4, 12, 3, 0, 9};
    const size_t count = sizeof(values) / sizeof(values[0]);
    array_analysis_t result;

    array_analysis_init(&result);
    const array_analysis_status_t status = array_analyze(values, count, &result);
    if (status != ARRAY_ANALYSIS_OK) {
        fprintf(stderr, "Erro: %s\n", array_analysis_status_string(status));
        return 1;
    }

    printf("Media: %.2f | Minimo: %d | Maximo: %d\n",
           result.average, result.minimum, result.maximum);
    printf("Pares (%zu):", result.even_count);
    for (size_t index = 0U; index < result.even_count; ++index) {
        printf(" %d", result.even_values[index]);
    }
    putchar('\n');

    /* O chamador libera a memória retornada quando terminar de usá-la. */
    array_analysis_destroy(&result);
    return 0;
}
