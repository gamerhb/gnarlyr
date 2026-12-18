/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "chameleon.h"
#include <assert.h>
#include <stdio.h>
static void check(const ChamPalette *p){
 assert(cham_contrast(p->background,p->secondary)>=145);
 for(unsigned y=0;y<480;y++){uint16_t b=cham_gradient(p,y,480);assert(cham_contrast(p->text,b)>=450);assert(cham_contrast(p->accent,b)>=450);assert(cham_contrast(p->muted,b)>=450);}
 assert(cham_gradient(p,0,480)==p->background);assert(cham_gradient(p,479,480)==p->secondary);
}
static void coherent_gradient(void) {
    uint16_t pixels[256];ChamPalette p;
    for(unsigned i=0;i<256;i++)pixels[i]=i<192?0xf800:0x07e0;
    for(unsigned m=0;m<3;m++){
        assert(cham_extract(pixels,16,16,16,(ChamMode)m,&p));check(&p);
        unsigned r0=(p.background>>11)*255/31,g0=((p.background>>5)&63)*255/63;
        unsigned r1=(p.secondary>>11)*255/31,g1=((p.secondary>>5)&63)*255/63;
        assert(r0>=g0 && r1>=g1);
    }
    for(unsigned i=0;i<256;i++)pixels[i]=i<128?0:0xffff;
    for(unsigned m=0;m<3;m++){
        assert(cham_extract(pixels,16,16,16,(ChamMode)m,&p));check(&p);
        assert((p.background>>11)==(p.background&31));
        assert((p.secondary>>11)==(p.secondary&31));
    }
}
int main(void){
 coherent_gradient();
 uint16_t pixels[256];ChamPalette p={0};
 assert(!cham_extract(NULL,16,16,16,CHAM_ADAPTIVE,&p));assert(!cham_extract(pixels,0,16,16,CHAM_LIGHT,&p));assert(!cham_extract(pixels,16,16,15,CHAM_LIGHT,&p));
 const uint16_t cases[]={0xffff,0,0xf800,0x07e0,0x001f,0x8410,0xffe0,0x7bef};
 for(unsigned k=0;k<sizeof cases/sizeof *cases;k++)for(unsigned m=0;m<3;m++){
  for(unsigned i=0;i<256;i++)pixels[i]=cases[k];
  assert(cham_extract(pixels,16,16,16,(ChamMode)m,&p));check(&p);
  if(m==CHAM_LIGHT)assert(p.light);
  if(m==CHAM_DARK)assert(!p.light);
  if(m==CHAM_ADAPTIVE&&k<2)assert(p.light==(k==0));
 }
 uint32_t seed=123456;for(unsigned k=0;k<1000;k++){for(unsigned i=0;i<256;i++){seed=seed*1664525u+1013904223u;pixels[i]=(uint16_t)(seed>>16);}for(unsigned m=0;m<3;m++){assert(cham_extract(pixels,16,16,16,(ChamMode)m,&p));check(&p);}}
 puts("PASS: 24 solid-color cases, 3000 randomized palette/mode cases, gradient contrast, invalid-input checks.");
}
