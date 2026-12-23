# 配布用の zip を dist/ に作る（引数は版の番号）。試験用の DLL は入れない。BOM 付き UTF-8・CRLF、パスの区切りは /
import os,sys,zipfile,hashlib
B=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); N='DragonWars_JP_v'+sys.argv[1]
rd=lambda p:open(os.path.join(B,p),'rb').read()
dll=rd('build/winmm.dll')
for w in('dwjp_log','dwjp_keys','dwjp_shot'): assert w.encode() not in dll and w.encode('utf-16le') not in dll,'試験用の DLL'
txt=rd('docs/README_JP.txt').decode('utf-8-sig').replace('\r\n','\n').replace('\n','\r\n')
F={'winmm.dll':dll,'dwjp_text.txt':rd('text/dwjp_text.txt'),'dwjp_paragraphs.txt':rd('text/dwjp_paragraphs.txt'),'README_JP.txt':txt.encode('utf-8-sig'),'Shinonome_LICENSE.txt':rd('fonts/shinonome/LICENSE.txt'),'Shinonome_AUTHORS.txt':rd('fonts/shinonome/AUTHORS.txt')}
os.makedirs(os.path.join(B,'dist'),exist_ok=True); o=os.path.join(B,'dist',N+'.zip')
with zipfile.ZipFile(o,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for k,v in F.items(): z.writestr(zipfile.ZipInfo(N+'/'+k,(2026,12,24,0,0,0)),v,zipfile.ZIP_DEFLATED)
z=zipfile.ZipFile(o); assert z.testzip() is None and not[n for n in z.namelist() if '\\' in n]
for i in z.infolist(): print(i.filename,i.file_size)
print(os.path.getsize(o),hashlib.sha256(open(o,'rb').read()).hexdigest())
