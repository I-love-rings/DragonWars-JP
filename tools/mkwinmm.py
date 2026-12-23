# 本物の winmm.dll（32bit）のエクスポートから、全部を転送するソースと .def を作る
import pefile,os
os.chdir(os.path.dirname(os.path.abspath(__file__)))
P=pefile.PE(r'C:\Windows\SysWOW64\winmm.dll',fast_load=True); P.parse_data_directories([0])
E=sorted((e.ordinal,e.name.decode() if e.name else None) for e in P.DIRECTORY_ENTRY_EXPORT.symbols)
with open('../src/exports.inc','w') as f, open('../src/winmm.def','w') as d:
    d.write('LIBRARY winmm\nEXPORTS\n')
    for i,(o,n) in enumerate(E):
        f.write(f'X({i},{o},{chr(34)+n+chr(34) if n else 0})\n')
        d.write(f'  {n or "Ordinal%d"%o}=fwd_{i} @{o}{"" if n else " NONAME"}\n')
print(len(E),[x for x in E if not x[1]])
