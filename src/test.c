#ifdef DW_TEST
// 試験用: dwjp_keys.txt の手順どおりにキーを BIOS のバッファへ入れ、画面を dwjp_shot_*.raw に書く
#include "dw.h"
static u8*S; static u8 SR[64000]; static int SW,SH; static char*K; static DWORD until; static int n_frames;
void test_frame(u8*p,u32 pitch,int w,int h,int om){
    if(!S) S=VirtualAlloc(0,2600*1600*4,MEM_COMMIT,PAGE_READWRITE); if(w>2600||h>1600) return; SW=w; SH=h; n_frames++; memcpy(SR,SRC_CACHE,64000);
    for(int y=0;y<h;y++) for(int x=0;x<w;x++){ u32 v; if(om==3) v=((u32*)(p+y*pitch))[x]&0xffffff; else if(om==2){ u32 c=((u16*)(p+y*pitch))[x]; v=((c&0xf800)<<8)|((c&0x7e0)<<5)|((c&0x1f)<<3); } else v=p[y*pitch+x]*0x10101; ((u32*)S)[y*w+x]=v; }
}
static int nx(void){ int v=0; while(*K==' ') K++; if(K[0]=='0'&&K[1]=='x'){ K+=2; for(;;K++){ int c=*K|32; if(c>='0'&&c<='9') v=v*16+c-'0'; else if(c>='a'&&c<='f') v=v*16+c-'a'+10; else break; } } else while(*K>='0'&&*K<='9') v=v*10+*K++-'0'; return v; }
char g_last[900];                                            // 最近出た英文
static int tele; static u32 rs=1; static int R(int n){ rs=rs*1103515245+12345; return (rs>>16)%n; }
static int bot(void){                                        // 出ている文を見て適当なキーを選ぶ
    static int same; if(!g_last[0]) same++; else same=0;
    if(tele&&same>8&&same%9==0){ MEM[G+0x3860]=(u8)R(tele); MEM[G+0x3861]=(u8)R(tele); return 0x4800; }
    if(same>14&&same%15<4){ static const u16 X[]={0x011b,0x3920,0x3920,0x1579,0x316e,0x4800,0x1e61,0x3062,0x0231,0x4d00}; if(!R(3)) return X[R(10)]; }
    static const char*const P[]={"Use these commands","Attack style",", choose:","Will the party","Which","What","Who ","Yes|","Press","continue","to exit"};
    int best=-1,at=-1; for(int i=0;i<11;i++){ const char*q=g_last,*z=0; while((q=strstr(q,P[i]))) z=q++; if(z&&z-g_last>at){ at=z-g_last; best=i; } }
    if(best==10){ int b2=-1,a2=-1; for(int i=0;i<8;i++){ const char*q=g_last,*z=0; while((q=strstr(q,P[i]))) z=q++; if(z&&z-g_last>a2){ a2=z-g_last; b2=i; } } if(b2>=0&&at-a2<260&&R(5)) best=b2; }

    switch(best){
    case 0: return 0x1579; case 1: return R(4)?0x1e61:0x326d;
    case 2: return strstr(g_last+at,"Cast")&&R(2)?0x2e63:R(5)?0x1e61:0x2064;
    case 3: return R(4)?0x2166:0x1e61;
    case 4: case 5: case 6: { static const u16 N[]={0x1e61,0x3062,0x2e63,0x0231,0x0332,0x011b}; return N[R(6)]; }
    case 7: return R(4)?0x1579:0x316e; case 8: case 9: case 10: return 0x011b; }
    static const u16 W[]={0x4800,0x4800,0x4800,0x4800,0x4800,0x4d00,0x4b00,0x3920}; return W[R(8)];
}
static void shot(int i){ WCHAR nm[40],p[MAX_PATH]; wsprintfW(nm,L"dwjp_shot_%03d_%dx%d.raw",i,SW,SH); path_of(p,nm); HANDLE h=CreateFileW(p,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0); DWORD w; if(S) WriteFile(h,S,SW*SH*4,&w,0); CloseHandle(h); wsprintfW(nm,L"dwjp_src_%03d.raw",i); path_of(p,nm); h=CreateFileW(p,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0); WriteFile(h,SR,64000,&w,0); CloseHandle(h); dbg("shot %d frames %d",i,n_frames); }
void test_poll(u8*mem){
    static int bn,bm; if(bn>0&&GetTickCount()>=until){ bn--; if(MEM[G+0x382b]==0xa1){ *(u16*)(MEM+G+0x3846)=(u16)(R(160)*2); MEM[G+0x3848]=(u8)R(200); } if(bn%12==0) shot(100+bn/12); int v=bot(); g_last[0]=0; u8*b=mem+0x400; u16*hd=(u16*)(b+0x1a),*tl=(u16*)(b+0x1c); if(*hd==*tl){ *(u16*)(b+*tl)=(u16)v; *tl+=2; if(*tl>=0x3e) *tl=0x1e; } until=GetTickCount()+bm; return; }
    if(!K){ u32 l; K=(char*)read_file(L"dwjp_keys.txt",&l); if(!K) K=""; until=GetTickCount()+1500; }
    if(!*K||GetTickCount()<until) return;
    char c=*K++; 
    if(c=='k'){ int v=nx(); u8*b=mem+0x400; u16*tl=(u16*)(b+0x1c); *(u16*)(b+*tl)=(u16)v; *tl+=2; if(*tl>=0x3e) *tl=0x1e; until=GetTickCount()+nx(); }
    else if(c=='w') until=GetTickCount()+nx();
    else if(c=='s') shot(nx());
    else if(c=='p') g_pop=-nx();
    else if(c=='i'){ char t[40]; int n=0; K++; while(*K&&*K!='\n'&&n<39) t[n++]=*K++; t[n]=0; if(strstr(g_last,t)) while(*K&&!(K[0]=='\n'&&K[1]=='z')) K++; }   // その文が出ていたら z の行まで飛ばす
    else if(c=='t') tele=nx();
    else if(c=='e'){ int a=nx(); while(*K==' ') MEM[G+a++]=(u8)nx(); }
    else if(c=='b'){ bn=nx(); bm=nx(); rs=nx(); }
    else if(c=='m'){ WCHAR p[MAX_PATH]; path_of(p,L"dwjp_mem.bin"); HANDLE h=CreateFileW(p,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0); DWORD w; WriteFile(h,mem,0xa0000,&w,0); CloseHandle(h); }
    else if(c=='q'){ dbg("quit"); ExitProcess(0); }
    while(*K&&*K!='\n') K++; if(*K) K++;
}
#endif
