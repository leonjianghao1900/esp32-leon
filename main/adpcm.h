#pragma once
#include <stdint.h>
typedef struct { int level,index; } predictor;
static const int steps[]={
7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,
66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,
371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,
1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,
6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,
20350,22385,24623,27086,29794,32767};
static inline int16_t expand_sample(predictor *p,unsigned c){
 static const int delta[]={-1,-1,-1,-1,2,4,6,8};
 int s=steps[p->index],d=(s>>3)+((c&4)?s:0)+((c&2)?s>>1:0)+((c&1)?s>>2:0);
 p->level+=(c&8)?-d:d;
 if(p->level>32767)p->level=32767;
 if(p->level< -32768)p->level=-32768;
 p->index+=delta[c&7];
 if(p->index<0)p->index=0;
 if(p->index>88)p->index=88;
 return p->level;
}
static inline unsigned pack_sample(predictor *p,int v){
 int d=v-p->level,s=steps[p->index];
 unsigned c=d<0?8:0;
 if(d<0)d=-d;
 if(d>=s){c|=4;d-=s;}
 if(d>=(s>>1)){c|=2;d-=s>>1;}
 if(d>=(s>>2))c|=1;
 expand_sample(p,c);
 return c;
}
