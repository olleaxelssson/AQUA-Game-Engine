import json,urllib.request,concurrent.futures,hashlib
from pathlib import Path
out=Path('Projects/Water/Assets')
def get(url):
 return urllib.request.urlopen(urllib.request.Request(url,headers={'User-Agent':'AQUA-water-import/1.0'}),timeout=30).read()
def load(name):
 data=json.loads(get('https://api.polyhaven.com/files/'+name))
 info=json.loads(get('https://api.polyhaven.com/info/'+name))
 print(name,info['authors'],info.get('dimensions'))
 for m in ['Diffuse','nor_dx']:
  f=data[m]['1k']['jpg']
  b=get(f['url'])
  assert hashlib.md5(b).hexdigest()==f['md5']
  (out/(name+m+'.jpg')).write_bytes(b)
with concurrent.futures.ThreadPoolExecutor(4) as pool:
 list(pool.map(load,['river_small_rocks','coast_sand_03','brown_mud_02']))
