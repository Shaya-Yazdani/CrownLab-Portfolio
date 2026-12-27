#ifndef GA_H
#define GA_H
#include "board.h"
#include <stdio.h>
typedef enum { TOURNAMENT, RANK, RANDOM_SEARCH } Method;
typedef enum { SWAP, INVERSION } Mutation;
typedef enum { SOLVED, GEN_LIMIT, EVAL_LIMIT, IMPOSSIBLE, ERROR_RUN } Reason;
typedef struct { size_t n,population,elite,tournament; uint64_t generations,budget,seed; Method method; Mutation mutation; double crossover,mutation_rate; } Config;
typedef struct { int *board; int fitness; } Individual;
typedef struct { Individual *items; size_t size,n; } Population;
typedef struct { int *best; int best_conflicts; uint64_t evaluations,generations; double seconds,wall_seconds; Reason reason; bool solved; } Result;
const char *method_name(Method m);
const char *mutation_name(Mutation m);
const char *reason_name(Reason r);
bool config_valid(const Config *c, char *msg, size_t cap);
bool population_init(Population *p,size_t count,size_t n);
void population_free(Population *p);
void individual_copy(Individual *dst,const Individual *src,size_t n);
void rank_population(const Population *p,size_t *rank);
size_t select_parent(const Population *p,const Config *c,const size_t *rank,Rng *rng);
bool solve(const Config *c,Result *out,FILE *log);
void result_free(Result *r);
#endif
