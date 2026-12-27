#include "experiment.h"
#include "config_io.h"
#include "path_io.h"
#include <ctype.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
static bool label_equal(const char *a,const char *b){while(*a&&*b){if(tolower((unsigned char)*a++)!=tolower((unsigned char)*b++))return false;}return *a==*b;}
static bool write_row(FILE *f,const char *label,const Config *c,const Result *r){
    if(r->solved&&!valid_solution(r->best,c->n))return false;
    if(fprintf(f,"%s,%s,%s,%zu,%zu,%" PRIu64 ",%" PRIu64 ",%.17g,%.17g,%zu,%zu,%" PRIu64 ",%d,%s,",label,method_name(c->method),mutation_name(c->mutation),c->n,c->population,c->generations,c->budget,c->crossover,c->mutation_rate,c->elite,c->tournament,c->seed,r->solved,reason_name(r->reason))<0)return false;
    if(r->best&&fprintf(f,"%d",r->best_conflicts)<0)return false;
    if(fprintf(f,",%" PRIu64 ",%" PRIu64 ",%.9f,",r->generations,r->evaluations,r->seconds)<0)return false;
    if(r->solved&&fprintf(f,"%" PRIu64,r->evaluations)<0)return false;
    if(fputc(',',f)==EOF)return false;
    if(r->best)for(size_t i=0;i<c->n;i++)if(fprintf(f,"%s%d",i?" ":"",r->best[i])<0)return false;
    return fprintf(f,",%.9f\n",r->wall_seconds)>=0;
}
/* Strict unquoted CSV: fields are scalar tokens; empty/extra fields rejected. */
static bool split(char *s,char **out,size_t n){size_t k=0;char *p=s;while(1){if(k==n||!*p)return false;out[k++]=p;char *comma=strchr(p,',');if(!comma)break;*comma=0;if(!*p)return false;p=comma+1;}return k==n;}
typedef struct { char label[40]; Config config; size_t repetitions; } Job;
static bool label_valid(const char *s){if(!*s||strlen(s)>=40)return false;for(;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='_'&&*s!='-')return false;return true;}
int run_batch(const char *in,const char *out,const char *dir){
    FILE *f=path_open(in,PATH_READ);if(!f){path_error(in);return 1;}
    Job *jobs=NULL;size_t count=0,line=0;char buf[2048],why[200];bool good=true;
    const char *header="label,method,mutation,n,population,max_generations,budget,crossover,mutation_rate,elite,tournament,seed_start,repetitions";
    while(fgets(buf,sizeof buf,f)){line++;size_t len=strlen(buf);if(len==sizeof buf-1&&buf[len-1]!='\n'){good=false;break;}buf[strcspn(buf,"\r\n")]=0;
        if(line==1){if(strcmp(buf,header))good=false;if(!good)break;continue;}
        if(!*buf||*buf=='#')continue;
        char *a[13];Job j={0};
        if(!split(buf,a,13)||!label_valid(a[0])||!parse_config(a+1,&j.config)||!config_valid(&j.config,why,sizeof why)||!size_arg(a[12],&j.repetitions)||!j.repetitions||j.repetitions>10000||j.config.seed>UINT64_MAX-(j.repetitions-1)||count>=10000){good=false;break;}
        strcpy(j.label,a[0]);
        /* Ensure unique output log names for a label/board combination. */
        for(size_t i=0;i<count;i++)if(jobs[i].config.n==j.config.n&&label_equal(jobs[i].label,j.label))good=false;
        if(!good)break;
        Job *next=realloc(jobs,(count+1)*sizeof *jobs);if(!next){good=false;break;}jobs=next;jobs[count++]=j;
    }
    if(ferror(f))good=false;
    if(fclose(f)!=0)good=false;
    if(!good||!count){fprintf(stderr,"Invalid or empty configuration at/near line %zu. No experiments run.\n",line);free(jobs);return 1;}
    if(!strcmp(in,out)||path_conflicts(in,out)){fprintf(stderr,"Input and output must be different files.\n");free(jobs);return 1;}
    char tmp[4096];int nt=snprintf(tmp,sizeof tmp,"%s.tmp",out);
    if(nt<0||(size_t)nt>=sizeof tmp){free(jobs);return 1;}
    FILE *result=path_open(tmp,PATH_CREATE_EXCLUSIVE);if(!result){path_error(tmp);free(jobs);return 1;}
    good=fputs("label,method,mutation,n,population,max_generations,budget,crossover,mutation_rate,elite,tournament,seed,solved,reason,best_conflicts,generations,evaluations,cpu_seconds,evals_to_solution,chromosome,wall_seconds\n",result)>=0;
    size_t runs=0,created=0;
    for(size_t i=0;i<count&&good;i++)for(size_t k=0;k<jobs[i].repetitions&&good;k++){
        Config c=jobs[i].config;c.seed+=(uint64_t)k;char path[4096];int m=snprintf(path,sizeof path,"%s/%s_N%zu_seed%" PRIu64 ".csv",dir,jobs[i].label,c.n,c.seed);
        if(m<0||(size_t)m>=sizeof path){good=false;break;}
        FILE *log=path_open(path,PATH_CREATE_EXCLUSIVE);if(!log){path_error(path);good=false;break;}
        created++;
        if(path_conflicts(path,out)){fclose(log);good=false;break;}
        Result r;bool solved_ok=solve(&c,&r,log);if(fclose(log)!=0)solved_ok=false;
        good=solved_ok&&write_row(result,jobs[i].label,&c,&r)&&fflush(result)==0;
        result_free(&r);if(good)runs++;
    }
    if(fclose(result)!=0)good=false;
    if(good&&!path_replace(tmp,out)){
        fputs("Cannot publish results: ",stderr);path_print(stderr,out);fputc('\n',stderr);
        good=false;
    }
    if(!good){
        if(path_remove(tmp)!=0)path_error(tmp);
        /* Only remove logs created by this invocation; preexisting logs are never opened for writing. */
        size_t removed=0;
        for(size_t i=0;i<count&&removed<created;i++)for(size_t k=0;k<jobs[i].repetitions&&removed<created;k++){
            char path[4096];int m=snprintf(path,sizeof path,"%s/%s_N%zu_seed%" PRIu64 ".csv",dir,jobs[i].label,jobs[i].config.n,jobs[i].config.seed+(uint64_t)k);
            if(m>=0&&(size_t)m<sizeof path&&path_remove(path)!=0)path_error(path);
            removed++;
        }
        fprintf(stderr,"Batch FAILED after %zu runs; previous results not replaced. Check cleanup warnings.\n",runs);
    }else{
        printf("Batch complete: %zu runs written to ",runs);path_print(stdout,out);putchar('\n');
    }
    free(jobs);return good?0:1;
}
