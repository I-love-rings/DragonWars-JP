// 訳文の読込、英文の組み立てと訳、DOS 側に入れた呼び出しの処理
#include "dw.h"

// ---- 訳文
typedef struct{ u32 h; u32 off; u16 len; u8 kind; } ENT;     // kind: '=' '&'(敵) '@'(仲間)
#define HN 8192
static ENT T[HN]; static u16*W; static u32 Wn,Wcap;
typedef struct{ const u16*p; int pn; const u16*j; int jn; int top; } RULE;
static RULE RU[256]; static int RUn;
static u32 fnv(const u8*s,int n){ u32 h=0x811c9dc5; while(n--) h=(h^*s++)*0x01000193; return h; }
static int hexv(int c){ return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1; }
static int unesc(const u16*s,int n,u16*o){                   // \n と {X} を内部の形にする
    int k=0; for(int i=0;i<n;i++){
        if(s[i]=='\\'&&i+1<n&&s[i+1]=='n'){ o[k++]='\n'; i++; }
        else if(s[i]=='{'&&i+2<n&&s[i+2]=='}'&&s[i+1]<0x7f){ o[k++]=HK+s[i+1]; i+=2; }
        else if(s[i]==0x3000) o[k++]=0x20;
        else o[k++]=s[i];
    } return k;
}
static u16*load_utf8(const WCHAR*name,int*n){
    u32 l; u8*b=read_file(name,&l); if(!b) return 0; u8*s=b; if(l>=3&&s[0]==0xef&&s[1]==0xbb&&s[2]==0xbf) s+=3,l-=3;
    u16*w=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,2*l+4);
    *n=MultiByteToWideChar(CP_UTF8,0,(char*)s,l,(WCHAR*)w,l+1); HeapFree(GetProcessHeap(),0,b); return w;
}
int text_load(void){
    int n; u16*t=load_utf8(L"dwjp_text.txt",&n); if(!t) return 0;
    W=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,2*n+4); Wcap=n; int cnt=0;
    for(int i=0;i<n;){
        int e=i; while(e<n&&t[e]!='\n') e++; int z=e; while(z>i&&t[z-1]=='\r') z--;
        const u16*s=t+i; int L=z-i; i=e+1;
        if(L<3||s[0]==';') continue;
        if((s[0]=='*'||s[0]=='-')&&s[1]==':'){
            int q=2; while(q<L&&s[q]!='=') q++; if(q>=L||RUn>=256) continue;
            RULE*r=RU+RUn++; r->top=s[0]=='*'; r->p=W+Wn; r->pn=q-2; memcpy(W+Wn,s+2,2*(q-2)); Wn+=q-2;
            r->j=W+Wn; r->jn=unesc(s+q+1,L-q-1,W+Wn); Wn+=r->jn; continue;
        }
        if(L<9||!(s[8]=='='||s[8]=='&'||s[8]=='@')) continue;
        u32 h=0; int k; for(k=0;k<8;k++){ int v=hexv(s[k]); if(v<0) break; h=h*16+v; } if(k<8) continue;
        int len=unesc(s+9,L-9,W+Wn); u32 x=h&(HN-1); while(T[x].kind&&T[x].h!=h) x=(x+1)&(HN-1);
        if(cnt>=HN-64) break;
        if(!T[x].kind) cnt++;
        T[x].h=h; T[x].off=Wn; T[x].len=(u16)len; T[x].kind=(u8)s[8]; Wn+=len;
    }
    HeapFree(GetProcessHeap(),0,t); return cnt>0;
}
static ENT*findh(u32 h){ u32 x=h&(HN-1); while(T[x].kind){ if(T[x].h==h) return T+x; x=(x+1)&(HN-1); } return 0; }
static ENT*find(const u8*s,int n){ return findh(fnv(s,n)); }
static ENT*findwho(const u8*s,int n){ u8 b[80]; if(n>70) return 0; b[0]='@'; memcpy(b+1,s,n); return find(b,n+1); }   // 仲間の名前は「@名前」で引く

