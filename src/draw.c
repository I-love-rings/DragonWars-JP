// DOSBox が画面を出す直前に、目印の模様の上へ 16x16 の字を描く
#include "dw.h"
u32 font_count(void);
static int chk8(int g){ return ((g*0x9d)^((g>>5)*0x35)^0x5a)&0xff; }
static int chk3(int g){ return (g^(g>>3)^(g>>6)^(g>>9)^5)&7; }
void pat_make(u8*p,int g){
    p[0]=0xb5; p[1]=(u8)(0x50|((g>>9)&15)); p[2]=(u8)(0xa0|((g>>5)&15)); p[3]=(u8)(0x50|((g>>1)&15));
    p[4]=(u8)(0xa0|((g&1)<<3)|chk3(g)); p[5]=(u8)chk8(g); p[6]=(u8)~p[1]; p[7]=0x2d;
}
static u8*O_px; static u32 O_pitch;
u8 __cdecl hk_start(u8**px,u32*pitch){ u8 r=o_start(px,pitch); if(r){ O_px=*px; O_pitch=*pitch; } return r; }

static int S_bpp;                                            // 元の画面の 1 画素のバイト数
static const u8*S_base; static u32 S_pitch;
static u32 px(int x,int y){ const u8*p=S_base+y*S_pitch+x*S_bpp; return S_bpp==1?*p:*(u16*)p; }
static u32 conv(u32 v){                                      // 元の画素値 → 出力の色
    int om=SC_OUTMODE;
    if(S_bpp==1) return om==0?v:om==3?PAL_LUT32[v]:PAL_LUT16[v];
    if(om==3) return ((v&0xf800)<<8)|((v&0x7e0)<<5)|((v&0x1f)<<3);
    if(om==1) return ((v>>1)&0x7fe0)|(v&0x1f);
    return v;
}
static u32 rgb(int r,int g,int b){
    int om=SC_OUTMODE; if(om==3) return (r<<16)|(g<<8)|b; if(om==2) return ((r>>3)<<11)|((g>>2)<<5)|(b>>3); if(om==1) return ((r>>3)<<10)|((g>>3)<<5)|(b>>3);
    int bi=0,bd=1<<30; for(int i=0;i<256;i++){ int x=PAL_RGB[i*4]-r,y=PAL_RGB[i*4+1]-g,z=PAL_RGB[i*4+2]-b,d=x*x+y*y+z*z; if(d<bd){ bd=d; bi=i; } } return bi;
}
static int YO[402],HS,OW,OH;                                  // 元の行 → 出力の行
static void put(int x,int y,u32 c){
    if((u32)x>=(u32)OW||(u32)y>=(u32)OH) return; u8*p=O_px+y*O_pitch; int om=SC_OUTMODE;
    if(om==3) ((u32*)p)[x]=c; else if(om) ((u16*)p)[x]=(u16)c; else p[x]=(u8)c;
}
static void box(int x0,int y0,int x1,int y1,u32 c){ for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) put(x,y,c); }
#ifndef DW_HOST
#include "gl.inc"
#else
enum{ GL_on=0 };
#endif
static void glyph(int sx,int sy,const u16*g,u32 fg,u32 bg,int sw,int sh,const u8*hole){
    int x0=sx*HS,x1=(sx+sw)*HS,y0=YO[sy],y1=YO[sy+sh]; int w=x1-x0,h=y1-y0;
    #ifndef DW_HOST
    if(GL_on&&g&&GL_n<(int)(sizeof GL_q/sizeof*GL_q)){ GLY*q=GL_q+GL_n++; q->x=(short)sx; q->y=(short)sy; q->g=g; q->fg=fg; if(hole) memcpy(q->hole,hole,8); else memset(q->hole,0,8); g=0; }
    #endif
    int gh=h>w?w:h,top=(h-gh)/2;                    // 縦横比の補正で縦に伸びる画面では、字は伸ばさず上下中央に置く（線の太さがそろう）
    for(int y=0;y<h;y++){ int gy=y<top||y>=top+gh?-1:(y-top)*16/gh; for(int x=0;x<w;x++){
        if(hole){ int a=y*8/h,b=x*8/w; if(hole[a]&(0x80>>b)) continue; }
        put(x0+x,y0+y,g&&gy>=0&&(g[gy]>>(15-x*16/w))&1?fg:bg); } }
}
// 前の画面で見つけた字。マウスカーソルが重なったときや、書きかけのときに使う
typedef struct{ u16 g; u16 fg,bg; } CELL;
static CELL PV[200][40],NW[200][40];

