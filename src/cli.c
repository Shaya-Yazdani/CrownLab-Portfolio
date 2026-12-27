#include "cli.h"
#include "ga.h"
#include "config_io.h"
#include "experiment.h"
#include "path_io.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
static void help(void){puts("\n C R O W N L A B  |  Evolution Lab\n CS3005 / N-Queens / C17\n\nUsage:\n  crownlab solve METHOD MUTATION N POP GENS BUDGET CROSS MUT ELITE TOUR SEED [LOG.csv]\n  crownlab batch CONFIG.csv RESULTS.csv LOG_DIRECTORY\n  crownlab --help\n\nMETHOD: tournament, rank, random | MUTATION: swap, inversion\nExample:\n  crownlab solve tournament swap 8 80 2000 10000 0.9 0.15 2 3 42 run.csv\n  crownlab batch experiments/configurations/main.csv replay_results.csv replay_logs\n\nBoard is board[column] = row (zero-based). N=1..128; 2 and 3 impossible.\nNo solution under a finite budget does NOT prove impossibility.\nCreate a fresh replay_logs directory first. See README.md for configuration format and experiment policies.");}
static void print_result(const Config *c,const Result *r){
    printf("\n=== CROWNLAB / RUN %" PRIu64 " ===\n",c->seed);
    printf("N=%zu | %s | %s | pop=%zu | elite=%zu | tournament=%zu\n",c->n,method_name(c->method),mutation_name(c->mutation),c->population,c->elite,c->tournament);
    printf("cross=%.4g mutation=%.4g max_gen=%" PRIu64 " budget=%" PRIu64 "\n",c->crossover,c->mutation_rate,c->generations,c->budget);
    printf("Outcome: %s\nReason: %s\n",r->solved?"VALIDATED SOLUTION":r->reason==IMPOSSIBLE?"NO MATHEMATICAL SOLUTION":"UNSUCCESSFUL SEARCH WITHIN LIMITS",reason_name(r->reason));
    printf("Completed generations: %" PRIu64 " | evaluations: %" PRIu64 " | CPU seconds: %.6f | Wall seconds: %.6f\n",r->generations,r->evaluations,r->seconds,r->wall_seconds);
    if(!r->best)return;
    printf("Best conflict count: %d\nBest chromosome: [",r->best_conflicts);for(size_t i=0;i<c->n;i++)printf("%s%d",i?", ":"",r->best[i]);puts("]");
    if(c->n<=16){for(size_t y=0;y<c->n;y++){for(size_t x=0;x<c->n;x++)printf("%c ",r->best[x]==(int)y?'Q':'.');puts("");}}
    else {puts("Coordinates (column,row):");for(size_t i=0;i<c->n;i++)printf("(%zu,%d)%s",i,r->best[i],(i+1)%8?" ":"\n");puts("");}
}
int run_cli(int argc,char **argv){
    if(argc==1||(argc==2&&!strcmp(argv[1],"--help"))){help();return 0;}
    if(!strcmp(argv[1],"batch")&&argc==5)return run_batch(argv[2],argv[3],argv[4]);
    if(!strcmp(argv[1],"solve")&&(argc==13||argc==14)){
        Config c={0};char why[160];if(!parse_config(argv+2,&c)){fputs("Invalid argument syntax. Use --help.\n",stderr);return 1;}
        if(!config_valid(&c,why,sizeof why)){fprintf(stderr,"Invalid configuration: %s\n",why);return 1;}
        FILE *log=NULL;if(argc==14){log=path_open(argv[13],PATH_WRITE);if(!log){path_error(argv[13]);return 1;}}
        Result r;bool ok=solve(&c,&r,log);if(log&&fclose(log)!=0)ok=false;
        if(ok&&r.solved&&!valid_solution(r.best,c.n))ok=false;
        if(ok)print_result(&c,&r);else fputs("Run failed (allocation, invariant or I/O error).\n",stderr);
        result_free(&r);return ok?0:1;
    }
    help();return 1;
}
