#include "dw.h"
static u32 F_n; static const u16*F_c,*F_g;
int font_load(void){
    HRSRC r=FindResourceW(g_self,MAKEINTRESOURCEW(100),(LPCWSTR)RT_RCDATA); if(!r) return 0;
    const u8*b=LockResource(LoadResource(g_self,r)); if(!b||memcmp(b,"DGF1",4)) return 0;
    F_n=*(u32*)(b+4); F_c=(u16*)(b+8); F_g=F_c+F_n; return 1;
}
int font_index(u32 c){
    if(c>0x20&&c<0x7f) c+=0xfee0;
    u32 a=0,z=F_n; while(a<z){ u32 m=(a+z)/2; if(F_c[m]<c) a=m+1; else z=m; }
    return a<F_n&&F_c[a]==c?(int)a:-1;
}
const u16*font_glyph(int g){ return F_g+16*g; }
u32 font_count(void){ return F_n; }
