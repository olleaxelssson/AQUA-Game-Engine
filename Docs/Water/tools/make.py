from pathlib import Path
import random,math,shutil
root=Path('Projects/Water')
(root/'Levels').mkdir(parents=True,exist_ok=True)
(root/'Water.aqua-proj').write_text('PROJECT1\n"Water"\n"Levels/River.level"\n')
for name in ['stone','tree','grass']:
 p=Path('Projects/Surfaces/Assets/Models')/(name+'.glb')
 (root/'Assets').mkdir(exist_ok=True)
 shutil.copy(p,root/'Assets'/p.name)
for scene in ['River','Lake','Ocean']:
 rng=random.Random(44)
 r=rng.uniform
 rows=[]; comps=[]; surfaces=[]
 def obj(name,x,y,z,w,h,d,c,model='@box',body=0,parent=-1,rough=.7):
  i=len(rows)
  tex='"../Assets/'+model+'.glb#image0"' if model in ['stone','tree','grass'] else '""'
  if tex!='""':model='../Assets/'+model+'.glb#mesh0.0'
  rows.append(f'"{name}" "{model}" {tex} {x:g} {y:g} {z:g} 0 0 0 {w:g} {h:g} {d:g} {c} 0 {rough} {body} 1 .6 .2 1 1 {parent} "" "" "" "" 0 0 0 1 1 "" "" 0 65535 0')
  if name in ['Bed','Bank','Far bank','Jetty','Pile','Float']:
   if name in ['Jetty','Pile','Float']:
    tile,scale='weathered_planks',2
    for ext in (['color.jpg','normal.png'] if i==2 and river else []):
     shutil.copy(Path('Projects/Surfaces/Assets/Textures')/('weathered_planks-'+ext),root/'Assets'/('weathered_planks-'+ext))
    color,normal='weathered_planks-color.jpg','weathered_planks-normal.png'
   else:
    tile,scale=('coast_sand_03',3) if sea else ('river_small_rocks',2.9) if river else ('brown_mud_02',1.3)
    color,normal=tile+'Diffuse.jpg',tile+'nor_dx.jpg'
   rows[i]=rows[i].replace('"@box" ""',f'"@box" "../Assets/{color}"').replace('-1 "" "" ""',f'-1 "" "../Assets/{normal}" ""').replace(' '+c+' 0 0.7 ', ' 0.85 0.85 0.85 0 0.7 ')
   surfaces.append(f'{i} 2 sides {scale} soak 0.7')
  return i
 river=scene=='River'; sea=scene=='Ocean'
 obj('Player start',0,.12,-4,1,1,1,'1 1 1','')
 obj('Bed',0,-2.5,35,300,1,180,'.39 .31 .17' if sea else '.12 .14 .09',body=1)
 wood='.24 .15 .08'
 for j in range(13):
  obj('Jetty',0,-.02,-7+j*.39,2.1,.18,.38,wood,body=1)
 for z in [-6,-2.5]:
  for x in [-1,1]:obj('Pile',x,-.55,z,.16,2.4,.16,wood,body=1)
 if river:
  a=obj('Reach',0,0,0,1,1,1,'.065 .22 .16','',rough=.09)
  comps.append(f'{a} River 7 detail 1 width 14 speed 2 clear 3 foam .9 lift 1.6 depth 3')
  for x,y,z in [(4,1,65),(-3,.5,35),(1,0,14),(0,0,0),(-2,0,-15)]:obj('Point',x,y,z,1,1,1,'1 1 1','',parent=a)
 else:
  a=obj(scene,0,-5,300,1000,10,1000,'.03 .21 .27' if sea else '.08 .18 .14',rough=.075)
  comps.append(f'{a} Water 8 detail 1 height {1.15 if sea else .07} length {19 if sea else 5} speed 1 clear {6 if sea else 3} foam .85 rings 1 splash 1')
 if not river:
  if sea: comps[-1]=comps[-1].replace('Water 8','Water 15')+' surf 1 beach_x 14 beach_z 15 spectrum .85 detect 1 curl 1 spray .85'
  rows[a]=rows[a].replace(' 0 1 .6 .2 1 1 -1',' 1 1 .6 .2 1 0 -1')[:-1]+'1'
  comps.append(f'{a} WaterVolumeComponent 0')
  b=obj('Skiff',-2.6,.18,-4,1.58,.48,3.8,wood,body=2)
  comps.extend([f'{b} BoatHullComponent 2 speed 10 power 25',f'{b} MountRiderComponent 3 reach 5 up .26 distance 6'])
  for x in [-.46,.46]:obj('Gunwale',x,.74,0,.07,.63,1,wood,parent=b)
  for z in [-.31,.24]:obj('Bench',0,.72,z,.92,.19,.12,wood,parent=b)
 obj('Float',2.3,.04,5,.36,.25,1.5,'.8 .32 .06',body=2)
 for side in [-1,1]:
  for j in range(45):
   z=j*2-8
   x=side*((6 if river else 13+j*.53)+r(-1,1))+math.sin(z*.18)*1.6
   if sea and (side==1 or j>14):continue
   obj('Bank',x+side*9,-1,z,20,2.6,3,'.13 .15 .065' if not sea else '.6 .42 .21',body=1)
   for k in range(3):
    sc=r(.35,1.55)
    obj('Stone',x+r(-2,2),-.4,z+r(-2,2),sc,sc*.85,sc,'1 1 1','stone')
   if not sea:
    t=r(.65,1.6)
    obj('Tree',x+side*r(1,8),.22,z,t,t,t,'1 1 1','tree')
    obj('Sedge',x+side*1,.29,z,.8,1,.8,'1 1 1','grass')
 if not sea:
  obj('Far bank',0,-1,62,110,3,36,'.12 .15 .06',body=1)
  for j in range(65):
   t=r(1,2.6)
   obj('Wood',r(-50,50),.45,r(45,76),t,t,t,'1 1 1','tree')
 for j in range(95):
  x=r(-6,6);z=r(-2,16);s=r(.08,.38)
  obj('Pebble',x,-2.03,z,s,s,s,'1 1 1','stone')
 if sea:
  # Upper face crosses still water at x=14 with a 1:8 beach gradient.
  beach=obj('Bank',14.125,-.992,20,36,2,128,'.62 .45 .29',body=1)
  rows[beach]=rows[beach].replace(' 0 0 0 36 2 128',' 0 0 -0.124355 36 2 128')
  for j in range(32):
   size=r(.018,.075)
   x=r(19,23)
   obj('Shingle',x,(x-14)*.125-.06,r(-10,30),size,size*.6,size,'1 1 1','stone')
 if river:
  for x,z in [(-2,4),(3,7),(-1,14),(0,19)]:obj('Boulder',x,-.5,z,1.3,1.4,1.3,'1 1 1','stone',1)
 head=f'LEVEL9 {len(rows)} -.42 .55 .8 5 60 1 0 1.1 .18 .32 .62 .62 .7 .76 .12 .1 .07 ""'
 (root/'Levels'/(scene+'.level')).write_text('\n'.join([head]+rows+['ASSETS 0','LOOK 1 .04 1.2 1 1 .6 1.2 .008 0 14 0','COMPONENTS '+str(len(comps))]+comps+['MIRRORS 1','CONTACT .6','SURFACES '+str(len(surfaces))]+surfaces)+'\n')




