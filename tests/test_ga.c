#include "ga.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int passed=0,failed=0;
static char observed[512];
#define OBS(...) snprintf(observed,sizeof observed,__VA_ARGS__)
#define CHECK(id,desc,expr) do { bool pass=(expr); printf("%s | %s | %s | %s\n",id,desc,observed[0]?observed:"no measurement produced",pass?"PASS":"FAIL"); observed[0]=0; if(pass)passed++;else failed++; } while(0)
static Config base(void){return (Config){.n=8,.population=21,.elite=2,.tournament=3,.generations=1000,.budget=2000,.seed=42,.method=TOURNAMENT,.mutation=SWAP,.crossover=.9,.mutation_rate=.15};}
static bool operators(void){int checked=0;Rng rng={91};int a[128],b[128],child[128],copy[128];for(size_t n=4;n<=32;n*=2)for(int j=0;j<500;j++){shuffle(a,n,&rng);shuffle(b,n,&rng);memcpy(copy,a,n*sizeof(int));if(!permutation(a,n)||!permutation(b,n))return false;size_t l=rng_index(&rng,n),h=rng_index(&rng,n);if(l>h){size_t t=l;l=h;h=t;}order_cross(a,b,child,n,l,h);if(!permutation(child,n))return false;for(size_t i=l;i<=h;i++)if(child[i]!=a[i])return false;mutate(child,n,false,&rng);if(!permutation(child,n))return false;mutate(child,n,true,&rng);if(!permutation(child,n)||memcmp(a,copy,n*sizeof(int)))return false;checked++;OBS("invariant trials completed=%d",checked);}return true;}
static bool repeat(void){Config c=base();Result a,b;bool x=solve(&c,&a,NULL),y=solve(&c,&b,NULL);bool ok=x&&y&&a.solved==b.solved&&a.reason==b.reason&&a.evaluations==b.evaluations&&a.generations==b.generations&&a.best_conflicts==b.best_conflicts&&!memcmp(a.best,b.best,c.n*sizeof(int));OBS("run1: eval=%llu gen=%llu conflicts=%d; run2: eval=%llu gen=%llu conflicts=%d; full outcome equal=%d",(unsigned long long)a.evaluations,(unsigned long long)a.generations,a.best_conflicts,(unsigned long long)b.evaluations,(unsigned long long)b.generations,b.best_conflicts,ok);result_free(&a);result_free(&b);return ok;}
static bool runcheck(Config c,Reason expected,bool exact){Result r;bool ok=solve(&c,&r,NULL);ok=ok&&r.reason==expected&&(!exact||r.evaluations==c.budget)&&(!r.best||permutation(r.best,c.n))&&(!r.solved||valid_solution(r.best,c.n));OBS("reason=%s; evaluations=%llu; generations=%llu; conflicts=%d (INT_MAX means no candidate); solved=%d",reason_name(r.reason),(unsigned long long)r.evaluations,(unsigned long long)r.generations,r.best_conflicts,r.solved);result_free(&r);return ok;}
static bool elite_test(void){Population a={0},b={0};bool ok=population_init(&a,5,4)&&population_init(&b,5,4);if(ok){size_t rank[5];int fitness[]={7,2,5,2,9};for(size_t i=0;i<5;i++){a.items[i].fitness=fitness[i];for(size_t j=0;j<4;j++)a.items[i].board[j]=(int)((j+i)%4);}rank_population(&a,rank);individual_copy(&b.items[0],&a.items[rank[0]],4);individual_copy(&b.items[1],&a.items[rank[1]],4);ok=rank[0]==1&&rank[1]==3&&b.items[0].fitness==2&&b.items[1].fitness==2&&b.items[0].board!=a.items[1].board;b.items[0].board[0]=99;ok=ok&&a.items[1].board[0]==1;OBS("rank indices=%zu,%zu; elite fitness=%d,%d; parent row after child edit=%d",rank[0],rank[1],b.items[0].fitness,b.items[1].fitness,a.items[1].board[0]);}population_free(&a);population_free(&b);return ok;}
static bool elite_integration(void){Config c=base();c.n=32;c.budget=300;c.population=11;c.elite=2;FILE *f=tmpfile();if(!f)return false;Result r;bool ok=solve(&c,&r,f);rewind(f);char line[256];int prev=99999,complete=0,violations=0;while(fgets(line,sizeof line,f)){unsigned long long g,e;int best,worst;double avg;char phase[32];size_t count;int global;if(sscanf(line,"%llu,%d,%lf,%d,%llu,%31[^,],%zu,%d",&g,&best,&avg,&worst,&e,phase,&count,&global)==8&&!strcmp(phase,"complete")){complete++;if(best>prev||count!=c.population){ok=false;violations++;}prev=best;}}OBS("complete snapshots=%d; violations=%d; final complete best=%d",complete,violations,prev);fclose(f);result_free(&r);return ok;}
/* One full generation independently assembled from the public operators.
   Deliberately exercise each disabled operator separately, including RNG draws. */