// ---- 段落集
static u16*PT; static int PTn; static struct{ int s,e; } PI[256];
int g_pop; static int P_line[400],P_ln,P_page; static int P_len[400];
#define PW 36
#define PH 16
void para_load(void){
    PT=load_utf8(L"dwjp_paragraphs.txt",&PTn); if(!PT) return; int cur=0;
    for(int i=0;i<PTn;){
        int e=i; while(e<PTn&&PT[e]!='\n') e++; int z=e; while(z>i&&PT[z-1]=='\r') z--;
        int k=i+1,v=0; if(PT[i]=='['){ while(k<z&&PT[k]>='0'&&PT[k]<='9') v=v*10+PT[k++]-'0'; }
        if(PT[i]=='['&&k==z-1&&PT[k]==']'&&v>0&&v<256){ if(cur) PI[cur].e=i; cur=v; PI[v].s=e+1; PI[v].e=PTn; }
        i=e+1;
    }
}
void pop_open(int n){
    if(n<1||n>255||!PT||PI[n].e<=PI[n].s) return;
    P_ln=0; P_page=0; int i=PI[n].s,E=PI[n].e; while(E>i&&PT[E-1]<=' ') E--;
    while(i<E&&P_ln<400){
        int e=i; while(e<E&&PT[e]!='\n'&&PT[e]!='\r') e++;
        if(e==i){ if(PT[i]=='\n'&&i>PI[n].s&&PT[i-1]=='\n'){ P_line[P_ln]=i; P_len[P_ln++]=0; } i++; continue; }
        while(i<e&&P_ln<400){ int k=wrap(PT+i,e-i,PW); P_line[P_ln]=i; P_len[P_ln++]=k; i+=k; }
    }
    g_pop=n; SC_CLEAR=1; dbg("popup %d lines %d",n,P_ln);
}
int pop_key(int a,int sc){
    int np=(P_ln+PH-1)/PH;
    if(a==27) g_pop=0;
    else if(sc==0x48||sc==0x49||sc==0x4b||a==8){ if(P_page>0) P_page--; }
    else if(P_page+1<np) P_page++;
    else if(sc!=0x50&&sc!=0x51&&sc!=0x4d) g_pop=0;
    SC_CLEAR=1; return 0;
}
int pop_char(int r,int c){                                   // 1=題、23=操作の案内、100〜=本文の行（0=空白）
    static const WCHAR F1[]=L"スペースキーかEscキーで閉じる",F2[]=L"スペース:次のページ　↑:前のページ　Esc:閉じる";
    int np=(P_ln+PH-1)/PH;
    if(r==1){ WCHAR b[40]; int n=np>1?wsprintfW(b,L"――　段落%d（%d/%d）　――",g_pop,P_page+1,np):wsprintfW(b,L"――　段落%d　――",g_pop); c-=(40-n)/2; return c>=0&&c<n&&b[c]!=0x3000?b[c]:0; }
    if(r==23){ const WCHAR*b=P_page+1<np||P_page?F2:F1; int n=lstrlenW(b); c-=(40-n)/2; return c>=0&&c<n&&b[c]!=0x3000?b[c]:0; }
    r-=100; c-=2; if(r<0||r>=PH||c<0||c>=PW) return 0; r+=P_page*PH;
    if(r>=P_ln||c>=P_len[r]) return 0; int x=PT[P_line[r]+c]; return x==0x3000||x==' '?0:x;
}

// ---- 折り返し（禁則つき）
static int in(const WCHAR*s,u16 c){ for(;*s;s++) if(*s==c) return 1; return 0; }
static int nohead(u16 c){ return in(L"、。，．・：；？！゛゜ヽヾゝゞ々ー）〕］｝〉》」』】…―ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ),.!?:;'%",c); }
static int notail(u16 c){ return in(L"（〔［｛〈《「『【(",c); }
static int run(u16 c){ return (c>' '&&c<0x7f)||(c>HK&&c<HK+0x7f); }
int wrap(const u16*s,int n,int w){
    if(n<=w) return n;
    if(w<=0) return 0;
    int b=w; while(b>0&&(nohead(s[b])||notail(s[b-1])||(run(s[b])&&run(s[b-1])))) b--;
    return b>0?b:w;
}

// ---- ゲームの中のデータ
u32 G;                                                // ゲームのセグメントの物理番地
#define g8(a) (MEM[G+(a)])
#define g16(a) (*(u16*)(MEM+G+(a)))
static int cbStr,cbAsc,cbFlush,cbNext,cbAppend,cbGlyph,cbNameLen,cbKey,cbTitle,cbCfg,cbCurOn,cbCurOff;

// 5 ビット圧縮文字列の復号。英文（{X} つき）を o に入れ、次の位置を返す
static int decode(u32 seg,u32 p,u8*o,int cap_,int*on,int*hot){
    int n=0,up=0,first=1; u32 cur=0,bits=0; *hot=0;
    #define GET(k) ({ int v=0; for(int q=0;q<(k);q++){ if(!bits){ cur=MEM[(seg<<4)+(p&0xffff)]; p++; bits=8; } bits--; v=v*2+((cur>>bits)&1);} v; })
    while(n<cap_-4){
        int c=GET(5); if(!c) break;
        if(c==30){ up=1; continue; }
        if(c==31) c=GET(6)+30;
        int ch=g8(0x1d29+c); if(up&&ch>=0xe1&&ch<=0xfa) ch&=0xdf; up=0;
        if(!ch) break;
        if(first){ first=0; if(!(g8(0x3868)&0x80)){ g8(0x3868)=(u8)(ch|0x80); *hot=ch&0x7f; } }
        if(ch==0x8d) o[n++]='\n'; else if(ch&0x80) o[n++]=ch&0x7f; else { o[n++]='{'; o[n++]=(u8)ch; o[n++]='}'; }
    }
    *on=n; return p&0xffff;
}

// ---- 1 行ぶんの組み立て
typedef struct{ int es,ee,js,je; u8 k; } TOK;                // k: 0=文 1=1 文字ずつ 2=敵の名前
static u8 E[8192]; static u16 J[8192]; static TOK K[1024]; static int En,Jn,Kn;
static u16 Q[4096]; static int Qn,Qi; static int direct,partial; static int pend; static u16 TI[16];
static u16 LN[8192];

