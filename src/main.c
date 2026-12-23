// Dragon Wars 日本語化パッチ（PC 版 GOG、DOSBox 0.74-2.1 用の winmm.dll）
#include "dw.h"
#include <stdarg.h>

HMODULE g_self;
int g_active;              // DOSBox の版が合っていて、差し替えを入れた
static HMODULE g_real;
FARPROC g_fn[256];

#define X(i,o,n) {o,n},
static const struct{WORD ord;const char*name;} EXPS[]={
#include "exports.inc"
};
#undef X
__declspec(noinline) void __cdecl load_real(void){
    if(g_real) return;
    WCHAR p[MAX_PATH]; UINT n=GetSystemDirectoryW(p,MAX_PATH-16); lstrcpyW(p+n,L"\\winmm.dll");
    HMODULE m=LoadLibraryW(p);
    for(int i=0;i<(int)(sizeof EXPS/sizeof*EXPS);i++){
        FARPROC f=m?GetProcAddress(m,EXPS[i].name?EXPS[i].name:(LPCSTR)(ULONG_PTR)EXPS[i].ord):0;
        g_fn[i]=f;
    }
    g_real=m?m:(HMODULE)1;
}
// 転送。レジスタとスタックに触らずに本物へ飛ぶ
#define X(i,o,n) __attribute__((naked)) void fwd_##i(void){ __asm__ volatile( \
    "cmpl $0,_g_fn+4*" #i "\n jne 1f\n pushal\n call _load_real\n popal\n1: jmp *_g_fn+4*" #i "\n"); }
#include "exports.inc"
#undef X

#ifdef DW_TEST
void dbg(const char*f,...){
    static HANDLE h; char b[1200]; va_list a; DWORD w;
    if(!h){ WCHAR p[MAX_PATH]; path_of(p,L"dwjp_log.txt"); h=CreateFileW(p,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,0,0); }
    va_start(a,f); int n=wvsprintfA(b,f,a); va_end(a); WriteFile(h,b,n,&w,0); WriteFile(h,"\r\n",2,&w,0);
}
void dbgw(const char*t,const u16*s,int n){
    char b[4000]; int k=WideCharToMultiByte(CP_UTF8,0,(LPCWCH)s,n>1000?1000:n,b,sizeof b-1,0,0); b[k]=0;
    for(int i=0;i<k;i++) if(b[i]=='\n') b[i]='|';
    char o[1000]; b[900]=0; wsprintfA(o,"%s %s",t,b); dbg("%s",o);
}
#endif

void path_of(WCHAR*o,const WCHAR*name){
    int n=GetModuleFileNameW(g_self,o,MAX_PATH-32); while(n>0&&o[n-1]!='\\') n--; lstrcpyW(o+n,name);
}
u8*read_file(const WCHAR*name,u32*len){
    WCHAR p[MAX_PATH]; path_of(p,name);
    HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0); if(h==INVALID_HANDLE_VALUE) return 0;
    u32 n=GetFileSize(h,0); if(n>16u<<20){ CloseHandle(h); return 0; }
    u8*b=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,n+4); DWORD r=0; ReadFile(h,b,n,&r,0); CloseHandle(h); *len=r; return b;
}

// 先頭 n バイト（番地に依存しない命令だけ）を退避して横取りする
static void*detour(u32 at,void*to,int n){
    u8*t=VirtualAlloc(0,64,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE); if(!t) return 0;
    memcpy(t,(void*)at,n); t[n]=0xe9; *(u32*)(t+n+1)=at+n-(u32)(t+n+5);
    DWORD o; if(!VirtualProtect((void*)at,n,PAGE_EXECUTE_READWRITE,&o)) return 0;
    u8*p=(u8*)at; p[0]=0xe9; *(u32*)(p+1)=(u32)to-(at+5); for(int i=5;i<n;i++) p[i]=0x90;
    VirtualProtect((void*)at,n,o,&o); FlushInstructionCache(GetCurrentProcess(),(void*)at,n); return t;
}
static int same(u32 a,const char*b,int n){ return !IsBadReadPtr((void*)a,n)&&!memcmp((void*)a,b,n); }
u32 (__cdecl*o_int21)(void); u8 (__cdecl*o_start)(u8**,u32*); void (__cdecl*o_end)(const u16*);

static void init(void){
    u8*b=(u8*)GetModuleHandleW(0); if((u32)b!=0x400000) return;
    IMAGE_NT_HEADERS*nt=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);
    if(nt->FileHeader.TimeDateStamp!=1551295748) return;     // 知っている DOSBox だけに入れる
    if(!same(0x4B2350,"\x81\xec\xcc\x06\x00\x00\x0f\xb6\x0d\xe1\xb1\x75",12)) return;
    if(!same(0x51FEE0,"\x83\xec\x1c\x80\x3d\x31\x23\xef\x01\x00\x89\x74",12)) return;
    if(!same(0x520390,"\x83\xec\x4c\x80\x3d\x32\x23\xef\x01\x00\x89\x6c",12)) return;
    if(!font_load()||!text_load()) return;
    para_load();
    o_int21=detour(0x4B2350,hk_int21,6);
    o_start=detour(0x51FEE0,hk_start,10);
    o_end=detour(0x520390,hk_end,10);
    g_active=o_int21&&o_start&&o_end; if(g_active) gl_hook();
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD r,LPVOID x){
    if(r==DLL_PROCESS_ATTACH){ g_self=h; DisableThreadLibraryCalls(h); init(); }
    return TRUE;
}
