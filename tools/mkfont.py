# 東雲ゴシック 16（shnmk16.bdf）を 16x16 の 1 ビット字形にして build/font.bin を作る
# 形式: 'DGF1', 字数 u32, 文字コード u16×n（昇順）, 字形 32 バイト×n
import struct,re,os
B=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..')
def bdf(p):
    o={}
    for m in re.finditer(r'ENCODING (\d+).*?BBX (-?\d+) (-?\d+) (-?\d+) (-?\d+).*?BITMAP\s(.*?)ENDCHAR',open(p,encoding='latin1').read(),re.S):
        n,w,h,x,y=map(int,m.groups()[:5]); r=[int(v,16)<<16-4*len(v) if len(v)<4 else int(v,16) for v in m[6].split()]
        g=[0]*16; top=14-(y+h)
        for i,v in enumerate(r):
            if 0<=top+i<16: g[top+i]=(v>>x)&0xffff
        o[n]=g
    return o
K=bdf(B+'/fonts/shinonome/shnmk16.bdf'); A=bdf(B+'/fonts/shinonome/shnm8x16a.bdf'); D={}
for n,g in K.items():
    try: D[ord(bytes([n>>8|0x80,n&255|0x80]).decode('euc_jp'))]=g
    except UnicodeDecodeError: pass
for c in range(0x21,0x7f):                                   # JIS にない全角記号は、半角の字形を中央に置く
    if c+0xfee0 not in D: print('半角から',chr(c)); D[c+0xfee0]=[v>>4 for v in A[c]]
for a,b in((0x2014,0x2015),(0xff5e,0x301c),(0x2225,0x2016)):
    if b in D and (a not in D or a==0xff5e): D[a]=D[b]
cs=sorted(c for c in D if c>0x20 and c<0x10000); assert len(cs)<8192; print(len(cs),'字')
os.makedirs(B+'/build',exist_ok=True); open(B+'/build/font.bin','wb').write(b'DGF1'+struct.pack('<I',len(cs))+struct.pack(f'<{len(cs)}H',*cs)+b''.join(struct.pack('<16H',*D[c]) for c in cs))
