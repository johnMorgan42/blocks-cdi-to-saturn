"""Collect our own program and the disc's layout, without anything from the original disc or from Sega.
Usage: makekit.py build-dir kit.json"""
import sys,json,base64,struct,subprocess
b,out=sys.argv[1:];f=open(b+'/tetris-saturn.bin','rb')
f.seek(0,2);n=f.tell()//2352
def sec(i):f.seek(i*2352+16);return f.read(2048)
r=sec(16)[156:190];at,=struct.unpack('>I',r[6:10]);size,=struct.unpack('>I',r[14:18]);d=b''.join(sec(at+i) for i in range(size//2048));p=0;files=[]
while p<len(d) and d[p]:
  if d[p+32]>1:files.append([d[p+33:p+33+d[p+32]].decode().split(';')[0],struct.unpack('>I',d[p+6:p+10])[0],struct.unpack('>I',d[p+14:p+18])[0]])
  p+=d[p]
used={s+i for _,s,z in files for i in range((z+2047)//2048)}
sk=[[i,sec(i)] for i in range(n) if i not in used]
sk[0][1]=sk[0][1][:256]+bytes(1792)                       # Sega's boot code runs from byte 256 to 3584
sk[1][1]=bytes(1536)+sk[1][1][1536:]
sk=[[i,base64.b64encode(x).decode()] for i,x in sk if any(x)]
sym=[l.split() for l in subprocess.run(['sh-elf-nm',b+'/game.elf'],capture_output=True,text=True).stdout.splitlines()]
end=next(int(l[0],16) for l in sym if l[-1]=='_assets')-0x06004000
g=next(x for x in files if x[0]=='0TETRIS.BIN');prog=b''.join(sec(g[1]+i) for i in range((end+2047)//2048))[:end]
json.dump({'program':base64.b64encode(prog).decode(),'skeleton':sk,'files':files,'sectors':n,'crc':0},open(out,'w'))
print(len(files),'files',len(sk),'layout sectors, program',len(prog),'bytes, disc',n,'sectors')
