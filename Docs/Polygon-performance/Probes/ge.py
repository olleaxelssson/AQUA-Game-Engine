import ctypes as C, struct, sys
src=open('pre.hlsl','rb').read()
assert src.count(b'SV_DEPTH')==1
src=src.replace(b'SV_DEPTH',b'SV_DepthGreaterEqual')
src=src.replace(b'float4 gl_FragCoord : SV_POSITION',b'linear noperspective centroid float4 gl_FragCoord : SV_POSITION')
o=open('shaders/dxbc/fs_farpass.bin','rb').read()
import re
n=struct.unpack('<H',o[20:22])[0]; p=22
for _ in range(n):
    k=o[p]; name=o[p+1:p+1+k].decode(); p+=1+k
    t,num,reg,cnt=struct.unpack('<BHHH',o[p:p+7]); p+=11
    print(name,t,num,reg,cnt)
    if name.startswith('u_'):
        if name.startswith('s_'): continue
        src,c=re.subn(rb'uniform (float4x4|float4|float3x3) '+name.encode()+rb'\s*;',lambda m:m.group(0)[:-1]+b' : register(c%d);'%(reg//16),src); assert c==1,name
d=C.WinDLL('d3dcompiler_47.dll')
class Blob(C.Structure): pass
def call(p,i,res,*a):
    vt=C.cast(C.cast(p,C.POINTER(C.c_void_p))[0],C.POINTER(C.c_void_p))
    return C.WINFUNCTYPE(res,C.c_void_p)(vt[i])(p)
for folder,flags in (('shaders',(1<<2)|(1<<12)),('shaders-o3',(1<<15)|(1<<12))):
    code,err=C.c_void_p(),C.c_void_p()
    hr=d.D3DCompile(src,C.c_size_t(len(src)),b'x',None,None,b'main',b'ps_5_0',flags,0,C.byref(code),C.byref(err))
    if hr: print(C.string_at(call(err,3,C.c_void_p)).decode()); sys.exit(1)
    b=C.string_at(call(code,3,C.c_void_p),call(code,4,C.c_size_t))
    f=folder+'/dxbc/fs_farpassge.bin'; o=open(folder+'/dxbc/fs_farpass.bin','rb').read()
    at=o.index(b'DXBC'); n=struct.unpack('<I',o[at-4:at])[0]
    open(f,'wb').write(o[:at-4]+struct.pack('<I',len(b))+b+o[at+n:]); print(folder,n,len(b),b'SV_DepthGreaterEqual' in b or b'SV_DEPTHGREATEREQUAL' in b.upper())
