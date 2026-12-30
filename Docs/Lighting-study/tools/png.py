# png.py <folder>... : all .rgba there become .png
import sys,glob,os
from PIL import Image
for d in sys.argv[1:]:
    for f in glob.glob(d+'/*.rgba'):
        b=open(f,'rb').read(); n=len(b)//4; w=next(w for w in (1280,1920,2560,640) if n%w==0 and n//w*16==w*9)
        Image.frombytes('RGBA',(w,n//w),b).convert('RGB').save(f[:-5]+'.png'); os.remove(f)