# A walk-in entry to the same coast. Keep the jetty spawn for the skiff.
levels=root/'Levels'
sea=(levels/'Ocean.level').read_text()
(levels/'Beach.level').write_text(sea.replace('"Player start" "" "" 0 0.12 -4','"Player start" "" "" 17 .55 14'))
# A neutral stepped bottom for checking attenuation, with a red post through the waterline.
rows=[]; comps=[]; surfaces=[]
obj('Player start',0,.12,-4,1,1,1,'1 1 1','')
obj('Deck',0,-.4,-5,18,1,6,'.35 .31 .27',body=1)
a=obj('Water',0,-3,6,16,6,16,'.06 .22 .24',rough=.06)
comps.append(f'{a} Water 5 detail 1 height .03 length 3 clear 3 foam 0')
for i,depth in enumerate([.1,.5,1,2,5]):
 obj('Shelf '+str(depth),0,-depth-.25,-.4+3.2*i,16,.5,3.2,'.55 .55 .55',body=1)
 for x,color in [(-1,'.04 .04 .04'),(1,'.94 .94 .94')]:
  obj('Tile',x,-depth+.01,-.4+3.2*i,1,.02+0.04,1,color)
obj('Red pole',2,-.25,4,.2,3,.2,'.8 .02 .01',body=1)
head=head.replace('LEVEL9 '+head.split()[1]+' ',f'LEVEL9 {len(rows)} ')
(levels/'Depth steps.level').write_text('\n'.join([head]+rows+['ASSETS 0','COMPONENTS 1']+comps)+'\n')
# Curved sand spit and an island. Geometry determines wet cells and the breaking band.
rows=[]; comps=[]; surfaces=[]
sea=True
obj('Player start',20,1.7,14,1,1,1,'1 1 1','')
obj('Sandbars',0,0,15,1,1,1,'1 1 1','@terrain',body=1)
a=obj('Cove',0,-5,300,1000,10,1000,'.03 .21 .27',body=1,rough=.075)
rows[a]=rows[a].replace(' 1 1 .6 .2 1 1 -1',' 1 1 .6 .2 1 0 -1')[:-1]+'1'
comps=[f'{a} Water 15 detail 1 height 1.15 length 19 speed 1 clear 6 foam .85 rings 1 splash 1 surf 1 beach_x 14 beach_z 15 spectrum .85 detect 1 curl 1 spray .85',f'{a} WaterVolumeComponent 0']
def elevation(x,z):
 line=12+3.1*math.sin(z*.32)+1.4*math.cos(z*.59)
 beach=(x-line)*.14
 island=1.28-.31*math.hypot((x-3)*1.25,z-24)
 return max(-4,beach,island)+.05*math.sin(1.7*z+.7*x)
for j in range(24):
 x=r(1,5);z=r(21,27);size=r(.12,.48)
 obj('Rock',x,elevation(x,z)-.15,z,size,size,size,'1 1 1','stone')
height=[' '.join(f'{elevation(i-64,j-49):.4f}' for i in range(129)) for j in range(129)]
layers='1 128 128'+(' 1 1 1 "../Assets/coast_sand_03Diffuse.jpg" 3'*4)
head=head.replace('LEVEL9 '+head.split()[1]+' ',f'LEVEL9 {len(rows)} ')
(levels/'Cove.level').write_text('\n'.join([head]+rows+['ASSETS 0','COMPONENTS 2']+comps+['TERRAIN 1',layers]+height+['0 0 0 '*129]*129+['MIRRORS 1','CONTACT .6'])+'\n')
