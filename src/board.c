#include "board.h"
#include <stdlib.h>
/* SplitMix64: unsigned arithmetic intentionally wraps. */
uint64_t rng_next(Rng *r) {
    uint64_t z = (r->state += UINT64_C(0x9e3779b97f4a7c15));
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}
size_t rng_index(Rng *r, size_t limit) {
    uint64_t bound = (uint64_t)limit, x;
    if (!bound) return 0;
    uint64_t threshold = (UINT64_C(0) - bound) % bound;
    do { x = rng_next(r); } while (x < threshold);
    return (size_t)(x % bound);
}
double rng_unit(Rng *r) { return (double)(rng_next(r) >> 11) * 0x1.0p-53; }
void shuffle(int *b, size_t n, Rng *r) {
    for (size_t i=0;i<n;i++) b[i]=(int)i;
    for (size_t i=n;i>1;i--) { size_t j=rng_index(r,i); int t=b[i-1]; b[i-1]=b[j]; b[j]=t; }
}
bool permutation(const int *b, size_t n) {
    if (!b || !n || n>128) return false;
    bool seen[128]={false};
    for (size_t i=0;i<n;i++) { if (b[i]<0 || (size_t)b[i]>=n || seen[b[i]]) return false; seen[b[i]]=true; }
    return true;
}
int conflicts(const int *b, size_t n) {
    int count=0;
    for (size_t i=0;i<n;i++) for (size_t j=i+1;j<n;j++)
        if (abs(b[i]-b[j])==(int)(j-i)) count++;
    return count;
}
/* Independent validator: occupancy of both diagonals, not cached fitness. */
bool valid_solution(const int *b, size_t n) {
    if (!permutation(b,n)) return false;
    bool down[255]={false}, up[255]={false};
    for (size_t c=0;c<n;c++) { size_t d=(size_t)b[c]+n-1-c, u=(size_t)b[c]+c;
        if (down[d] || up[u]) return false;
        down[d]=up[u]=true;
    }
    return true;
}
void order_cross(const int *a,const int *b,int *child,size_t n,size_t l,size_t h) {
    bool used[128]={false};
    for (size_t i=l;i<=h;i++) { child[i]=a[i]; used[a[i]]=true; }
    size_t dest=(h+1)%n;
    for (size_t k=0;k<n;k++) { int v=b[(h+1+k)%n]; if (!used[v]) { child[dest]=v; used[v]=true; dest=(dest+1)%n; } }
}
void mutate(int *b,size_t n,bool inv,Rng *r) {
    if(n<2) return;
    size_t a=rng_index(r,n), c=rng_index(r,n-1); if(c>=a)c++;
    if(a>c){size_t t=a;a=c;c=t;}
    do { int t=b[a];b[a]=b[c];b[c]=t; a++;c--; } while(inv && a<c);
}
