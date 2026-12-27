#include "config_io.h"
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
static bool u64(const char *s,uint64_t *v){if(!s||!*s)return false;for(const char *p=s;*p;p++)if(!isdigit((unsigned char)*p))return false;errno=0;char *end;uintmax_t x=strtoumax(s,&end,10);if(errno||*end||x>UINT64_MAX)return false;*v=(uint64_t)x;return true;}
bool size_arg(const char *s,size_t *v){uint64_t x;if(!u64(s,&x)||x>SIZE_MAX)return false;*v=(size_t)x;return true;}
static bool real_arg(const char *s,double *v){if(!s||!*s||isspace((unsigned char)*s))return false;errno=0;char *e;*v=strtod(s,&e);return e!=s&&!*e&&!errno;}
bool parse_config(char **a,Config *c){
    if(!strcmp(a[0],"tournament"))c->method=TOURNAMENT;else if(!strcmp(a[0],"rank"))c->method=RANK;else if(!strcmp(a[0],"random"))c->method=RANDOM_SEARCH;else return false;
    if(!strcmp(a[1],"swap"))c->mutation=SWAP;else if(!strcmp(a[1],"inversion"))c->mutation=INVERSION;else return false;
    return size_arg(a[2],&c->n)&&size_arg(a[3],&c->population)&&u64(a[4],&c->generations)&&u64(a[5],&c->budget)&&real_arg(a[6],&c->crossover)&&real_arg(a[7],&c->mutation_rate)&&size_arg(a[8],&c->elite)&&size_arg(a[9],&c->tournament)&&u64(a[10],&c->seed);
}
