#ifndef BOARD_H
#define BOARD_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef struct { uint64_t state; } Rng;
uint64_t rng_next(Rng *r);
size_t rng_index(Rng *r, size_t limit);
double rng_unit(Rng *r);
void shuffle(int *b, size_t n, Rng *r);
bool permutation(const int *b, size_t n);
int conflicts(const int *b, size_t n);
bool valid_solution(const int *b, size_t n);
void order_cross(const int *a, const int *b, int *child, size_t n, size_t left, size_t right);
void mutate(int *b, size_t n, bool inversion, Rng *r);
#endif
