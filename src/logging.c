#include "logging.h"
#include <limits.h>
bool log_progress(FILE *log,const Population *p,size_t count,uint64_t gen,const Result *r,const char *phase){
    if(!log||!count)return true;
    int lo=INT_MAX,hi=0;double sum=0;
    for(size_t i=0;i<count;i++){int f=p->items[i].fitness;if(f<lo)lo=f;if(f>hi)hi=f;sum+=f;}
    return fprintf(log,"%llu,%d,%.6f,%d,%llu,%s,%zu,%d\n",(unsigned long long)gen,lo,sum/(double)count,hi,(unsigned long long)r->evaluations,phase,count,r->best_conflicts)>=0;
}
bool log_header(FILE *log){return !log||fprintf(log,"generation,best,average,worst,evaluations,phase,individuals,best_so_far\n")>=0;}
