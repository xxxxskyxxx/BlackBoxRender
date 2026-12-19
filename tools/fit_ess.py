# GGX(높이 상관 G2) 방향 반사율 표를 만들어 core/ggx_table.h 로 쓴다.  행: 거칠기, 열: sqrt(cos)
import numpy as np,sys
N=384; n=24
rng=np.random.default_rng(1)
u=(np.arange(N)+.5)/N; U,W=np.meshgrid(u,u)
def ess(r,c):
    a=max(r*r,9e-4); wo=np.array([np.sqrt(1-c*c),0,c]); w=np.array([a*wo[0],0,wo[2]]); w/=np.linalg.norm(w)
    ph=2*np.pi*U; z=(1-W)*(1+w[2])-w[2]; st=np.sqrt(np.clip(1-z*z,0,1))
    h=np.stack([st*np.cos(ph)+w[0],st*np.sin(ph),z+w[2]]); h[0]*=a;h[1]*=a;h[2]=np.maximum(h[2],1e-6); h/=np.linalg.norm(h,axis=0)
    d=np.clip(wo[0]*h[0]+wo[2]*h[2],0,1); wi=2*d*h-wo[:,None,None]
    L=lambda x,y,z:.5*(np.sqrt(1+a*a*(x*x+y*y)/np.maximum(z*z,1e-12))-1)
    L1=L(wo[0],0,wo[2]); L2=L(wi[0],wi[1],wi[2]); g=np.where(wi[2]>0,(1+L1)/(1+L1+L2),0); return g.mean(),(g*(1-d)**5).mean()
T=[ess(i/(n-1),max((j/(n-1))**2,1e-3)) for i in range(n) for j in range(n)]
s='// tools/fit_ess.py 가 만든 파일. {거울 반사율(F=1), 프레넬 가중 반사율}\n#define GGX_TN %d\nSG_TABLE float ggxTab[%d][2] = {\n'%(n,n*n)
for i in range(n): s+='  '+' '.join('{%.4ff,%.4ff},'%t for t in T[i*n:(i+1)*n])+'\n'
open(sys.argv[1],'w',encoding='utf-8').write(s+'};\n')
