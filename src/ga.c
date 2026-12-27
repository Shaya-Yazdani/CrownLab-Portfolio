#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "ga.h"
#include "logging.h"
#include "timing.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
const char *method_name(Method m){return m==TOURNAMENT?"tournament":m==RANK?"rank":"random";}
const char *mutation_name(Mutation m){return m==SWAP?"swap":"inversion";}
const char *reason_name(Reason r){switch(r){case SOLVED:return "solution";case GEN_LIMIT:return "generation_limit";case EVAL_LIMIT:return "evaluation_limit";case IMPOSSIBLE:return "mathematically_impossible";default:return "error";}}
bool config_valid(const Config *c,char *msg,size_t cap){
    const char *why=NULL;
    if(!c)why="missing configuration";
    else if(c->n<1||c->n>128)why="N must be 1..128";
    else if(c->method<TOURNAMENT||c->method>RANDOM_SEARCH)why="invalid method";
    else if(c->mutation<SWAP||c->mutation>INVERSION)why="invalid mutation";
    else if(c->population<2||c->population>10000)why="population must be 2..10000";
    else if(c->elite>=c->population)why="elite must be smaller than population";
    else if(c->tournament<1||c->tournament>c->population)why="invalid tournament size";
    else if(!c->budget||!c->generations)why="limits must be positive";
    else if(!isfinite(c->crossover)||c->crossover<0||c->crossover>1||!isfinite(c->mutation_rate)||c->mutation_rate<0||c->mutation_rate>1)why="probabilities must be finite and in [0,1]";
    if(msg&&cap)snprintf(msg,cap,"%s",why?why:"OK");
    return !why;
}
bool population_init(Population *p,size_t count,size_t n){
    *p=(Population){0};
    if(!count||count>10000||!n||n>128)return false;
    p->items=calloc(count,sizeof *p->items); if(!p->items)return false;
    p->size=count;p->n=n;
    for(size_t i=0;i<count;i++){p->items[i].board=malloc(n*sizeof(int));if(!p->items[i].board){population_free(p);return false;}}
    return true;
}
void population_free(Population *p){if(p->items)for(size_t i=0;i<p->size;i++)free(p->items[i].board);free(p->items);*p=(Population){0};}
void individual_copy(Individual *dst,const Individual *src,size_t n){memcpy(dst->board,src->board,n*sizeof(int));dst->fitness=src->fitness;}
/* Stable insertion sort of indices; ties keep population order. */
void rank_population(const Population *p,size_t *rank){for(size_t i=0;i<p->size;i++){size_t j=i;while(j&&p->items[rank[j-1]].fitness>p->items[i].fitness){rank[j]=rank[j-1];j--;}rank[j]=i;}}
size_t select_parent(const Population *p,const Config *c,const size_t *rank,Rng *rng){
    if(c->method==TOURNAMENT){size_t best=rng_index(rng,p->size);for(size_t i=1;i<c->tournament;i++){size_t k=rng_index(rng,p->size);if(p->items[k].fitness<p->items[best].fitness)best=k;}return best;}
    size_t ticket=rng_index(rng,p->size*(p->size+1)/2);
    for(size_t i=0;i<p->size;i++){size_t weight=p->size-i;if(ticket<weight)return rank[i];ticket-=weight;}return rank[p->size-1];
}
static bool evaluate(Individual *ind,const Config *c,Result *r){
    if(!permutation(ind->board,c->n))return false;
    ind->fitness=conflicts(ind->board,c->n);r->evaluations++;
    if(ind->fitness<r->best_conflicts){r->best_conflicts=ind->fitness;memcpy(r->best,ind->board,c->n*sizeof(int));}
    if(ind->fitness==0){if(!valid_solution(ind->board,c->n))return false;r->solved=true;r->reason=SOLVED;}
    return true;
}
void result_free(Result *r){free(r->best);*r=(Result){0};}
bool solve(const Config *c,Result *r,FILE *log){
    if(!r)return false;
    *r=(Result){.best_conflicts=INT_MAX,.reason=ERROR_RUN};
    if(!config_valid(c,NULL,0))return false;
    TimingSample start=timing_sample();
    Rng rng={c->seed}; Population a={0},b={0};size_t *rank=NULL; bool ok=false;
    if(!log_header(log))goto done;
    if(c->n==2||c->n==3){r->reason=IMPOSSIBLE;ok=true;goto done;}
    r->best=malloc(c->n*sizeof(int));if(!r->best)goto done;
    if(c->method==RANDOM_SEARCH||c->n==1){
        if(!population_init(&a,1,c->n))goto done;
        while(r->evaluations<c->budget&&!r->solved){shuffle(a.items[0].board,c->n,&rng);if(!evaluate(&a.items[0],c,r))goto done;}
        if(!log_progress(log,&a,1,0,r,"random_final"))goto done;
        if(!r->solved)r->reason=EVAL_LIMIT;
        ok=true;goto done;
    }
    if(!population_init(&a,c->population,c->n)||!population_init(&b,c->population,c->n))goto done;
    rank=malloc(c->population*sizeof *rank);if(!rank)goto done;
    size_t filled=0;
    while(filled<a.size&&r->evaluations<c->budget&&!r->solved){shuffle(a.items[filled].board,c->n,&rng);if(!evaluate(&a.items[filled],c,r))goto done;filled++;}
    if(!log_progress(log,&a,filled,0,r,filled==a.size?"complete":"partial_initial"))goto done;
    while(!r->solved&&r->evaluations<c->budget&&r->generations<c->generations){
        rank_population(&a,rank);
        size_t k=0;
        for(;k<c->elite;k++)individual_copy(&b.items[k],&a.items[rank[k]],c->n);
        while(k<b.size&&!r->solved&&r->evaluations<c->budget){
            size_t x=select_parent(&a,c,rank,&rng),y=select_parent(&a,c,rank,&rng);
            if(rng_unit(&rng)<c->crossover){size_t l=rng_index(&rng,c->n),h=rng_index(&rng,c->n);if(l>h){size_t t=l;l=h;h=t;}order_cross(a.items[x].board,a.items[y].board,b.items[k].board,c->n,l,h);}
            else individual_copy(&b.items[k],&a.items[x],c->n);
            if(rng_unit(&rng)<c->mutation_rate)mutate(b.items[k].board,c->n,c->mutation==INVERSION,&rng);
            if(!evaluate(&b.items[k],c,r))goto done;
            k++;
        }
        if(k==b.size){r->generations++;Population t=a;a=b;b=t;if(!log_progress(log,&a,a.size,r->generations,r,"complete"))goto done;}
        else {if(!log_progress(log,&b,k,r->generations+1,r,"partial_final"))goto done;break;}
    }
    if(!r->solved)r->reason=r->evaluations>=c->budget?EVAL_LIMIT:GEN_LIMIT;
    ok=true;
done:
    if(log&&fflush(log)!=0)ok=false;
    free(rank);population_free(&a);population_free(&b);
    TimingSample elapsed=timing_since(start);
    r->seconds=elapsed.cpu_seconds;
    r->wall_seconds=elapsed.wall_seconds;
    if(!ok){result_free(r);r->reason=ERROR_RUN;}
    return ok;
}