static bool zero_operator(bool skip_cross){
    Config c=base();c.n=32;c.population=5;c.elite=1;c.generations=1;c.budget=9;
    c.crossover=skip_cross?0:1;c.mutation_rate=skip_cross?1:0;
    Population a={0};if(!population_init(&a,c.population,c.n))return false;
    Rng rng={c.seed};size_t rank[5];int best[32],child[32],best_fit=99999;
    for(size_t i=0;i<a.size;i++){
        shuffle(a.items[i].board,c.n,&rng);a.items[i].fitness=conflicts(a.items[i].board,c.n);
        if(a.items[i].fitness<best_fit){best_fit=a.items[i].fitness;memcpy(best,a.items[i].board,sizeof best);}
    }
    rank_population(&a,rank);int sum=a.items[rank[0]].fitness,lo=sum,hi=sum;
    for(size_t k=1;k<a.size;k++){
        size_t x=select_parent(&a,&c,rank,&rng),y=select_parent(&a,&c,rank,&rng);
        (void)rng_unit(&rng);
        if(skip_cross)memcpy(child,a.items[x].board,sizeof child);
        else {size_t l=rng_index(&rng,c.n),h=rng_index(&rng,c.n);if(l>h){size_t t=l;l=h;h=t;}order_cross(a.items[x].board,a.items[y].board,child,c.n,l,h);}
        (void)rng_unit(&rng);if(skip_cross)mutate(child,c.n,false,&rng);
        int f=conflicts(child,c.n);sum+=f;if(f<lo)lo=f;if(f>hi)hi=f;
        if(f<best_fit){best_fit=f;memcpy(best,child,sizeof best);}
    }
    FILE *log=tmpfile();if(!log){population_free(&a);return false;}
    Result r;bool ok=solve(&c,&r,log);rewind(log);char line[256];
    unsigned long long gen=0,eval=0;int actual_lo=-1,actual_hi=-1;double avg=-1;
    while(fgets(line,sizeof line,log)){unsigned long long g,e;int l,h;double v;if(sscanf(line,"%llu,%d,%lf,%d,%llu",&g,&l,&v,&h,&e)==5){gen=g;eval=e;actual_lo=l;actual_hi=h;avg=v;}}
    ok=ok&&r.reason==EVAL_LIMIT&&r.evaluations==9&&r.generations==1&&r.best_conflicts==best_fit&&r.best&&!memcmp(r.best,best,sizeof best)&&gen==1&&eval==9&&actual_lo==lo&&actual_hi==hi&&avg==(double)sum/5;
    OBS("gen=%llu eval=%llu; observed min/avg/max=%d/%.2f/%d; expected=%d/%.2f/%d; best chromosome matches=%d",gen,eval,actual_lo,avg,actual_hi,lo,(double)sum/5,hi,r.best&&!memcmp(r.best,best,sizeof best));
    fclose(log);result_free(&r);population_free(&a);return ok;
}
static bool first_solution(size_t n,uint64_t expected,uint64_t gen){
    Config c=base();c.n=n;c.population=80;c.seed=20261214;c.budget=15000;c.generations=100000;
    Result r;bool ok=solve(&c,&r,NULL);ok=ok&&r.solved&&r.reason==SOLVED&&r.evaluations==expected&&r.generations==gen&&valid_solution(r.best,n);OBS("solved=%d; eval=%llu; gen=%llu; validator=%d",r.solved,(unsigned long long)r.evaluations,(unsigned long long)r.generations,r.best&&valid_solution(r.best,n));result_free(&r);return ok;
}
int main(void){int valid[]={1,3,0,2},diag[]={0,1,2,3},dup[]={1,1,0,2},bad[]={1,4,0,2};
    OBS("conflicts=%d; validator=%d",conflicts(valid,4),valid_solution(valid,4));CHECK("T01","known N=4 solution: zero conflicts and independent validator",conflicts(valid,4)==0&&valid_solution(valid,4));
    OBS("conflicts=%d; validator=%d",conflicts(diag,4),valid_solution(diag,4));CHECK("T02","identity permutation: six attacking pairs",conflicts(diag,4)==6&&!valid_solution(diag,4));
    OBS("permutation=%d; validator=%d",permutation(dup,4),valid_solution(dup,4));CHECK("T03","duplicate row rejected",!permutation(dup,4)&&!valid_solution(dup,4));
    OBS("permutation=%d",permutation(bad,4));CHECK("T04","out-of-range row rejected",!permutation(bad,4));
    CHECK("T05","2000 randomized shuffle/OX/swap/inversion invariant checks",operators());
    int a[]={0,1,2,3,4,5,6,7},b[]={1,3,5,7,6,4,2,0},ch[8];order_cross(a,b,ch,8,2,4);
    /* Fill starts at index 5 of B: 4(skip),2(skip),0,1,3(skip),5,7,6. */
    int expected2[]={7,6,2,3,4,0,1,5};
    OBS("child=%d %d %d %d %d %d %d %d",ch[0],ch[1],ch[2],ch[3],ch[4],ch[5],ch[6],ch[7]);CHECK("T06","worked OX example matches hand calculation",!memcmp(ch,expected2,sizeof ch));
    CHECK("T07","ranking and elite deep copy",elite_test());
    CHECK("T08","fixed-seed deterministic outcome",repeat());
    Config c=base();c.n=1;CHECK("T09","N=1 trivial solution",runcheck(c,SOLVED,false));
    c.n=2;CHECK("T10","N=2 mathematically impossible",runcheck(c,IMPOSSIBLE,false));
    c.n=3;CHECK("T11","N=3 mathematically impossible",runcheck(c,IMPOSSIBLE,false));
    c.n=0;OBS("config_valid=%d",config_valid(&c,NULL,0));CHECK("T12","N=0 invalid",!config_valid(&c,NULL,0));
    c=base();c.elite=c.population;OBS("config_valid=%d",config_valid(&c,NULL,0));CHECK("T13","elite equal to population rejected",!config_valid(&c,NULL,0));
    c=base();c.mutation_rate=1.1;OBS("config_valid=%d",config_valid(&c,NULL,0));CHECK("T14","probability >1 rejected",!config_valid(&c,NULL,0));
    c=base();c.n=32;c.budget=7;CHECK("T15","budget below population honored exactly",runcheck(c,EVAL_LIMIT,true));
    c=base();c.n=32;c.budget=35;CHECK("T16","partial generation budget honored",runcheck(c,EVAL_LIMIT,true));
    c=base();c.n=32;c.generations=1;CHECK("T17","generation limit and odd population",runcheck(c,GEN_LIMIT,false));
    c=base();c.n=32;c.crossover=0;c.mutation_rate=0;c.budget=65;CHECK("T18","zero crossover and mutation probability",runcheck(c,EVAL_LIMIT,true));
    c=base();c.n=32;c.method=RANDOM_SEARCH;c.budget=9;CHECK("T19","random search finite-budget failure",runcheck(c,EVAL_LIMIT,true));
    c=base();c.n=32;c.method=RANK;c.mutation=INVERSION;c.budget=45;CHECK("T20","rank/inversion run preserves validity and budget",runcheck(c,EVAL_LIMIT,true));
    CHECK("T21","elitism keeps complete-generation best nonincreasing",elite_integration());
    c=base();c.tournament=0;OBS("config_valid=%d",config_valid(&c,NULL,0));CHECK("T22","zero tournament size rejected",!config_valid(&c,NULL,0));
    c=base();c.budget=0;OBS("config_valid=%d",config_valid(&c,NULL,0));CHECK("T23","zero evaluation budget rejected",!config_valid(&c,NULL,0));
    CHECK("T32","zero crossover with mutation enabled matches one-generation trace",zero_operator(true));
    CHECK("T33","zero mutation with crossover enabled matches one-generation trace",zero_operator(false));
    CHECK("T34","first solution during initialization stops at evaluation 6",first_solution(4,6,0));
    CHECK("T35","first solution during offspring generation stops at evaluation 467",first_solution(8,467,4));
    printf("TOTAL | %d passed | %d failed\n",passed,failed);return failed?1:0;
}
