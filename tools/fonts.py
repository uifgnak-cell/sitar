# 画面用フォントの作成。必要な文字だけを抜き出して C 配列にする
import subprocess,sys,re,glob,os
os.chdir(os.path.dirname(os.path.abspath(__file__))+'/..')
ui=''.join(open(f,encoding='utf8',errors='ignore').read() for f in ['core/ui.h','core/editor.inc','core/editor_data.inc','core/params.h','core/song.h']+glob.glob('platform/*')+glob.glob('vst3/*.cpp'))
ascii_=''.join(map(chr,range(32,127)))
kana=''.join(map(chr,range(0x3041,0x30FF)))+'、。・ー「」（）［］【】〜々…‹›▲▼□♩♭♯　！？：／－＋％＆＃＠'
jis=''
for a in range(16,48):
    for b in range(1,95):
        try: jis+=bytes([a+0xA0,b+0xA0]).decode('euc_jp')
        except: pass
def go(src,out,name,text,extra=[]):
    open('/tmp/chars.txt','w',encoding='utf8').write(''.join(sorted(set(text))))
    subprocess.check_call(['pyftsubset',src,'--text-file=/tmp/chars.txt','--output-file=/tmp/'+out,'--no-hinting','--desubroutinize','--layout-features=','--name-IDs=0,1,13,14',*extra])
    d=open('/tmp/'+out,'rb').read(); print(name,len(d))
    with open(f'assets/{name}.c','w') as f:
        f.write(f'const unsigned char {name}[]={{'+','.join(map(str,d))+f'}};\nconst unsigned int {name}_len={len(d)};\n')
go('/usr/share/fonts/opentype/noto/NotoSansCJK-Medium.ttc','b.otf','font_body',ascii_+kana+jis+''.join(c for c in ui if ord(c)>127),['--font-number=0'])
subprocess.check_call([sys.executable,'tools/logo.py','/tmp/logo.ttf'])
go('/tmp/logo.ttf','h.ttf','font_head','\ue000')
