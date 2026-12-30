# Direct captures of the engine beside each other, only made smaller, with a label above.
import sys; from PIL import Image,ImageDraw,ImageFont
D='D:/Github/Engine/Docs/Lighting-study/results/'
import os; os.makedirs(D,exist_ok=True)
F=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',18)
def sheet(name,rows,W=960):
    H=W*9//16; n=len(rows[0]); c=Image.new('RGB',(W*n+4*(n-1),(H+28)*len(rows)),(24,24,24)); d=ImageDraw.Draw(c)
    for y,r in enumerate(rows):
        for x,(f,t) in enumerate(r):
            c.paste(Image.open('shots/'+f+'.png').convert('RGB').resize((W,H),Image.LANCZOS),(x*(W+4),y*(H+28)+28)); d.text((x*(W+4)+8,y*(H+28)+2),t,font=F,fill=(235,235,235))
    c.save(D+name,quality=90)
def two(a,b,t): return [(a,t+' — original'),(b,t+' — Natural light 32 m')]
sheet('forest.jpg',[two('base1/under10k','r32/under10k','Forest, 10,000 plants, in the shade'),two('base1/walk10k','r32/walk10k','Forest, 10,000 plants, the path')])
sheet('sky-sides.jpg',[two('base1/grayNoon','r32/grayNoon','Gray cubes at noon'),two('base1/graySunset','r32/graySunset','Gray cubes at sunset')])
sheet('street.jpg',[two('r0/streetMirrors','r32/streetMirrors','Wet street at night'),two('r0/streetTurned','r32/streetTurned','The doorway leaves the picture')])
sheet('walkway.jpg',[[('base1/walkwayOff','No RoomLight'),('base1/walkwayNoMirror','RoomLight, reflections 0'),('base1/walkwayRoom','RoomLight, as before and now')]],640)
W=[('1-sunrise','7:00'),('2-noon','12:00'),('3-partcloud','14:00, half cloud'),('4-sunset','17:12'),('5-night','23:00'),('6-overcast','12:00, overcast'),('7-rain','12:00, rain')]
sheet('weather.jpg',[two('w0/'+a,'w32/'+a,t) for a,t in W],720)
sheet('weather-change.jpg',[[(s+f'/change-{i}',f'{t}, {i} s') for i in range(6)] for s,t in (('w0','original'),('w32','Natural light'))],480)
sheet('fog-lamp-off.jpg',[[('trail1/lamp-off-8','8 pictures after the lamp went out — before'),('trail2/lamp-off-8','the same — now'),('trail2/lamp-off-goal','as it should be')]],640)
sheet('rooms.jpg',[[(f'rooms3/{v}-{m}',f'{v}, {t}') for m,t in ((0,'original'),(32,'Natural light 32 m'),(200,'RoomLight, spacing 1 m'))] for v in ('door','closed','outside')],640)