static void reset(void){ En=Jn=Kn=0; }
// / と \ の切替えを今の単複に合わせて外す
static int expand8(const u8*s,int n,u8*o){ int k=0,on=1,m=0; int fl=g8(0x3869)!=0;
    for(int i=0;i<n;i++){ int c=s[i]; if(c=='/'||c=='\\'){ if(m==c){ m=0; on=1; } else { m=c; on=(c=='/')^fl; } continue; }
        if(on){ if(c=='{'){ o[k++]=s[i+1]; i+=2; } else o[k++]=(u8)c; } else if(c=='{') i+=2; } return k; }
static int expand16(const u16*s,int n,u16*o){ int k=0,on=1,m=0; int fl=g8(0x3869)!=0;
    for(int i=0;i<n;i++){ int c=s[i]; if(c=='/'||c=='\\'){ if(m==c){ m=0; on=1; } else { m=c; on=(c=='/')^fl; } continue; } if(on) o[k++]=(u16)c; } return k; }
static int markers(const u8*s,int n){ while(n--){ if(*s=='/'||*s=='\\') return 1; s++; } return 0; }
// 英文 1 つを訳す。訳がなければ英文のまま
static int xlat0(const u8*e,int n,int asc,int hot,u16*o,int*kind){
    ENT*t=asc==2?findwho(e,n):find(e,n); if(!t&&asc!=2) t=findwho(e,n);       // 酒場で仲間を募るときの名前
    int k=0; *kind=t&&t->kind=='&'?2:0;
    if(t){
        if(hot) o[k++]=(u16)(HK+hot);
        if(!asc&&markers(e,n)) k+=expand16(W+t->off,t->len,o+k); else { memcpy(o+k,W+t->off,2*t->len); k+=t->len; }
    } else {
        u8 b[4096]; int m=asc?n:expand8(e,n,b); const u8*s=asc?e:b;
        if(asc) for(int i=0;i<m;i++) o[k++]=s[i];
        else { int up=1; // ホットキーを保って英文を出す
            for(int i=0;i<n;i++) if(e[i]=='{') up=0;
            if(up) for(int i=0;i<m;i++) o[k++]=(u16)(!i&&hot?HK+s[i]:s[i]);
            else { u16 w[4096]; int q=0; for(int i=0;i<n;i++) if(e[i]=='{'){ w[q++]=HK+e[i+1]; i+=2; } else w[q++]=e[i]; k=expand16(w,q,o); }
        }
        #ifdef DW_TEST
        if(n>1&&asc!=2){ u8 z[300]; int q=n<290?n:290; memcpy(z,e,q); z[q]=0; dbg("NOTRANS %s",z); }
        #endif
    }
    return k;
}
// 「B」と日本語が直につながると読みにくいので「B）」にする（ESC のように続く英字はそのまま）
static int xlat(const u8*e,int n,int asc,int hot,u16*o,int*kind){
    static u16 w[4400]; int m=xlat0(e,n,asc,hot,w,kind),k=0;
    for(int i=0;i<m;i++){ o[k++]=w[i]; if(w[i]>=HK&&w[i]<HK+0x80&&i+1<m&&w[i+1]>0x7f&&!(w[i+1]>=HK&&w[i+1]<HK+0x80)&&w[i+1]!=L'）'&&!(i&&w[i-1]>=HK&&w[i-1]<HK+0x80)) o[k++]=L'）'; }
    return k;
}
static void add(const u8*e,int n,int asc,int hot){
    if(En+n+8>(int)sizeof E||Jn+n+1200>(int)(sizeof J/2)||Kn>1000) reset();
    TOK*t=K+Kn++; t->es=En; t->js=Jn; int kd; Jn+=xlat(e,n,asc,hot,J+Jn,&kd);
    if(asc){ memcpy(E+En,e,n); En+=n; } else En+=expand8(e,n,E+En);
    t->ee=En; t->je=Jn; t->k=(u8)kd;
}
static void addch(int al){
    if(Kn&&K[Kn-1].k==1&&K[Kn-1].ee==En){} else { TOK*t=K+Kn++; t->k=1; t->es=En; t->js=Jn; }
    int c=al&0x7f; if(al==0x8d) c='\n';
    E[En++]=(u8)(c=='`'?' ':c); J[Jn++]=(u16)(c=='`'?0x20:c==' '?SOFT:!(al&0x80)&&c>' '?HK+c:c);
    TOK*t=K+Kn-1; t->ee=En; t->je=Jn;
    if(En>=(int)sizeof E-64||Kn>1000) partial=2;
}

