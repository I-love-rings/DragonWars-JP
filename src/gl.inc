// OpenGL 出力: DOSBox は 320x200 の 2 倍の絵を画面いっぱいに引き伸ばすので、そこへ描いた字は線の太さがふぞろいになる。
// 絵のほうには字の背景だけを塗り、画面を出す直前に、実際の画素の単位で字を描く
typedef struct{ short x,y; u32 c; } VTX;
typedef struct{ short x,y; const u16*g; u32 fg; u8 hole[8]; } GLY;
static GLY GL_q[1200]; static int GL_n,GL_on,GL_hooked,GL_out;
static VTX*GL_v; static int GL_vn; enum{ GL_VMAX=240000 };
static void (__cdecl*o_swap)(void); static u32*(__cdecl*p_surf)(void);
#define F(r,n,a) static r (WINAPI*n) a;
F(void,gGetIntegerv,(u32,int*)) F(void,gPushAttrib,(u32)) F(void,gPopAttrib,(void)) F(void,gPushClientAttrib,(u32)) F(void,gPopClientAttrib,(void))
F(void,gMatrixMode,(u32)) F(void,gPushMatrix,(void)) F(void,gPopMatrix,(void)) F(void,gLoadIdentity,(void)) F(void,gOrtho,(double,double,double,double,double,double))
F(void,gDisable,(u32)) F(void,gEnableClientState,(u32)) F(void,gDisableClientState,(u32)) F(void,gVertexPointer,(int,u32,int,const void*)) F(void,gColorPointer,(int,u32,int,const void*)) F(void,gDrawArrays,(u32,int,int))
#ifdef DW_TEST
F(void,gReadPixels,(int,int,int,int,u32,u32,void*))
#endif
#undef F
static int gl_load(void){
    static int st; if(st) return st>0; st=-1; HMODULE m=GetModuleHandleW(L"opengl32.dll"); if(!m) return 0;
    #define L(n) if(!(*(FARPROC*)&g##n=GetProcAddress(m,"gl" #n))) return 0;
    L(GetIntegerv) L(PushAttrib) L(PopAttrib) L(PushClientAttrib) L(PopClientAttrib) L(MatrixMode) L(PushMatrix) L(PopMatrix) L(LoadIdentity) L(Ortho)
    L(Disable) L(EnableClientState) L(DisableClientState) L(VertexPointer) L(ColorPointer) L(DrawArrays)
    #ifdef DW_TEST
    L(ReadPixels)
    #endif
    #undef L
    GL_v=VirtualAlloc(0,GL_VMAX*sizeof(VTX),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE); if(!GL_v) return 0; st=1; return 1;
}
static void quad(int x0,int y0,int x1,int y1,u32 c){
    if(GL_vn+4>GL_VMAX) return; VTX*v=GL_v+GL_vn; GL_vn+=4; c=0xff000000|((c&0xff)<<16)|(c&0xff00)|((c>>16)&0xff);
    v[0].x=v[3].x=(short)x0; v[1].x=v[2].x=(short)x1; v[0].y=v[1].y=(short)y0; v[2].y=v[3].y=(short)y1; v[0].c=v[1].c=v[2].c=v[3].c=c;
}
// カーソルの絵の i,r 番目の点の色。透明なら -1
static int cur_dot(int i,int r){
    const u8*s=MEM+G+g_curs; int c=s[2+r*s[0]+(i>>1)]; c=i&1?c&15:c>>4; if(c==6) return -1;
    return MEM[G+0x102]?c:(MEM[G+0x216b+c]>>(6-2*((g_curx+i)&3)))&3;           // CGA は 4 色の網かけにする
}
static void gl_text(void){
    int vp[4]; gGetIntegerv(0x0BA2,vp); int W=vp[2],H=vp[3]; if(W<320||H<200) return;
    double cw=W/40.0,ch=H/25.0,m=cw<ch?cw:ch; int k=(int)(m/16); double s=k&&k*16>=m*0.78?k:m/16; int th=(int)(s+0.5); if(th<1) th=1;
    int P[17]; for(int i=0;i<=16;i++) P[i]=(int)(i*s+0.5); int gw=P[15]+th; GL_vn=0;    // 整数倍にできる大きさなら整数倍。できなければ線の太さだけそろえる
    for(int n=0;n<GL_n;n++){ GLY*q=GL_q+n;
        int cx=(int)(q->x*(double)W/320+0.5),cy=(int)(q->y*(double)H/200+0.5),cr=(int)((q->x+8)*(double)W/320+0.5); int x0=cx+(int)(cw-gw+0.5)/2,y0=cy+(int)(ch-gw+0.5)/2;
        for(int y=0;y<16;y++){ u32 r=q->g[y]; if(!r) continue; u8 h=q->hole[y>>1]; if(h) for(int i=0;i<16;i++) if(h&(0x80>>(i>>1))) r&=~(0x8000u>>i);
            if(r==0xffff){ quad(cx,y0+P[y],cr,y0+P[y]+th,q->fg); continue; }           // ダッシュや罫線はすき間なくつなぐ
            for(int i=0;i<16;){ if(!(r&(0x8000u>>i))){ i++; continue; } int j=i; while(j<15&&(r&(0x8000u>>(j+1)))) j++; quad(x0+P[i],y0+P[y],x0+P[j]+th,y0+P[y]+th,q->fg); i=j+1; } } }
    if(g_cur){ const u8*s=MEM+G+g_curs; for(int r=0;r<s[1]&&g_cury+r<200;r++) for(int i=0;i<2*s[0]&&g_curx+i<320;i++){ int c=cur_dot(i,r); if(c<0) continue;
        int x=g_curx+i,y=g_cury+r; quad((x*W+160)/320,(y*H+100)/200,((x+1)*W+160)/320,((y+1)*H+100)/200,conv(c)); } }
    if(!GL_vn) return;
    gPushAttrib(0xfffff); gPushClientAttrib(2);
    static const u16 off[]={0x0DE1,0x0BE2,0x0BC0,0x0B71,0x0B50,0x0B44,0x0C11}; for(int i=0;i<7;i++) gDisable(off[i]);
    gMatrixMode(0x1701); gPushMatrix(); gLoadIdentity(); gOrtho(0,W,H,0,-1,1); gMatrixMode(0x1700); gPushMatrix(); gLoadIdentity();
    gDisableClientState(0x8078); gEnableClientState(0x8074); gEnableClientState(0x8076); gVertexPointer(2,0x1402,sizeof(VTX),&GL_v->x); gColorPointer(4,0x1401,sizeof(VTX),&GL_v->c);
    gDrawArrays(7,0,GL_vn);
    gMatrixMode(0x1700); gPopMatrix(); gMatrixMode(0x1701); gPopMatrix(); gPopClientAttrib(); gPopAttrib();
}
static void __cdecl hk_swap(void){
    if(GL_out){ if(GL_n||g_cur) gl_text();
        #ifdef DW_TEST
        { extern void test_frame(u8*,u32,int,int,int); static u8*b; int vp[4]; gGetIntegerv(0x0BA2,vp); if(!b) b=VirtualAlloc(0,2600*1600*4,MEM_COMMIT,PAGE_READWRITE);
          if(vp[2]<=2600&&vp[3]<=1600){ gReadPixels(vp[0],vp[1],vp[2],vp[3],0x80E1,0x1401,b); test_frame(b+(vp[3]-1)*vp[2]*4,(u32)(-vp[2]*4),vp[2],vp[3],3); } }
        #endif
    }
    o_swap();
}
// DOSBox.exe が使う SDL_GL_SwapBuffers の呼び出し先を差し替える
void gl_hook(void){
    u8*b=(u8*)GetModuleHandleW(0); IMAGE_NT_HEADERS*nt=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);
    HMODULE m=GetModuleHandleW(L"SDL.dll"); u32 r=nt->OptionalHeader.DataDirectory[1].VirtualAddress; if(!m||!r) return;
    FARPROC f=GetProcAddress(m,"SDL_GL_SwapBuffers"); *(FARPROC*)&p_surf=GetProcAddress(m,"SDL_GetVideoSurface"); if(!f||!p_surf) return;
    for(IMAGE_IMPORT_DESCRIPTOR*d=(void*)(b+r);d->Name;d++){ if(lstrcmpiA((char*)b+d->Name,"SDL.dll")) continue;
        for(u32*t=(u32*)(b+d->FirstThunk);*t;t++) if(*t==(u32)f){ DWORD o; if(!VirtualProtect(t,4,PAGE_READWRITE,&o)) return; *(FARPROC*)&o_swap=f; *t=(u32)hk_swap; VirtualProtect(t,4,o,&o); GL_hooked=1; return; } }
}
static void gl_begin(void){ GL_n=0; u32*s; GL_on=GL_hooked&&SC_OUTMODE==3&&(s=p_surf())&&(*s&2)&&gl_load(); }
