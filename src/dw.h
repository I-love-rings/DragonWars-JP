#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
// ---- DOSBox 0.74-2.1（GOG）の変数
#ifdef DW_HOST                       // DOSBox なしの試験では番地をずらす
extern u32 g_off;
#define AD(a) ((a)+g_off)
#else
#define AD(a) (a)
#endif
#define R32(a) (*(volatile u32*)AD(a))
#define R16(a) (*(volatile u16*)AD(a))
#define R8(a)  (*(volatile u8*)AD(a))
#define EAX 0x75B1E0
#define ECX 0x75B1E4
#define EDX 0x75B1E8
#define EBX 0x75B1EC
#define EBP 0x75B1F4
#define ESI 0x75B1F8
#define EIP 0x75B200
#define FLG 0x75B204
#define SCS 0x75B102
#define MEM (*(u8*volatile*)AD(0x1D4A380))
#define CBH ((void*volatile*)AD(0x75B460))
#define CB_ILLEGAL ((void*)0x415E30)
#define SRC_W R32(0x1EF1670)
#define SRC_H R32(0x1EF1678)
#define SRC_BPP R32(0x1EF167C)
#define RS_SIZE R32(0x1EF16B4)
#define SC_INMODE R32(0x1EF16B8)
#define SC_OUTMODE R32(0x1EF16BC)
#define SC_CLEAR R8(0x1EF16C4)
#define SC_CPITCH R32(0x1EF16E4)
#define PAL_RGB ((u8*)AD(0x1EF16F8))
#define PAL_LUT32 ((u32*)AD(0x1EF1AF8))
#define PAL_LUT16 ((u16*)AD(0x1EF1AF8))
#define SRC_CACHE ((u8*)AD(0x1EFB9A0))
#define ASPECT ((u8*)AD(0x23FC1C0))
#define DRAW_W R32(0x1EF2338)
#define DRAW_H R32(0x1EF233C)
// ---- 内部の文字: 普通は Unicode。0xE000+x はホットキー x、1 は消してよい空白、0x20 は必ず残す空白
#define HK 0xE000
#define SOFT 1
extern int g_active; extern HMODULE g_self;
extern u32 (__cdecl*o_int21)(void); extern u8 (__cdecl*o_start)(u8**,u32*); extern void (__cdecl*o_end)(const u16*);
void path_of(WCHAR*,const WCHAR*); u8*read_file(const WCHAR*,u32*);
int font_load(void); int font_index(u32 c); const u16*font_glyph(int g);
int text_load(void); void para_load(void);
int wrap(const u16*s,int n,int width);          // s から 1 行に入る字数
u32 __cdecl hk_int21(void); u8 __cdecl hk_start(u8**,u32*); void __cdecl hk_end(const u16*);
// 段落の表示
extern int g_pop; void pop_open(int n); int pop_key(int ascii,int scan); int pop_char(int row,int col);
void pat_make(u8*p,int g); void gl_hook(void);
extern u32 G; extern int g_cur,g_curx,g_cury; extern u32 g_curs;      // マウスカーソル
int cfg_half(int ch,const u16**g);      // 設定画面の文字コード → 漢字の字形と左右（0/1）。漢字でなければ -1
// 絵の中の文字
#ifdef DW_TEST
void dbg(const char*f,...); void dbgw(const char*t,const u16*s,int n);
#else
#define dbg(...) ((void)0)
#define dbgw(...) ((void)0)
#endif