// ---- ひな型の照合
typedef struct{ int s[10],e[10],n; } CAP;
static int isd(int c){ return c>='0'&&c<='9'; }
static int mt(const u16*p,int pn,int i,int z,CAP*c,int br){
    while(pn){
        int ch=*p;
        if(ch=='*'){ int k=-1; if(!br){ k=c->n; if(k>=9) return 0; c->n++; }
            for(int q=i;q<=z;q++){ if(k>=0){ c->s[k]=i; c->e[k]=q; } CAP d=*c; if(mt(p+1,pn-1,q,z,c,br)) return 1; *c=d; if(q<z&&E[q]=='\n') return 0; } return 0; }
        if(ch=='@'){ int q=i; while(q<z&&isd(E[q])) q++; if(q==i) return 0; if(!br){ if(c->n>=9) return 0; c->s[c->n]=i; c->e[c->n++]=q; } i=q; p++; pn--; continue; }
        if(ch=='#'){ if(i<z&&E[i]=='s') i++; p++; pn--; continue; }
        if(ch=='['){ br=c->n+1; if(c->n>=9) return 0; c->s[c->n]=i; c->e[c->n++]=i; p++; pn--; continue; }
        if(ch==']'){ c->e[br-1]=i; br=0; p++; pn--; continue; }
        if(i>=z||E[i]!=ch) return 0;
        i++; p++; pn--;
    }
    return i==z;
}
static int range(int s,int e,int depth,u16*o,int cap_);
static int rules(int s,int e,int depth,u16*o,int cap_){
    for(int r=0;r<RUn;r++){ if(!depth&&!RU[r].top) continue; CAP c; c.n=0;
        if(!mt(RU[r].p,RU[r].pn,s,e,&c,0)) continue;
        int k=0; for(int i=0;i<RU[r].jn&&k<cap_;i++){ int ch=RU[r].j[i];
            if(ch=='%'&&i+1<RU[r].jn&&RU[r].j[i+1]>='1'&&RU[r].j[i+1]<='9'){ int q=RU[r].j[++i]-'1'; if(q<c.n) k+=range(c.s[q],c.e[q],depth+1,o+k,cap_-k); }
            else o[k++]=(u16)ch; }
        return k; }
    return -1;
}
static int range(int s,int e,int depth,u16*o,int cap_){
    while(s<e&&E[s]==' '&&depth<9) s++;                       // 9 はひな型なしの出力。桁そろえの空白を残す
    while(e>s&&E[e-1]==' '&&depth<9) e--;
    if(depth&&depth<9){                                      // 冠詞を外す（1 つの訳文の途中は切らない）
        static const char*const AR[]={"a ","an ","the ","The "}; for(int i=0;i<4;i++){ int n=lstrlenA(AR[i]); if(e-s<=n||memcmp(E+s,AR[i],n)) continue;
            int cut=0; for(int q=0;q<Kn;q++) if(K[q].k!=1&&K[q].es<s+n&&K[q].ee>s+n) cut=1; if(!cut) s+=n; break; } }
    if(s>=e||cap_<8) return 0;
    if(depth<5){ int k=rules(s,e,depth,o,cap_); if(k>=0) return k; }
    int k=0;
    for(int i=0;i<Kn;i++){ TOK*t=K+i; if(t->ee<=s||t->es>=e) continue;
        int js=t->js,je=t->je;
        int cut=0; for(int q=t->es;q<s&&q<t->ee;q++) cut|=E[q]!=' '; for(int q=e;q<t->ee;q++) cut|=E[q]!=' '; // 端の空白だけなら全体を使う
        if((t->es<s||t->ee>e)&&(cut||t->k==1)){
            if(t->k==1){ if(t->es<s) js+=s-t->es; if(t->ee>e) je-=t->ee-e; }
            else { for(int q=t->es<s?s:t->es;q<e&&q<t->ee&&k<cap_;q++) o[k++]=E[q]; continue; } }
        if(t->k==2){ // 「3 Goblins」→「ゴブリン3体」
            int q=k; if(q&&o[q-1]==SOFT) q--; int d=q; while(d&&isd(o[d-1])) d--;
            if(d<q&&!(d&&run(o[d-1]))){ u16 num[12]; int m=q-d; if(m<10){ memcpy(num,o+d,2*m); k=d; for(int a=js;a<je&&k<cap_;a++) o[k++]=J[a]; memcpy(o+k,num,2*m); k+=m; o[k++]=L'体'; continue; } }
        }
        for(int a=js;a<je&&k<cap_;a++) o[k++]=J[a];
    }
    return k;
}
static int wide(int c){ return c>0x7f&&!(c>=HK&&c<HK+0x80); }
// 消してよい空白と、日本語に続く記号を整える
static int tidy(u16*s,int n){
    int k=0; for(int i=0;i<n;i++){ int c=s[i];
        if(c==SOFT){ int a=k?s[k-1]:'\n',b=i+1<n?s[i+1]:'\n'; if(b==SOFT) { s[k++]=' '; continue; } if(wide(a)||wide(b)||a=='\n'||b=='\n') continue; c=' '; }
        if(k&&wide(s[k-1])){ int a=s[k-1]; if(c=='.'){ if(a==L'。'||a==L'！'||a==L'？'||a==L'…') continue; c=L'。'; } else if(c==',') c=L'、'; }
        if(c==L'。'&&k&&(s[k-1]==L'。'||s[k-1]==L'！')) continue;
        s[k++]=(u16)c; }
    return k;
}
static void find_para(int s,int e){
    static const char m[]="Read paragraph "; int L=sizeof m-1;
    for(int i=s;i+L<e;i++) if(!memcmp(E+i,m,L)){ int v=0,q=i+L; while(q<e&&isd(E[q])) v=v*10+E[q++]-'0'; if(v) g_pop=-v; }
}
// たまった分のうち英文の [s,e) を訳して LN に入れる
static int compose(int s,int e){
    find_para(s,e);
    int a=s,z=e,k=0; while(a<z&&E[a]=='\n') a++; while(z>a&&(E[z-1]=='\n'||E[z-1]==' ')) z--;
    int pad=0; while(a+pad<z&&E[a+pad]==' ') pad++;           // 桁そろえの空白はひな型の照合から外す
    int cnt=0; for(int i=0;i<Kn;i++) if(K[i].es<z&&K[i].ee>a) cnt++;
    if(cnt>1){ u16*t=LN; for(int i=s;i<a;i++) t[k++]='\n'; for(int i=0;i<pad;i++) t[k++]=0x20; int r=rules(a+pad,z,0,t+k,4000);
        if(r>=0){ k+=r; for(int i=z;i<e;i++) if(E[i]=='\n') t[k++]='\n'; return tidy(t,k); } }
    k=range(s,e,9,LN,8000); return tidy(LN,k);
}
static void layout(const u16*s,int n){
    int col=g8(0x32bf),L=g8(0x2697),R=g8(0x269b); if(R<=L) R=40; Qn=Qi=0;
    for(int i=0;i<n;){
        int e=i; while(e<n&&s[e]!='\n') e++;
        while(i<e){ int k=col<R?wrap(s+i,e-i,R-col):0; if(k<e-i&&col>L){ // 途中から始まる行で、行頭まで戻せるなら改行する
                if(k<=0){ Q[Qn++]='\n'; col=L; continue; } }
            if(k<=0) k=1;
            for(int q=0;q<k&&Qn<4000;q++) Q[Qn++]=s[i+q]; i+=k; col+=k; if(i<e){ Q[Qn++]='\n'; col=L; while(i<e&&s[i]==' ') i++; } }
        if(e<n){ Q[Qn++]='\n'; col=L; i=e+1; } else break;
        if(Qn>4000) break;
    }
}
static void out_plain(const u16*s,int n){ Qn=Qi=0; for(int i=0;i<n&&i<4000;i++) Q[Qn++]=s[i]==SOFT?' ':s[i]; }

