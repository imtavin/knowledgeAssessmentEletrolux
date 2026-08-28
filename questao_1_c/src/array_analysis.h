#ifndef ARRAY_ANALYSIS_H
#define ARRAY_ANALYSIS_H

#include <stddef.h>

typedef enum {
    ARRAY_ANALYSIS_OK = 0,
    ARRAY_ANALYSIS_INVALID_ARGUMENT,
    ARRAY_ANALYSIS_EMPTY_INPUT,
    ARRAY_ANALYSIS_SIZE_OVERFLOW,
    ARRAY_ANALYSIS_ALLOCATION_FAILED
} array_analysis_status_t;

/* Agrupa todos os valores produzidos por uma única análise. */
typedef struct {
    double average;       /* Média aritmética do vetor original. */
    int minimum;          /* Menor valor encontrado. */
    int maximum;          /* Maior valor encontrado. */
    int *even_values;     /* Vetor alocado; pertence a esta estrutura. */
    size_t even_count;    /* Quantidade de posições em even_values. */
} array_analysis_t;

/* Deve ser chamada antes do primeiro array_analyze(). */
void array_analysis_init(array_analysis_t *analysis);

/*
 * Em sucesso, substitui output e transfere a ele o vetor alocado.
 * Em erro, output não é alterado e continua podendo ser destruído.
 */
array_analysis_status_t array_analyze(
    const int *values,
    size_t count,
    array_analysis_t *output
);

/* Libera o vetor de pares e deixa a estrutura novamente inicializada. */
void array_analysis_destroy(array_analysis_t *analysis);

const char *array_analysis_status_string(array_analysis_status_t status);

#endif
