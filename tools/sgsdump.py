import sys,struct
d=open(sys.argv[1],'rb').read(); o=16; N={1:'SET',2:'CAM',3:'ENV',4:'MESH',5:'INST',6:'MTAB',7:'MTL',8:'TEX',9:'IMG',10:'LIGHT',11:'NAMES',12:'MASK',13:'CLIP',14:'POST'}
def v(b):
    r=[]
    for i in range(0,len(b)//4*4,4):
        q=struct.unpack_from('<i',b,i)[0]; f=struct.unpack_from('<f',b,i)[0]; r.append(str(q) if abs(q)<100000 else '%.4g'%f)
    return ' '.join(r)
while o<len(d):
    t,c,s=struct.unpack_from('<IIQ',d,o); o+=16; b=d[o:o+s]; print(N.get(t,t),'count',c,'size',s)
    if t in (7,8,5,10) and c:
        z=s//c
        for i in range(min(c,6)): print('   ',v(b[i*z:(i+1)*z]))
    elif t in (3,2,1): print('   ',v(b))
    elif t==4: print('   ',v(b[:96]))
    o+=(s+7)//8*8