// ---- DOS 側からの呼び出し
static void CFset(int c){ if(c) R32(FLG)|=1; else R32(FLG)&=~1u; }
static void sax(int v){ R16(EAX)=(u16)v; }
static void sal(int v){ R8(EAX)=(u8)v; }
static int sink(void){ return g16(0x3163); }
static void emit(const u8*e,int n,int asc,int hot){
    if(n>2&&e[n-1]=='\n'&&e[n-2]=='\n') hot=0;                // 空行で終わるのは見出し。選択肢ではない
    if(sink()==0x3191){
        if(!g16(0x320c)) reset();
        add(e,n,asc,hot); g16(0x320c)=1; int nl=0; for(int i=0;i<n;i++) nl|=e[i]=='\n';
        if(nl) partial=1; CFset(nl); return;
    }
    u16 o[4400]; int kd,k=xlat(e,n,asc,sink()==0x27fa?0:hot,o,&kd);
    if(sink()==0x27fa){ // 上の題名（16 文字まで）
        if(k>16) k=16; for(int i=0;i<k;i++) TI[i]=o[i]; u32 h=fnv((u8*)o,2*k); if(k==0) h=0;
        for(int i=0;i<k;i++) g8(0x288b+i)=(u8)(0xc0|((h>>((i*5)&31))&0x3f)); g8(0x288a)=(u8)k; CFset(0); return;
    }
    out_plain(o,k); direct=1; CFset(1);
}
static u32 __cdecl f_str(void){
    static u8 e[4096]; int n,hot; u32 bx=R16(EBX),cx=R16(ECX); int nx=decode(cx,bx,e,sizeof e,&n,&hot);
    R16(EBX)=(u16)nx; g16(0x1cef)=(u16)nx; g16(0x1cf1)=(u16)cx; emit(e,n,0,hot); return 0;
}
static u32 __cdecl f_asc(void){
    u8 e[300]; int n=0; u32 p=R16(EBX),s=R16(ECX); while(n<290){ u8 c=MEM[(s<<4)+(p++&0xffff)]; e[n++]=c&0x7f; if(!(c&0x80)) break; }
    int who=s==R16(SCS)&&R16(EBX)>=0xc960&&((R16(EBX)-0xc960)&0xff)==0;
    emit(e,n,who?2:1,0); return 0;
}
static u32 __cdecl f_append(void){
    if(!g16(0x320c)) reset(); partial=0; int al=R8(EAX); addch(al); g16(0x320c)=1; if(al==0x8d) partial=1; CFset(partial); return 0;
}
static u32 __cdecl f_flush(void){
    if(direct){ direct=0; return 0; }
    Qn=Qi=0; int pt=partial; partial=0;
    if(!g16(0x320c)){ reset(); return 0; }
    #if defined(DW_TEST)&&!defined(DW_HOST)
    #endif
    int z=En; if(pt==1){ while(z>0&&E[z-1]!='\n') z--; }
    if(z<=0&&pt==1) return 0;
    int k=compose(0,z);
    #ifdef DW_TEST
    { u8 b[700]; int q=z<690?z:690; memcpy(b,E,q); b[q]=0; for(int i=0;i<q;i++) if(b[i]=='\n') b[i]='|'; dbg("E %s",b); dbgw("J",LN,k);
      #ifndef DW_HOST
      extern char g_last[900]; int o=lstrlenA(g_last),m=lstrlenA((char*)b); if(o+m>860){ memmove(g_last,g_last+o-150,151); o=150; } lstrcpyA(g_last+o,(char*)b);
      #endif
    }
    #endif
    if(z<En){ // 最後の改行より後ろは次の行へ持ち越す
        int j=0; while(j<Kn&&K[j].ee<=z) j++;
        static u16 tail[4096]; int tn=0; int jn=k; // 訳文も最後の改行で分ける
        if(j<Kn&&K[j].es<z){ int jz=K[j].je; while(jz>K[j].js&&J[jz-1]!='\n') jz--; int ez=z;
            // 行の訳は range が途中で切った英文を出すので、訳文の前半で組み直す
            int se=K[j].es; int kk=compose(0,se); memcpy(tail,LN,2*kk); tn=kk; for(int a=K[j].js;a<jz&&tn<4000;a++) tail[tn++]=J[a];
            tn=tidy(tail,tn); memcpy(LN,tail,2*tn); jn=tn; K[j].es=ez; K[j].js=jz; }
        layout(LN,jn);
        if(j<Kn){ int de=K[j].es,dj=K[j].js; memmove(E,E+de,En-de); memmove(J,J+dj,2*(Jn-dj)); En-=de; Jn-=dj;
            for(int q=j;q<Kn;q++){ TOK t=K[q]; t.es-=de; t.ee-=de; t.js-=dj; t.je-=dj; K[q-j]=t; } Kn-=j; g16(0x320c)=1; }
        else { reset(); g16(0x320c)=0; }
        return 0;
    }
    layout(LN,k); reset(); g16(0x320c)=0; return 0;
}
static u32 __cdecl f_next(void){
    if(Qi>=Qn){ CFset(1); return 0; }
    int c=Q[Qi++]; pend=-1; CFset(0);
    if(c=='\n') sal(0x8d);
    else if(c>=HK&&c<HK+0x80) sal(c-HK);
    else if(c==' '||c==0x3000||c==SOFT) sal(0xa0);
    else if(c<0x7f) sal(c|0x80);
    else { pend=font_index(c); sal(pend<0?0xbf:0xa1); }
    return 0;
}
static u32 __cdecl f_title(void){
    int i=R16(EBX)&15,c=TI[i]; pend=-1;
    if(c==' '||c==SOFT) sal(0xa0); else if(c<0x7f) sal(c|0x80); else { pend=font_index(c); sal(pend<0?0xbf:0xa1); } return 0;
}
#define PAT 0x31f8
static u32 __cdecl f_glyph(void){
    int c=R16(EAX)>>3,g=pend; pend=-1; if(g<0&&c>0x20&&c<0x7e&&c!='`') g=font_index(c);
    if(g>=0){ pat_make(MEM+G+PAT,g); R16(ESI)=PAT; } else R16(ESI)=(u16)(0xbf52+(c=='`'?0x100:R16(EAX))); return 0;
}
static u32 __cdecl f_namelen(void){
    u8 e[64]; int n=0; u32 p=g16(0x1c63); while(n<40){ u8 c=g8(p++); e[n++]=c&0x7f; if(!(c&0x80)) break; }
    ENT*t=findwho(e,n); if(t) n=t->len; if(n>12) n=12; n=12-n; sal((n>>1)+(n&1)+0x1b); return 0;
}
static u32 __cdecl f_key(void){
    #if defined(DW_TEST)&&!defined(DW_HOST)
    { extern void test_poll(u8*); test_poll(MEM); }
    #endif
    R16(EBX)=g16(0x2dd9);
    if(g_pop<0){ int n=-g_pop; g_pop=0; pop_open(n); }
    if(!g_pop) return 0;
    u8*b=MEM+0x400; u16*hd=(u16*)(b+0x1a),*tl=(u16*)(b+0x1c);
    if(*hd!=*tl&&*hd>=0x1e&&*hd<0x3e){ int a=b[*hd],s=b[*hd+1]; *hd+=2; if(*hd>=0x3e) *hd=0x1e; pop_key(a,s); }
    R32(EIP)=0x2d6f; return 0;                               // 「押されていない」として戻る
}

