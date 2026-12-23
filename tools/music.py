"""Repack the high score music for the Saturn, as a stream with blank pictures. Usage: music.py disc.bin out.str"""
import sys,struct
f=open(sys.argv[1],'rb');RTA=7567;blocks=[]
for i in range(20162,26739,8):          # every eighth sector belongs to this tune
  f.seek((RTA+i)*2352+16);s=f.read(2336);assert s[1]==2 and s[2]&4,i;blocks.append(s[8:8+2304])
while not any(blocks[-1][k] for k in range(2304)):blocks.pop()
out=b'';n=0
for j in range(0,len(blocks),3):
  b=blocks[j:j+3];q=b''.join(b)+b'\x80\0'*240;k=(32+len(q)+2047)//2048
  h=b'FRAM'+struct.pack('>IHHI',8*j+8,k,len(b),n*2+(j+3>=len(blocks)));out+=(h.ljust(32,b'\0')+q).ljust(k*2048,b'\0');n+=k
open(sys.argv[2],'wb').write(out);print(len(blocks),'blocks, %.1f s, %d sectors'%(len(blocks)*2016/18900,n))
