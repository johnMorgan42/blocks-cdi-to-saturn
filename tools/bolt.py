"""Unpack the BOLT archive (BTetris0.rtb). Usage: bolt.py archive outdir"""
import sys,struct,os
def unpack(x,p,size):
  o=bytearray()
  while len(o)<size:
    b=x[p];p+=1;k=b>>4
    if k<2:n=(b&31)+1;o+=x[p:p+n];p+=n
    elif k==2:o+=bytes((b&15)+1)
    elif k==3:o+=bytes([x[p]])*((b&15)+3);p+=1
    else:
      rev=k>=12
      if 4<=k<8:n=(b&7)+2;q=((b>>3)&7)+1
      elif k in(8,14):
        w=b<<8|x[p];p+=1;n=(w&63)+3;q=((w>>6)&63)+(not rev)
      elif k==9:w=b<<8|x[p];p+=1;n=(w&3)+3;q=((w>>2)&1023)+1
      elif k==10:n=x[p]<<8|x[p+1];p+=2;q=(b&15)+1
      elif k in(11,15):
        w=b<<16|x[p]<<8|x[p+1];p+=2;n=(w&1023)+4;q=((w>>10)&1023)+(not rev)
      else:n=(b&3)+2;q=(b>>2)&7
      s=len(o)-q
      assert s>=0 and (not rev or s>=n),'bad reference'
      for i in range(n):o.append(o[s-1-i] if rev else o[s+i])
  return bytes(o),p
if __name__=='__main__':
  x=open(sys.argv[1],'rb').read();out=sys.argv[2];os.makedirs(out,exist_ok=True)
  g=0;end=struct.unpack('>I',x[0x18:0x1c])[0]
  for gp in range(0x10,end,16):
    fl,sz,off,_=struct.unpack('>4I',x[gp:gp+16]);m=[struct.unpack('>4I',x[off+16*j:off+16*j+16]) for j in range(fl&255)]
    pal=None;pics=[];row=[]
    for j,(t,s,o,_) in enumerate(m):
      nxt=m[j+1][2] if j+1<len(m) else None
      try:
        r,e=unpack(x,o,s);ok='' if len(r)==s and (nxt is None or 0<=nxt-e<2) else '!len%+d next%s'%(len(r)-s,None if nxt is None else nxt-e)
      except (AssertionError,IndexError) as ex:r=b'';ok='!'+repr(ex)
      open(f'{out}/g{g:02d}_m{j:02d}_t{t&255:02x}.bin','wb').write(r)
      ty=t&255;row.append(f'{j}:{t:x}/{s}{ok}'+(':'+r[:24].hex() if ty in(8,10) and len(r)>5 and j<4 else ''))
      if ty==10:pal=r
      if ty==8:pics.append((j,r))
    print('G',g,hex(fl),'\n  ','\n   '.join(row));g+=1