static int bits8(int x,int y,u32 f,u32 b,u8*bad){ int v=0; *bad=0; for(int i=0;i<8;i++){ u32 p=px(x+i,y); if(p==f) v|=0x80>>i; else if(p!=b) *bad|=0x80>>i; } return v; }
static int pattern(int x,int y,u32*pf,u32*pb){
    u32 f=px(x,y),b=px(x+1,y); if(f==b||px(x+2,y)!=f||px(x+3,y)!=f||px(x+4,y)!=b) return -1;
    u8 r[8],bad; r[0]=(u8)bits8(x,y,f,b,&bad); if(bad||r[0]!=0xb5) return -1;
    r[7]=(u8)bits8(x,y+7,f,b,&bad); if(bad||r[7]!=0x2d) return -1;
    for(int i=1;i<7;i++){ r[i]=(u8)bits8(x,y+i,f,b,&bad); if(bad) return -1; }
    int g=((r[1]&15)<<9)|((r[2]&15)<<5)|((r[3]&15)<<1)|((r[4]>>3)&1); u8 e[8]; pat_make(e,g);
    if(g>=(int)font_count()||memcmp(e,r,8)) return -1; *pf=f; *pb=b; return g;
}
static void raw(int x0,int y0,int w,int h){                 // 元の画面のとおりに描き直す
    for(int y=y0;y<y0+h&&y<200;y++) for(int x=x0;x<x0+w&&x<320;x++) box(x*HS,YO[y],(x+1)*HS,YO[y+1],conv(px(x,y)));
}
static int NW_any;
static struct{ u8 c,y; } BX[512]; static int BXn;                // 書きかけの字を消した行。次の画面で元に戻す
static void hide(int c,int y,u32 b){ box(c*8*HS,YO[y],(c*8+8)*HS,YO[y+1],conv(b)); if(BXn<512){ BX[BXn].c=(u8)c; BX[BXn++].y=(u8)y; } }
static void draw_cells(void){
    memset(NW,0xff,sizeof NW); NW_any=0;
    for(int y=0;y<=192;y++) for(int c=0;c<40;c++){
        u32 f,b; int g=pattern(c*8,y,&f,&b); if(g>=0){ NW_any=1; NW[y][c].g=(u16)g; NW[y][c].fg=(u16)f; NW[y][c].bg=(u16)b; }
    }
    for(int i=0;i<BXn;i++) raw(BX[i].c*8,BX[i].y,8,1);
    BXn=0;
    // DOSBox は変わった画素しか描き直さないので、前に字を描いた所を先に元へ戻す
    for(int y=0;y<=192;y++) for(int c=0;c<40;c++) if(PV[y][c].g!=0xffff&&NW[y][c].g==0xffff) raw(c*8,y,8,8);
    for(int y=0;y<=192;y++) for(int c=0;c<40;c++){
        CELL*p=&NW[y][c]; if(p->g!=0xffff){ glyph(c*8,y,font_glyph(p->g),conv(p->fg),conv(p->bg),8,8,0); continue; }
        p=&PV[y][c]; if(p->g==0xffff) continue;
        int over=0; for(int k=1;k<8;k++){ if(y+k<=192&&NW[y+k][c].g!=0xffff) over=1; if(y>=k&&NW[y-k][c].g!=0xffff) over=1; } if(over) continue;
        u8 e[8],hole[8]; pat_make(e,p->g); int ok=0;
        for(int i=0;i<8;i++){ hole[i]=0; for(int k=0;k<8;k++){ u32 v=px(c*8+k,y+i),w=(e[i]>>(7-k))&1?p->fg:p->bg; if(v==w) ok++; else hole[i]|=0x80>>k; } }
        if(ok>=44){ NW[y][c]=*p; glyph(c*8,y,font_glyph(p->g),conv(p->fg),conv(p->bg),8,8,hole); }
        else for(int i=0;i<8;i++) if(!hole[i]) hide(c,y+i,p->bg);
    }
    memcpy(PV,NW,sizeof PV);
}
static void draw_pop(void){
    #ifndef DW_HOST
    GL_n=0;                                                  // 下に隠れる字は描かない
    #endif
    u32 bg=rgb(0,0,56),fg=rgb(255,255,255),ln=rgb(120,150,255); int o=1;
    box(0,0,OW,OH,bg);
    for(int x=6;x<314;x++){ box(x*HS,YO[5],(x+1)*HS,YO[6],ln); box(x*HS,YO[194],(x+1)*HS,YO[195],ln); }
    box(6*HS,YO[5],7*HS,YO[195],ln); box(313*HS,YO[5],314*HS,YO[195],ln); (void)o;
    for(int i=0;i<18;i++) for(int c=0;c<40;c++){ int ch=pop_char(i<16?100+i:i==16?1:23,c); if(!ch) continue; int g=font_index(ch); if(g>=0) glyph(c*8,i<16?22+i*10:i==16?9:183,font_glyph(g),fg,bg,8,8,0); }
}
#include "pics.inc"
#ifndef DW_HOST
static int CX=-1,CY,CW,CH;                                   // 前に描いたカーソルの範囲
#define CUR_RESET CX=-1
static void cursor_undo(void){ if(CX>=0) raw(CX,CY,CW,CH); CX=-1; }
static void cursor_draw(void){
    if(!g_cur||GL_on) return; const u8*s=MEM+G+g_curs; CX=g_curx; CY=g_cury; CW=2*s[0]; CH=s[1];
    for(int r=0;r<CH&&CY+r<200;r++) for(int i=0;i<CW&&CX+i<320;i++){ int c=cur_dot(i,r); if(c>=0) box((CX+i)*HS,YO[CY+r],(CX+i+1)*HS,YO[CY+r+1],conv(c)); }
}
#else
#define CUR_RESET
#endif
// CGA・Tandy の機種には字形を登録する機能がないので、設定画面（640x200 の文字モード）の漢字は出力の上に描く
static u8 TX[2000]; static int TX_on;
static void draw_config(void){
    static u8 t[2000]; u16*iv=(u16*)(MEM+0x1f*4); const u8*F=MEM+iv[1]*16+iv[0];            // 後半 128 字の 8x8 の字形（BIOS が持っている）
    #if defined(DW_TEST)&&!defined(DW_HOST)
    { static int k; if(k++<3) dbg("text %dx%d in %d mode %d",SRC_W,SRC_H,SC_INMODE,MEM[0x449]); }
    #endif
    if(!O_px||SRC_W!=640||SRC_H!=200||SC_INMODE!=0||MEM[0x449]!=3){ TX_on=0; return; }
    const u8*src=SRC_CACHE; u32 sp=SC_CPITCH;                  // 画面の絵を 1 字ずつ字形と比べて、文字コードに戻す
    for(int i=0;i<2000;i++){ u8 r[8]; const u8*q=src+i/80*8*sp+i%80*8; int any=0; for(int y=0;y<8;y++){ r[y]=0; for(int x=0;x<8;x++) if(q[y*sp+x]) r[y]|=0x80>>x; any|=r[y]; }
        t[i]=0; if(any) for(int c=0;c<127;c++) if(*(u32*)r==*(u32*)(F+c*8)&&*(u32*)(r+4)==*(u32*)(F+c*8+4)){ t[i]=(u8)(c+128); break; } }
    if(t[0]!=0xc9||t[24*80]!=0xc8){ TX_on=0; return; }
    int ow=DRAW_W,oh=DRAW_H,dif=0; if(ow<640||oh<200||ow>4096||oh>4096) return; OW=ow; OH=oh;
    int y=0,yo[201]; for(int i=0;i<=200;i++){ yo[i]=y; if(i<200) y+=ASPECT[i]; } if(y!=oh) for(int i=0;i<=200;i++) yo[i]=i*oh/200;
    for(int i=0;i<2000;i++){ if(TX_on&&TX[i]!=t[i]) dif=1; TX[i]=t[i]; } if(dif||!TX_on) SC_CLEAR=1; TX_on=1;    // 字が変わったら次は全部描き直させる
    u32 fg=rgb(170,170,170),bg=rgb(0,0,0);
    for(int i=0;i<2000;i++){ const u16*g; if(TX[i]<0x80) continue; int k=cfg_half(TX[i],&g); if(k<0) continue;
        int x0=i%80*8*ow/640,x1=(i%80+1)*8*ow/640,y0=yo[i/80*8],h=yo[i/80*8+8]-y0,w=x1-x0,gh=h>2*w?2*w:h,top=(h-gh)/2;
        for(int a=0;a<h;a++){ int gy=a<top||a>=top+gh?-1:(a-top)*16/gh; for(int b=0;b<w;b++) put(x0+b,y0+a,gy>=0&&(g[gy]>>(15-8*k-b*8/w))&1?fg:bg); } }
}
void __cdecl hk_end(const u16*cl){
    if(!cl||!O_px||SRC_W!=320||(SRC_H!=200&&SRC_H!=400)||SC_INMODE>2){ memset(PV,0xff,sizeof PV); P_on=-1; BXn=0; CUR_RESET;
        if(cl){ draw_config(); if(TX_on){ static u16 al[4]; al[1]=(u16)DRAW_H; cl=al; } }
        #if defined(DW_TEST)&&!defined(DW_HOST)
        if(cl&&O_px){ extern void test_frame(u8*,u32,int,int,int); test_frame(O_px,O_pitch,DRAW_W,DRAW_H,SC_OUTMODE); }
        #endif
        o_end(cl); return; }
    OW=DRAW_W; OH=DRAW_H; HS=OW/320; if(HS<1||OW>4096||OH>4096){ o_end(cl); return; }
    S_bpp=SC_INMODE?2:1; S_base=SRC_CACHE; int dbl=SRC_H/200; S_pitch=SC_CPITCH*dbl;   // vgaonly では同じ行が 2 回ずつ来る
    for(int skip=0;skip<2;skip++){ int a=0; for(int i=0;i<=200;i++){ YO[i]=a; if(i<200) for(int k=0;k<dbl;k++) a+=ASPECT[i*dbl+k+skip]; } if(a==OH) break; }
    #ifndef DW_HOST
    gl_begin(); cursor_undo();
    #endif
    draw_cells(); draw_pics(); if(g_pop>0) draw_pop();
    #ifndef DW_HOST
    cursor_draw();
    #endif
    #ifdef DW_TEST
    { extern void test_frame(u8*,u32,int,int,int); test_frame(O_px,O_pitch,OW,OH,SC_OUTMODE); }
    #endif
    static u16 all[4]; all[0]=0; all[1]=(u16)OH; all[2]=0; all[3]=0;
    #ifndef DW_HOST
    GL_out=GL_on; o_end(all); GL_out=0;
    #else
    o_end(all);
    #endif
}