// ---- 設定画面（文字モード）。未使用の文字コードに漢字の左右半分を割り当てる
static u16 CG[64]; static int CGn;
static int cfgcode(int i,int half){ static const u8 bad[]={0xba,0xbb,0xbc,0xc8,0xc9,0xcd}; int k=i*2+half,c=0x80; for(;;c++){ int b=0; for(int q=0;q<6;q++) b|=bad[q]==c; if(b) continue; if(!k--) return c; } }
static int cfgput(const WCHAR*s,u8*o){ int k=0; for(;*s;s++){ if(*s<0x7f){ o[k++]=(u8)*s; continue; } int i=0; while(i<CGn&&CG[i]!=*s) i++; if(i==CGn){ if(CGn>=61) continue; CG[CGn++]=*s; } o[k++]=(u8)cfgcode(i,0); o[k++]=(u8)cfgcode(i,1); } return k; }
static void cfg_text(void){
    static const struct{ u8 x,y; const WCHAR*s; } L[11]={
        {28,6,L"A. CGA RGBモニター"},{28,7,L"B. CGA コンポジット"},{28,8,L"C. Tandy 16色"},{28,9,L"D. EGA 16色"},{28,10,L"E. VGA/MCGA 16色"},
        {32,16,L"1. マウスを使う"},{32,17,L"2. マウスなし"},{21,3,L"画面の種類を英字キーで選択する。"},
        {13,20,L"Enterキーで開始、\"S\"で設定を保存、ESCでDOSに戻る。"},{0,23,L""},{22,13,L"1か2でマウスの有無を選択する。"}};
    u32 p=0x769; CGn=0;
    for(int i=0;i<11;i++){ u8 b[200]; int n=cfgput(L[i].s,b); if(p+n+1>0x8a5) break; memcpy(MEM+G+p,b,n); g8(p+n)='$'; g16(0x73d+2*i)=(u16)(L[i].y<<8|L[i].x); g16(0x753+2*i)=(u16)p; p+=n+1; }
    static const struct{ u16 a; u8 n; const WCHAR*s; } S[5]={{0x652,31,L"Dragon Wars 設定メニュー V1.1"},{0x8f9,18,L"設定を保存中。"},{0x91f,12,L"ディスク異常"},{0x930,16,L"書き込めない。"},{0x945,17,L"設定を保存した。"}};
    for(int i=0;i<5;i++){ u8 b[64]; int n=cfgput(S[i].s,b); while(n<S[i].n) b[n++]=' '; memcpy(MEM+G+S[i].a,b,S[i].n); }
}
int cfg_half(int ch,const u16**g){ for(int i=0;i<CGn;i++) for(int k=0;k<2;k++) if(cfgcode(i,k)==ch){ int f=font_index(CG[i]); if(f<0) return -1; *g=font_glyph(f); return k; } return -1; }
static u32 __cdecl f_cfg(void){                              // 0x90000 に字形を置き、続く INT 10h AX=1100 で登録する
    u8*d=MEM+0x90000; memset(d,0,128*16);
    for(int i=0;i<CGn;i++){ int g=font_index(CG[i]); if(g<0) continue; const u16*s=font_glyph(g);
        for(int y=0;y<16;y++){ d[(cfgcode(i,0)-0x80)*16+y]=(u8)(s[y]>>8); d[(cfgcode(i,1)-0x80)*16+y]=(u8)s[y]; } }
    // 罫線など、使わないコードは元のまま残すため、連続した範囲ごとではなく全体を渡す前に元の字形を写す
    static const u8 bad[]={0xba,0xbb,0xbc,0xc8,0xc9,0xcd}; u32 rom=0; u16*iv=(u16*)(MEM+0x43*4); rom=iv[1]*16+iv[0];
    (void)rom; for(int q=0;q<6;q++){ u8*g=d+(bad[q]-0x80)*16; int c=bad[q]; // 二重罫線を描く
        for(int y=0;y<16;y++){ int up=c==0xba||c==0xbc||c==0xc8,dn=c==0xba||c==0xbb||c==0xc9; int l=c==0xcd||c==0xbb||c==0xbc,r=c==0xcd||c==0xc9||c==0xc8; u8 v=0;
            if((up&&y<7)||(dn&&y>7)) v|=0x36; if(c==0xba) v=0x36;
            if(y==5||y==7){ if(l) v|=(c==0xcd)?0xff:(y==5)==(c==0xbb)?0xfe:0xf6; if(r) v|=(c==0xcd)?0xff:(y==5)==(c==0xc9)?0x3f:0x37; }
            if(y==6&&c!=0xcd){ if(c==0xbb) v=0x06; if(c==0xbc) v=0x06; if(c==0xc9) v=0x30; if(c==0xc8) v=0x30; }
            g[y]=v; } }
    sax(0x1100); R16(EBX)=0x1000; R16(ECX)=0x7f; R16(EDX)=0x80; R32(EBP)=0; return 0;
}

