/* Proposed additions: statistical selection tests + probability-semantics tests via the solve() log. */
#include "ga.h"
#include <stdio.h>
#include <string.h>
static int failed=0;
static char observed[256];
#define OBS(...) snprintf(observed,sizeof observed,__VA_ARGS__)
#define CHECK(id,desc,expr) do{bool p_=(expr);printf("%s | %s | %s | %s\n",id,desc,observed,p_?"PASS":"FAIL");if(!p_)failed++;}while(0)

/* P=10, distinct fitness; sample select_parent many times and return frequency of fitness==f. */
static void freqs(Method m,size_t tour,double *best,double *worst){
    Population p; int fit[]={5,3,9,0,7,1,8,2,6,4};
    if(!population_init(&p,10,4)){*best=*worst=-1;return;}
    for(size_t i=0;i<10;i++){p.items[i].fitness=fit[i];for(size_t j=0;j<4;j++)p.items[i].board[j]=(int)j;}
    size_t rank[10];rank_population(&p,rank);
    Config c={.method=m,.tournament=tour};Rng r={12345};
    const int N=200000;int cb=0,cw=0;
    for(int s=0;s<N;s++){size_t k=select_parent(&p,&c,rank,&r);if(p.items[k].fitness==0)cb++;if(p.items[k].fitness==9)cw++;}
    *best=(double)cb/N;*worst=(double)cw/N;population_free(&p);
}
static bool near(double x,double t,double tol){return x>t-tol&&x<t+tol;}

/* Run solve() with a log and return best_so_far at generation 0 row and at the last row. */
static bool first_last(Config c,int *first,int *last){
    FILE *f=tmpfile();if(!f)return false;Result r;bool ok=solve(&c,&r,f);rewind(f);
    char line[256];bool have=false;int g;
    if(!fgets(line,sizeof line,f))ok=false;               /* header */
    while(fgets(line,sizeof line,f)){unsigned long long gen,e;int b,w;double a;char ph[32];size_t n;
        if(sscanf(line,"%llu,%d,%lf,%d,%llu,%31[^,],%zu,%d",&gen,&b,&a,&w,&e,ph,&n,&g)==8){if(!have){*first=g;have=true;}*last=g;}}
    fclose(f);result_free(&r);return ok&&have;
}
static Config base(void){return (Config){.n=32,.population=21,.elite=2,.tournament=3,.generations=60,.budget=21*40,.seed=1,.method=TOURNAMENT,.mutation=SWAP,.crossover=.9,.mutation_rate=.15};}

int main(void){
    double b,w;
    freqs(RANK,3,&b,&w);
    OBS("200000 draws; P(best)=%.6f; P(worst)=%.6f",b,w);CHECK("X01","rank: P(best)=10/55=0.182, P(worst)=1/55=0.018 (favours better, weaker still possible)",near(b,10.0/55,0.01)&&near(w,1.0/55,0.006));
    freqs(TOURNAMENT,3,&b,&w);
    OBS("200000 draws; P(best)=%.6f; P(worst)=%.6f",b,w);CHECK("X02","tournament k=3: P(best)=1-0.9^3=0.271, P(worst)>0 but tiny",near(b,1-0.9*0.9*0.9,0.01)&&w>0&&w<0.01);
    freqs(TOURNAMENT,1,&b,&w);
    OBS("200000 draws; P(best)=%.6f; P(worst)=%.6f",b,w);CHECK("X03","tournament k=1 is uniform (0.10): size parameter is honoured",near(b,0.10,0.01)&&near(w,0.10,0.01));

    bool z=true;int f,l,unchanged=0;
    for(uint64_t s=1;s<=10;s++){Config c=base();c.seed=s;c.crossover=0;c.mutation_rate=0;if(!first_last(c,&f,&l)||l!=f)z=false;else unchanged++;}
    OBS("unchanged global best=%d/10",unchanged);CHECK("X04","crossover=0 & mutation=0: only copies, so global best never improves after gen 0 (10 seeds)",z);
    int improved=0;
    for(uint64_t s=1;s<=10;s++){Config c=base();c.seed=s;c.crossover=0;c.mutation_rate=1;if(first_last(c,&f,&l)&&l<f)improved++;}
    OBS("improved seeds=%d/10",improved);CHECK("X05","crossover=0 & mutation=1: mutation alone creates improvements in >=1 of 10 seeds",improved>=1);
    improved=0;
    for(uint64_t s=1;s<=10;s++){Config c=base();c.seed=s;c.crossover=1;c.mutation_rate=0;if(first_last(c,&f,&l)&&l<f)improved++;}
    OBS("improved seeds=%d/10",improved);CHECK("X06","crossover=1 & mutation=0: OX alone creates improvements in >=1 of 10 seeds",improved>=1);
    int differs=0;
    for(uint64_t s=1;s<=10;s++){Config a=base(),i=base();a.seed=i.seed=s;a.mutation_rate=i.mutation_rate=1;a.crossover=i.crossover=0;i.mutation=INVERSION;
        Result ra,ri;bool oa=solve(&a,&ra,NULL),oi=solve(&i,&ri,NULL);
        if(oa&&oi&&(ra.best_conflicts!=ri.best_conflicts||memcmp(ra.best,ri.best,a.n*sizeof(int)))){differs++;}
        result_free(&ra);result_free(&ri);}
    OBS("different outcomes=%d/10",differs);CHECK("X07","swap vs inversion with identical seed give different searches (operator switch is wired)",differs>=8);
    printf("EXTRA TOTAL | %d failed\n",failed);return failed?1:0;
}
