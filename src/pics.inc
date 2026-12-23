// 全画面の絵の中の英文。文字の範囲の形が一致したら、背景の色で塗って日本語を描く
typedef struct{ short x0,y0,x1,y1; u8 al,keep; u32 h; u32 bits; const WCHAR*s; } PIC;
static const PIC PC[]={
#include "pics_data.inc"
};
#define PCN ((int)(sizeof PC/sizeof*PC))
static int P_on=-1;
// 範囲がほぼ 2 色だけなら、左上と違う画素の並びのハッシュを返す。keep は判定用の範囲（ロゴなど）が別にあるもの
static int region(const PIC*p,u32*bg,u32*fg){
    u32 h=0x811c9dc5,b=px(p->x0,p->y0),f=b,n=0,z=0; for(int y=p->y0;y<p->y1;y++) for(int x=p->x0;x<p->x1;x++){
        u32 v=px(x,y); int k=v!=b; if(k){ if(f==b) f=v; else if(v!=f&&++z>8) return 0; n++; } h=(h^k)*0x01000193; }
    *bg=b; *fg=f; return h==p->h&&n==p->bits;
}
static u32 sigpix(void){ // 題名の絵などを見分けるための、明暗の並びのハッシュ（色番号そのものには頼らない）
    u32 h=0x811c9dc5; u32 b=px(319,199); for(int y=2;y<200;y+=5) for(int x=1;x<320;x+=3) h=(h^(px(x,y)!=b))*0x01000193; return h; }
static void draw_pics(void){
    int on=-1; u32 bg=0,fg=0,sg=0; int hs=0;
    if(NW_any) { if(P_on>=0){ SC_CLEAR=1; P_on=-1; } return; }
    for(int i=0;i<PCN&&on<0;i++){ if(PC[i].keep){ if(!hs){ sg=sigpix(); hs=1; } if(sg==PC[i].h){ on=i; bg=px(319,199); fg=rgb(255,255,255); } }
        else if(region(PC+i,&bg,&fg)){ on=i; fg=conv(fg); } }
    if(on<0){ if(P_on>=0) SC_CLEAR=1; P_on=-1; return; }
    P_on=on; const PIC*p=PC+on; if(!p->keep) box(p->x0*HS,YO[p->y0],p->x1*HS,YO[p->y1],conv(bg));
    int rows=1; for(const WCHAR*s=p->s;*s;s++) rows+=*s=='\n'; int H=p->y1-p->y0,step=rows>1?(H-8)/(rows-1):0; if(step>11) step=11;
    int y=p->y0+(H-8-step*(rows-1))/2; const WCHAR*s=p->s;
    for(int r=0;r<rows;r++,y+=step){ int n=0; while(s[n]&&s[n]!='\n') n++; int x=p->al=='c'?p->x0+(p->x1-p->x0-n*8)/2:p->x0;
        for(int i=0;i<n;i++){ int g=font_index(s[i]); if(g>=0&&s[i]!=0x3000) glyph(x+i*8,y,font_glyph(g),fg,conv(bg),8,8,0); } s+=n+(s[n]!=0); }
}