// ---- マウスカーソル。ゲームに画面へ描かせると文字の目印が壊れるので、位置だけ受け取って draw.c で重ねる
int g_cur,g_curx,g_cury; u32 g_curs;                         // 見えている、位置、絵の番地
static u32 __cdecl f_curon(void){
    int x=g16(0x3856),y=g16(0x3858); g_curs=g16(0x6470+g16(0x246d)); int e=x+2*g8(g_curs),h=y+g8(g_curs+1);
    int w=(e>=0x140?0x13f:e)-x+1; g8(0x2477)=(u8)w; if(w&7) w+=8; g8(0x246f)=(u8)(w>>3); g8(0x2478)=(u8)((h>200?200:h)-y);
    g8(0x2476)=0xff; g_cur=1; g_curx=x; g_cury=y; SC_CLEAR=1; return 0;     // SC_CLEAR: カーソルしか動いていなくても画面を出させる
}
static u32 __cdecl f_curoff(void){ g8(0x2476)=0; g_cur=0; SC_CLEAR=1; return 0; }

// ---- 差し替え
typedef struct{ u16 a; u8 n; const char*b; } SIG;
static const SIG SG[]={
    {0x1c79,10,"\x89\x1e\xef\x1c\x89\x0e\xf1\x1c\xc6\x06"},{0x1a51,8,"\x8b\xf3\x8e\xd9\xac\x8a\xe0\x0c"},
    {0x3177,8,"\x8b\x0e\x0c\x32\xe3\x0d\xbe\x0e"},{0x3191,8,"\x8b\x1e\x0c\x32\x88\x87\x0e\x32"},
    {0x328d,5,"\xbe\x52\xbf\x03\xf0"},{0x1b22,2,"\xb0\x0c"},{0x2d0b,4,"\x8b\x1e\xd9\x2d"},{0x285e,1,"\xe8"},
    {0x1bf0,2,"\xb0\xa0"},{0x1e0e,2,"\xb2\xa0"},{0x2a68,4,"\x0c\x0f\x09\x0e"},{0x642,3,"\xb0\xc9\xe8"},{0x2d6f,3,"\x32\xc0\xc3"},
    {0x1f96,6,"\x06\x8a\x16\x77\x24\x32"},{0x2061,6,"\x06\x8b\x1e\x6d\x24\x8b"}};
