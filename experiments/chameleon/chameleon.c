/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "chameleon.h"
#include <limits.h>
static const uint16_t lin32[32] = {0,25,54,95,151,223,311,417,542,685,849,1034,1240,1468,1720,1994,2293,2616,2964,3338,3738,4165,4619,5100,5610,6148,6715,7312,7938,8595,9282,10000};
static const uint16_t lin64[64] = {0,12,25,37,53,71,93,118,147,180,217,257,302,351,405,462,525,592,664,740,822,908,1000,1097,1199,1307,1419,1538,1662,1791,1927,2068,2215,2367,2526,2691,2862,3039,3223,3412,3608,3811,4020,4235,4457,4686,4921,5164,5413,5668,5931,6201,6478,6762,7053,7351,7656,7969,8289,8616,8951,9293,9643,10000};
typedef struct { unsigned r,g,b; } RGB;
static RGB unpack(uint16_t c) { unsigned v=c; return (RGB){((v>>11)&31u)*255u/31u,((v>>5)&63u)*255u/63u,(v&31u)*255u/31u}; }
static uint16_t pack(RGB c) { return (uint16_t)(((c.r>>3)<<11)|((c.g>>2)<<5)|(c.b>>3)); }
static uint16_t mix(uint16_t a,uint16_t b,unsigned weight) {
    RGB x=unpack(a),y=unpack(b);
    return pack((RGB){(x.r*(256-weight)+y.r*weight+128)/256,(x.g*(256-weight)+y.g*weight+128)/256,(x.b*(256-weight)+y.b*weight+128)/256});
}
static unsigned luma(uint16_t c) { return (2126u*lin32[c>>11]+7152u*lin64[(c>>5)&63]+722u*lin32[c&31]+5000)/10000; }
unsigned cham_contrast(uint16_t a,uint16_t b) { unsigned x=luma(a),y=luma(b); if(x<y){unsigned t=x;x=y;y=t;} return 100*(x+500)/(y+500); }
static unsigned bucket(uint16_t c) { return (unsigned)(((c>>13)<<6)|(((c>>8)&7)<<3)|((c>>2)&7)); }
static uint16_t representative(unsigned i) { return pack((RGB){((i>>6)&7)*255/7,((i>>3)&7)*255/7,(i&7)*255/7}); }
static unsigned chroma(uint16_t c) {RGB v=unpack(c);unsigned hi=v.r,lo=v.r;if(v.g>hi)hi=v.g;if(v.b>hi)hi=v.b;if(v.g<lo)lo=v.g;if(v.b<lo)lo=v.b;return hi-lo;}
static uint16_t neutralize(uint16_t color) {
    if (chroma(color) > 16) return color;
    RGB v=unpack(color);unsigned gray=(v.r+v.g+v.b)/3;
    return pack((RGB){gray,gray,gray});
}
static uint16_t readable(uint16_t color,uint16_t fg,uint16_t bg,uint16_t second) {
    for(unsigned w=0;w<=256;w+=8){uint16_t c=mix(color,fg,w);if(cham_contrast(c,bg)>=460 && cham_contrast(c,second)>=460)return c;}return fg;
}
bool cham_extract(const uint16_t *pixels,size_t width,size_t height,size_t stride,ChamMode mode,ChamPalette *out){
    if(!pixels||!out||!width||!height||stride<width||height>SIZE_MAX/stride||width>SIZE_MAX/32||height>SIZE_MAX/32||(unsigned)mode>CHAM_DARK)return false;
    uint16_t counts[512]={0};uint32_t sum=0;unsigned n=0;
    unsigned nx=width<16?(unsigned)width:16,ny=height<16?(unsigned)height:16;
    for(unsigned y=0;y<ny;y++)for(unsigned x=0;x<nx;x++){
        size_t sx=((2*x+1)*width)/(2*nx),sy=((2*y+1)*height)/(2*ny);
        uint16_t c=pixels[sy*stride+sx];counts[bucket(c)]++;sum+=luma(c);n++;
    }
    unsigned dom=0;for(unsigned i=1;i<512;i++)if(counts[i]>counts[dom])dom=i;
    uint16_t primary=representative(dom),accent=primary;
    unsigned best_accent=0,accent_count=0;
    for(unsigned i=0;i<512;i++)if(counts[i]){
        uint16_t c=representative(i);
        unsigned ac=counts[i]*(chroma(c)+16);if(ac>best_accent){best_accent=ac;accent=c;accent_count=counts[i];}
    }
    bool light=mode==CHAM_LIGHT||(mode==CHAM_ADAPTIVE&&sum/n>=3500);
    uint16_t neutral=light?0xffff:0x0000,fg=light?0x0000:0xffff;
    uint16_t tint=neutralize(primary);
    if(chroma(tint)<=16 && chroma(accent)>32 && accent_count*8>=n) tint=accent;
    uint16_t anchor=light?0xbdf7:0x4208;
    uint16_t bg=mix(anchor,tint,128);
    uint16_t second=mix(light?0xf7be:0x0821,tint,32);
    while(cham_contrast(bg,fg)<650) bg=mix(bg,neutral,32);
    while(cham_contrast(second,fg)<650) second=mix(second,neutral,32);
    if(cham_contrast(bg,second)<145){
        second=light?mix(0xffff,tint,16):mix(0x0000,tint,16);
        if(cham_contrast(bg,second)<145) {
            bg=light?mix(0xbdf7,tint,48):mix(0x4a49,tint,48);
            while(cham_contrast(bg,fg)<650) bg=mix(bg,neutral,32);
        }
    }
    *out=(ChamPalette){bg,second,readable(accent,fg,bg,second),fg,readable(mix(fg,bg,75),fg,bg,second),light};
    return true;
}
uint16_t cham_gradient(const ChamPalette *p,unsigned row,unsigned height){if(!p)return 0;if(height<=1)return p->background;if(row>=height)row=height-1;return mix(p->background,p->secondary,(unsigned)((uint64_t)row*256/(height-1)));}
