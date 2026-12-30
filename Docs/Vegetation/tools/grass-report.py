"""Run after CompareGrass.ps1 -Measure -Pictures. Needs FFmpeg, with drawtext, on PATH."""
import csv
from pathlib import Path
import statistics
import subprocess
import sys

work = Path(sys.argv[1]).resolve()
out = work / "report"
out.mkdir(exist_ok=True)
views = {"edge": "Meadow edge", "trail": "Woodland trail", "wet": "Wetland road"}
styles = ["Current", "Geometry", "Hybrid"]
sets = ["DEF", "GHI"]
colors = ["ccdae6", "aeeb8a", "f7c37c"]


def lines(file):
    b = (work / file).read_bytes()
    for line in b.decode("utf-16" if b.startswith(b"\xff\xfe") else "utf-8-sig").splitlines():
        if line.strip():
            yield line.split()


def measurements():
    data = {}
    for trial in ["DEFGHI", "IHGFED"]:
        for row in lines(trial + ".txt"):
            if row[0] == "COVER":
                plants = int(row[2])
            if row[0] == "TIME":
                assert row[1:5] == ["d3d11", "1920", "1080", "walk"]
                data.setdefault(row[5], []).append([float(row[i]) for i in [8, 10, 12]] + [plants])
    counts = {r[1]: int(r[2]) for r in lines("counts.txt") if r[0] == "COLOR"}
    with open(out / "walks.csv", "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["view", "types", "version", "run", "median GPU ms", "p95 GPU ms", "median CPU submission ms", "cover plants", "start color triangles"])
        for view in views:
            for group, n in zip(sets, [4, 15]):
                for letter, name in zip(group, styles):
                    key = view + "-" + letter
                    assert len(data[key]) == 2
                    for i, values in enumerate(data[key]):
                        writer.writerow([view, n, name, i+1, *values, counts[key]])
                    data[key] = [statistics.mean(vals) for vals in zip(*data[key])] + [counts[key]]
    return data


def ffmpeg(args):
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", *args], cwd=work, check=True)


def label(text, x, y, size, color="f4f6ed"):
    return f"drawtext=fontfile='C\\:/Windows/Fonts/segoeuib.ttf':text='{text}':x={x}:y={y}:fontsize={size}:fontcolor=0x{color}"


def strip(paths, tags, dest, video=False, crop="", heading=""):
    args, filters = [], []
    for i, path in enumerate(paths):
        if video:
            args += ["-framerate", "20", "-start_number", "100"]
        args += ["-i", path]
        filters.append(f"[{i}:v]{crop}scale=640:-2:flags=lanczos,setsar=1[p{i}]")
    labels = [label(tag, i*640+22, 18, 27, colors[i]) for i, tag in enumerate(tags)]
    if heading:
        labels.append(label(heading, 22, "h-48", 24))
    stack = "".join(f"[p{i}]" for i in range(len(paths)))
    filters.append(stack + f"hstack=inputs={len(paths)},pad=iw:ih+{124 if heading else 64}:0:64:0x101c21," + ",".join(labels))
    args += ["-filter_complex", ";".join(filters)]
    if video:
        args += ["-an", "-c:v", "libx264", "-preset", "fast", "-crf", "16", "-pix_fmt", "yuv420p", "-movflags", "+faststart"]
    else:
        args += ["-frames:v", "1", "-q:v", "2", "-pix_fmt", "yuvj444p"]
    ffmpeg(args + [str(out / dest)])


def media(data):
    for group, n in zip(sets, [4, 15]):
        for view, title in views.items():
            tags = [f"{style}     {data[view+'-'+letter][0]:.2f} ms" for style, letter in zip(styles, group)]
            strip([f"still/{view}-{c}.png" for c in group], tags, f"{view}-{n}.jpg",
                  heading=f"{title}    /    {n} grass types    /    GPU time per frame at 1080p    /    Lower is faster")
    for step in ["middle", "far", "reed"]:
        strip([f"still/{step}-{c}.png" for c in "DEF"], styles, step + ".jpg",
              heading="Enlarged detail meshes    /    " + {"middle": "Middle distance", "far": "Far distance", "reed": "Far reeds"}[step])
    strip(["checks/stand0-I.png", "checks/wind0-I.png", "checks/bent0-I.png"],
          ["Standing", "Gust", "After contact"], "bend.jpg", crop="crop=1280:410:0:155,",
          heading="Hybrid    /    Each panel shows young, healthy, old, dry and trampled grass from left to right")
    for view in ["edge", "feet"]:
        strip([f"motion/{view}-{c}-%03d.png" for c in "GHI"], styles, view + ".mp4", True,
              crop="crop=720:720:280:0,", heading="15 grass types    /    " + ("Walking into the meadow" if view == "edge" else "Foot pressure moves from the path into the grass"))
    strip(["control/feet-I-%03d.png", "motion/feet-I-%03d.png"], ["Wind only", "Wind and foot pressure"], "contact.mp4", True,
          heading="Hybrid    /    Same wind and camera")


def viewer(data):
    rows = []
    for view, title in views.items():
        for group, n in zip(sets, [4, 15]):
            cells = []
            for letter, name, color in zip(group, styles, colors):
                gpu, p95, cpu, roots, tris = data[view + "-" + letter]
                cells.append(f'<td><b>{gpu:.2f} ms</b><div style="width:{gpu*6:.1f}%;background:#{color}"></div>'
                             f'<small>{p95:.2f} p95 · {cpu:.2f} CPU · {tris/1e6:.2f}M tris</small></td>')
            rows.append(f'<tr><th>{title} <small>× {n}</small></th>{"".join(cells)}</tr>')
    page = """<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>AQUA · Grass trials</title>
<style>
*{box-sizing:border-box}body{max-width:1540px;margin:auto;padding:3vw;background:#101c21;color:#f4f6ed;font:17px/1.45 'Segoe UI',sans-serif}
h1{font-size:clamp(28px,4vw,54px);line-height:1.08;margin:.3em 0}small,p{color:#b4c6cc}strong,a{color:#aeeb8a}
select,button{padding:.5em .9em;font:inherit;color:inherit;background:#20323a;border:1px solid #49616d;border-radius:6px;margin:.25em 0;cursor:pointer}
figure{margin:0}figcaption{padding:10px 0;font-weight:600}img,video{width:100%;display:block}
section{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;margin-bottom:12px}
section a{overflow:hidden;cursor:zoom-in}section img{transform-origin:var(--at,50% 50%);transform:scale(var(--z,1))}
table{border-collapse:collapse;width:100%;text-align:left;white-space:nowrap}td,th{padding:12px;border-bottom:1px solid #344850}td{width:27%}td div{height:5px;margin:6px 0}
article{overflow:auto}video{margin:1em auto} @media(max-width:700px){section{grid-template-columns:1fr}}
</style>
<strong>AQUA ENGINE &nbsp; / &nbsp; VEGETATION</strong><h1>Grass at three levels of detail</h1>
<p>RTX 3050 OEM · Direct3D 11 · 1920 × 1080 · 30 December 2026</p>
<select id="scene" aria-label="View"></select> <select id="group" aria-label="Grass types"><option value="GHI">15 grass types</option><option value="DEF">4 grass types</option></select>
<button id="zoom">Zoom together ×3</button>
<section id="frames"></section>
<p>Move across any image to inspect the same area in all three views. Click an image for its original PNG. The isolated meshes are enlarged for inspection.</p>
<h2>Whole-frame GPU time</h2><p>Lower is faster. Each cell shows the mean of two walk medians, then GPU p95 and CPU submission in ms, and color-pass triangles at the starting camera.</p>
<article><table><thead><tr><th>Walk × grass types</th><th>Current</th><th>Geometry</th><th>Hybrid</th></tr></thead><tbody>ROWS</tbody></table></article>
<p>Each walk covers 360 frames. The second run reverses the order of the six versions. Both alternatives also simplify distant reeds in the wetland. <a href="walks.csv">Download run data</a></p>
<h2>Movement and contact</h2><img src="bend.jpg" alt="Standing, wind and pressed grass">
<video controls muted loop playsinline src="contact.mp4"></video><video controls muted loop playsinline src="edge.mp4"></video><video controls muted loop playsinline src="feet.mp4"></video>
<script>
const scene=document.querySelector('#scene'),group=document.querySelector('#group'),frames=document.querySelector('#frames'),zoom=document.querySelector('#zoom');
for(const [id,title] of Object.entries({edge:'Meadow edge',trail:'Woodland trail',wet:'Wetland road',meadowLow:'At grass height',middle:'Middle mesh',far:'Far mesh',reed:'Far reeds',stand0:'Near lineup',stand1:'Middle lineup',stand2:'Far lineup',bent2:'Far after contact'}))scene.add(new Option(title,id));
function show(){
 const v=scene.value,lab=/^(stand|bent)/.test(v),mesh=['middle','far','reed'].includes(v);
 group.hidden=lab||mesh;frames.replaceChildren();
 [...(lab?'GHI':mesh?'DEF':group.value)].forEach((letter,i)=>{
   const fig=document.createElement('figure'),path='../'+(lab?'checks/':'still/')+v+'-'+letter+'.png',title=['Current','Geometry','Hybrid'][i];
   fig.innerHTML='<figcaption>'+title+'</figcaption><a target="_blank" href="'+path+'"><img alt="'+title+'" src="'+path+'"></a>';
   fig.querySelector('a').onpointermove=e=>{const r=e.currentTarget.getBoundingClientRect();frames.style.setProperty('--at',100*(e.clientX-r.left)/r.width+'% '+100*(e.clientY-r.top)/r.height+'%')};
   frames.append(fig)
 })
}
zoom.onclick=()=>{const on=frames.style.getPropertyValue('--z')!=='3';frames.style.setProperty('--z',on?'3':'1');zoom.textContent=on?'Reset zoom':'Zoom together ×3'};
scene.onchange=group.onchange=show;show()
</script>"""
    (out / "index.html").write_text(page.replace("ROWS", "".join(rows)), encoding="utf-8")


if __name__ == "__main__":
    data = measurements()
    media(data)
    viewer(data)