static int reg(void*f){ for(int i=126;i>8;i--) if(CBH[i]==CB_ILLEGAL||CBH[i]==f){ CBH[i]=f; return i; } return 0; }
static u32 cb(u32 a,int n){ g8(a)=0xfe; g8(a+1)=0x38; g16(a+2)=(u16)n; return a+4; }
static u32 rel(u32 a,int op,u32 to){ g8(a)=(u8)op; g16(a+1)=(u16)(to-(a+3)); return a+3; }
static u32 b2(u32 a,int x,int y){ g8(a)=(u8)x; g8(a+1)=(u8)y; return a+2; }
static void patch(void){
    G=R16(0x75B106)<<4; if(R16(0x75B106)!=R16(EDX)||g16(0)!=0x20cd) return;   // 起動した直後は DS=DX=プログラムの場所
    for(u32 i=0;i<sizeof SG/sizeof*SG;i++){ for(int q=0;q<SG[i].n;q++) if(g8(SG[i].a+q)!=(u8)SG[i].b[q]){ return; } }
    struct{ int*n; void*f; } C[]={{&cbStr,f_str},{&cbAsc,f_asc},{&cbFlush,f_flush},{&cbNext,f_next},{&cbAppend,f_append},{&cbGlyph,f_glyph},{&cbNameLen,f_namelen},{&cbKey,f_key},{&cbTitle,f_title},{&cbCfg,f_cfg},{&cbCurOn,f_curon},{&cbCurOff,f_curoff}};
    for(u32 i=0;i<sizeof C/sizeof*C;i++) if(!(*C[i].n=reg(C[i].f))) return;
    dbg("patch seg %x",G>>4);
    g8(0x3868)=0x80; if(g8(0x17a)==0xa2&&g16(0x17b)==0x3868) memset(MEM+G+0x17a,0x90,3);   // 起動時の初期化で、最初の文が選択肢扱いになるのを防ぐ
    #if defined(DW_TEST)&&!defined(DW_HOST)
    { u32 l; if(read_file(L"dwjp_off.txt",&l)){ cb(0x2d0b,cbKey); return; } }      // 試験: 英語のまま動かす
    #endif
    reset(); Qn=Qi=0; direct=partial=0; pend=-1; g_pop=0;
    // ESC の案内の長さ（中央寄せに使われる）
    for(int i=0;i<4;i++){ u8 e[80]; int n,h,kd; u16 o[200]; u8 sv=g8(0x3868); g8(0x3868)=0x80; decode(G>>4,g16(0x2a6c+2*i),e,80,&n,&h); g8(0x3868)=sv; g8(0x2a68+i)=(u8)xlat(e,n,0,0,o,&kd); }
    u32 a;
    a=cb(0x1c79,cbStr); a=b2(a,0x73,3); a=rel(a,0xe8,0x3177); g8(a)=0xc3;
    a=cb(0x1a51,cbAsc); a=b2(a,0x73,3); a=rel(a,0xe8,0x3177); g8(a)=0xc3;
    a=cb(0x3177,cbFlush); a=cb(a,cbNext); a=b2(a,0x72,5); a=rel(a,0xe8,0x3237); a=b2(a,0xeb,0xf5); memcpy(MEM+G+a,"\xa0\xbf\x32\xa2\x36\x32\xc3",7);
    a=cb(0x3191,cbAppend); a=b2(a,0x73,3); a=rel(a,0xe9,0x3177); g8(a)=0xc3;
    a=cb(0x328d,cbGlyph); g8(a)=0x90;
    a=cb(0x1b22,cbNameLen); b2(a,0xeb,0x0c);
    cb(0x2d0b,cbKey); g_cur=0;
    a=cb(0x2061,cbCurOn); g8(a)=0xc3; a=cb(0x1f96,cbCurOff); g8(a)=0xc3;
    a=cb(0x3200,cbTitle); rel(a,0xe9,0x3237); rel(0x285e,0xe8,0x3200);
    g8(0x1bf1)=0xe0; g8(0x1e0f)=0xe0;
    memcpy(MEM+G+0x31a0,"\x06\x55\xb8\x00\x90\x8e\xc0",7); a=cb(0x31a7,cbCfg); memcpy(MEM+G+a,"\xcd\x10\x5d\x07\xb0\xc9",6); rel(a+6,0xe9,0x9f0);
    rel(0x642,0xe8,0x31a0); b2(0x645,0x90,0x90);
    cfg_text();
    if(RS_SIZE<2) RS_SIZE=2;                                  // 等倍だと漢字が入らないので 2 倍にする
}
u32 __cdecl hk_int21(void){
    int ah=R8(EAX+1); u32 r=o_int21(); if(ah==0x4b) patch(); return r;
}
