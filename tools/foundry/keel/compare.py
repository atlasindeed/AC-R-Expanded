"""Build a local comparison from two sibling sets of Blender renders."""
import base64, sys
from pathlib import Path

old, new = map(Path,sys.argv[1:])
views={'hero':'Three-quarter','front':'Front','side':'Side','rear':'Rear'}
html="""<!doctype html><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1">
<title>K-17 / Armor studies</title>
<style>
body{color:#e3e4df;background:#0e1214;font:16px system-ui;margin:3vw}
small{letter-spacing:3px;color:#cfaa70}h1{font-size:clamp(20px,3vw,34px);margin:10px 0 22px}
button{padding:9px 13px;border:1px solid #475554;color:inherit;background:#1d272b;cursor:pointer}
button.active{background:#d1b984;color:#181916}
section{display:grid;grid-template-columns:1fr 1fr;gap:1vw;margin:17px 0}
figure{margin:0;background:#060809;overflow:hidden;position:relative}
img{display:block;width:100%}figcaption{position:absolute;top:5%;left:5%;color:#efe2bd;font-weight:bold}
.close img{transform:scale(1.65);transform-origin:50% 29%}
@media(max-width:650px){section{grid-template-columns:1fr}button{padding:7px}}
</style>
<small>FOUNDRY &nbsp; / &nbsp; K-17 SILT</small><h1>Upper armor study</h1>
<nav>"""
for view,label in views.items():
    html+=f'<button onclick="showView(this)" data-view="{view}">{label}</button>'
html+=''' <button onclick="document.body.classList.toggle('close');this.classList.toggle('active')">Detail</button></nav>'''
for view in views:
    html+=f'<section id="{view}">'
    for folder,label in [(old,'S1L / Original'),(new,'S1M / Swept')]:
        data=base64.b64encode((folder/(view+'.png')).read_bytes()).decode()
        html+=f'<figure><img alt="{label} {view}" src="data:image/png;base64,{data}"><figcaption>{label}</figcaption></figure>'
    html+='</section>'
html+='''Matched Blender cameras and lighting · 16 shared mounts
<script>function showView(b){
 document.querySelectorAll('[data-view]').forEach(el=>el.classList.toggle('active',el===b));
 document.querySelectorAll('section').forEach(el=>el.style.display=el.id===b.dataset.view?'grid':'none')
}showView(document.querySelector('button'))</script>'''
(new/'compare.html').write_text(html)
