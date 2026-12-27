#ifndef LOGGING_H
#define LOGGING_H
#include "ga.h"
bool log_header(FILE *log);
bool log_progress(FILE *log,const Population *p,size_t count,uint64_t gen,const Result *r,const char *phase);
#endif
