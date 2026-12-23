"""Make a raw 2352-byte MODE1 bin/cue with the boot header. Usage: mkdisc.py IP.BIN folder output-name"""
import sys,subprocess,os,struct
ip,folder,out=sys.argv[1:]
iso=out+'.iso'
STAMP=1798027200                       # fixed dates, so that the same files always give the same disc
for n in [*os.listdir(folder),'.']:os.utime(os.path.join(folder,n),(STAMP,STAMP))
env=dict(os.environ,SOURCE_DATE_EPOCH=str(STAMP),TZ='UTC')
subprocess.run(['xorriso','-as','mkisofs','-quiet','-sysid','SEGA SEGASATURN','-volid','TETRIS_SATURN','-iso-level','1','-G',ip,'-o',iso,folder],check=True,env=env)
d=bytearray(open(iso,'rb').read());h=open(ip,'rb').read();assert len(h)<=32768;d[:len(h)]=h
d+=bytes(2048*150)                      # two seconds of padding after the last file
if len(d)%2048:d+=bytes(2048-len(d)%2048)
while len(d)<2048*300:d+=bytes(2048)
# tell the program where each scene's stream landed on the disc
root=d[16*2048+156:16*2048+190];p=struct.unpack('>I',root[6:10])[0]*2048;end=p+struct.unpack('>I',root[14:18])[0];found={}
while p<end:
  n=d[p]
  if not n:p=(p//2048+1)*2048;continue
  name=bytes(d[p+33:p+33+d[p+32]]).decode('latin1').split(';')[0];found[name]=struct.unpack('>I',d[p+6:p+10])[0],struct.unpack('>I',d[p+14:p+18])[0];p+=n
at,size=found['0TETRIS.BIN'];t=d.find(b'STREAMTAB',at*2048,at*2048+size)
if t>=0:
  t+=12
  for k in range(12):
    f=found.get('SCENE%d.STR'%k)
    if f:struct.pack_into('>II',d,t+8*k,f[0]+150,f[1]//2048);print('scene',k,'at sector',f[0],'length',f[1]//2048)
open(iso,'wb').write(d)
subprocess.run([os.path.join(os.path.dirname(os.path.abspath(ip)),'sectors'),iso,out+'.bin'],check=True)
open(out+'.cue','w').write('FILE "%s.bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n'%os.path.basename(out))
os.remove(iso);print('disc',len(d)//2048,'sectors')
