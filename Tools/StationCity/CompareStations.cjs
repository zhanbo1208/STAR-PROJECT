// node Tools/StationCity/CompareStations.cjs <TideportViews directory> <output.html>
// Embed original PNG and unmodified UE captures. The album works offline after moving it.
const fs = require('node:fs')
const path = require('node:path')
const [frames, out, flag, oldFolder] = process.argv.slice(2)
const gardens=flag==='--botanical'
const upper=flag==='--upper'
if (flag && !gardens && !upper) throw Error('Expected --botanical or --upper [previous captures]')
if (!frames || !out) throw Error('Expected a TideportViews folder and output file')
const art = path.resolve(__dirname, '../../ArtSource/Concepts/Tideport/Stations')
const stops = [
  ['L02','子午仪','Meridian Observatory','西窗线 · A27','L02-observatory','#90caf7',
   '从站厅上楼，先看黄铜刻度环与星点穹顶。沿书墙旁的楼梯登上二层，能从栏杆上方看到仪器的转轴和窗外。',[['Transit','站厅'],['L02','星点穹顶'],['Gallery','书廊二层']]],
  ['L03','果庭','Orchard Court','西窗线 · A32','L03-orchard','#cfdb82',
   '果饮台围着一棵结果的橘树。站在种植床和果筐之间，能看见遮阳帆下的叶影。',[['L03','种植庭'],['Harvest','果饮台']]],
  ['L04','潮池','Tidal Pools','西窗线 · A37','L04-tidal','#86daca',
   '沿木栈道走到环形水池。水从上层溢流堰落下，穿过植生岛之间。站名挂在检修桥外侧。',[['L04','池畔'],['Weir','跌水']]],
  ['L05','静湾','Stillwater Bay','西窗线 · A42','L05-stillwater','#c4b6ec',
   '从池畔回望弧形书座。阅读灯靠近水面，低处能同时看见树、灯和它们的倒影。',[['L05','镜池'],['Library','弧形书座']]],
  ['A','玻璃花园','Glass Garden','跨区线 · A 站','A-glass-garden','#7ad3b7',
   '从银杏水街沿下层换乘廊直走，到廊尾右转上坡。进入高窗下的温室，再回头看跨区列车停靠。',[['A','站台'],['Conservatory','悬吊温室'],['Train','上车口']]],
  ['B','窑市','Kiln Market','跨区线 · B 站','B-kiln-market','#ed9963',
   '下车后进入站台侧厅，沿陶土烟罩下的吧台走到瓷器架。穿过横廊可以前往市场和总装船坞。',[['FoodCourt','陶器与食档'],['B','站台'],['Market','市场入口']]],
  ['01','灯庭','Lantern Court','Lift 01 · 生活区','lift-lantern','#ffd28a',
   '从电梯步行到公共餐桌旁。灯笼从三层回廊之间盘旋而下，栏杆后是住宅外廊。',[['Court','灯庭中庭']]],
  ['Y','总装船坞','Keel Yard','窑市 · 步行连桥','yard-keel','#e7b67c',
   '从窑市方向先看船的全长。穿过封闭连桥，可以站在吊具下方，隔着玻璃近看 MYS 04 的分段船肋和舱板。',[['Yard','远端观船台'],['Keel','近船侧廊']]],
  ['H','主轴大厅','Central Hall','Lift 01 · 固定主轴','lift-hub','#a9c1ee',
   '从收发舱沿地面引导线抵达大厅。环状支撑跨过原有楼梯、路牌和星图台，中央星图可操作。',[['Hub','星图台']]],
  ['D','Dock 01','Dock 01 gallery','固定段 · 气闸内侧','dock-01','#9ac9d9',
   '穿过增压气闸后，沿扶手和地灯前进。三跨压力窗外停着邻泊位接驳船。',[['Dock','登船廊'],['Shuttle','舷窗']]]
]
// Optional fourth argument supplies earlier fixed-camera captures for the comparison tab.
const gardenStops = [
  ['L03','果庭','Orchard Court','西窗线 · A32','01-Orchard','#e7c671',
   '沿窗边的果树槽走到果饮台。橘树下混种万寿菊和蕨类，向上看是木格茶廊和垂下来的花枝。',[['Groves','回望'],['Canopy','树冠下'],['L03','全景'],['Citrus','果槽'],['Harvest','果饮台'],['Press','台面'],['Balcony','茶廊']]],
  ['A','玻璃花园','Glass Garden','跨区线 · A 站','02-Glass','#9ad3ae',
   '沿站台旁的弧形木座走到扇形窗前。三座悬空温室之间架起连桥，地面的玉兰花池向列车一侧展开。',[['Conservatory','温室'],['A','列车'],['Aisle','座椅'],['Winter','穹顶'],['Petals','玉兰'],['Pergola','园间步道']]],
  ['Y','总装船坞','Keel Yard','窑市 · 观船台','04-Keel','#f3aa75',
   '由远端观船台走到接合工位。观察承重拱架、船肋内的三层检修廊、管夹、吊具与船底承托架。',[['Yard','远台'],['Cradle','装配全景'],['Hull','检修廊与吊臂'],['Keel','船首']]],
  ['L','换乘廊','Transfer Gallery','L01 至 A 站 · 下层','03-Promenades','#8ad9bf',
   '八段换乘廊的灯笼和绿植沿两侧扶手铺开。走到尽头右转上坡可到玻璃花园。西窗线各站在候车处也种有花草。',[['Link','走廊'],['Hallway','西窗线候车区']]],
  ['B','窑市','Kiln Market','跨区线 · B 站','03-Promenades','#e29579',
   '从跨区站的陶土烟罩下走到街面，沿布篷找到亮着暖灯的陶器摊。',[['Market','街面'],['Workshop','陶器'],['B','站牌'],['FoodCourt','食档']]],
  ['01','灯庭','Lantern Court','Lift 01 · 生活区','03-Promenades','#f1cc88',
   '三层外廊下垂着开花的藤蔓，和公共餐桌旁玉兰树下的小花园相互呼应。',[['Court','中庭']]],
  ['L04','潮池','Tidal Pools','西窗线 · A37','03-Promenades','#7dded5',
   '水生鸢尾和花穗围着环形溢流堰生长。检修桥两端的藤蔓倒映在池中。',[['L04','水庭'],['Weir','跌水']]],
  ['L05','静湾','Stillwater Bay','西窗线 · A42','03-Promenades','#cbb4ec',
   '阅读区的灯光映在镜池中，玉兰树下增加了蕨类和绣球花。',[['L05','镜池'],['Library','书座']]],
  ['L02','子午仪','Meridian Observatory','西窗线 · A27','L02-observatory','#8ecaee',
   '书廊临空的一侧挂上垂藤。沿楼梯上二层可以近看仪器的刻度。',[['Transit','仪器'],['Gallery','书廊']]]
]
const upperStops = [
  ['L03','果庭木梯','Tea Gallery Stair','西窗线 · 果庭站厅','01-TeaApproach','#e8bf76',
   '从果庭站厅沿果饮台旁的木梯上楼。中间平台可以回看橘树，梯顶的纸灯下是茶廊入口。',
   [['TeaEntry','站厅'],['TeaSteps','楼梯口'],['TeaRise','上行'],['TeaHall','果饮台'],['TeaLanding','梯顶']]],
  ['2F','果庭茶廊','Tea Gallery','果庭 · 二层','02-TeaRoom','#f5d397',
   '从楼梯顶转入茶廊，沿窗走过茶席和茶柜。尽头的长凳旁有一段横廊，可以俯看果饮台和树冠。',
   [['TeaRoom','茶廊'],['TeaTray','茶席'],['TeaBar','茶柜'],['TeaReturn','横廊'],['TeaLookout','俯瞰']]],
  ['A','温室连桥','Garden Bridge','跨区线 · 玻璃花园站厅','03-SkyApproach','#99dfca',
   '在玻璃花园的站厅找到温室路牌，沿玻璃墙上楼。从梯顶横桥走到分岔口，往两侧分别通向蕨园和玉兰室。',
   [['SkySteps','石梯'],['SkyEntry','玉兰树下'],['SkyRise','休息平台'],['SkyHall','回望站厅'],['SkyBridge','横桥']]],
  ['A2','悬空温室','Suspended Conservatories','玻璃花园 · 二层','04-SkyRoom','#8dd7b4',
   '穿过蕨园能看到育苗室的橘树和站厅的大钟。沿连桥走向另一端，拱门内是围绕白玉兰的弧形木座。',
   [['SkyRoom','蕨园'],['SkyLab','育苗台'],['SkyCross','拱门'],['SkyNursery','橘树'],['SkyDesk','培植灯'],['SkyBloom','玉兰'],['SkyDome','天窗']]]
]
const embed = (f, mime) => 'data:image/' + mime + ';base64,' + fs.readFileSync(f).toString('base64')
const concepts={}, previous={}
const entries = (upper?upperStops:gardens?gardenStops:stops).map(([id, name, en, route, ref, color, desc, photos]) => ({
  id, name, en, route, color, desc, concept:ref,
  views:photos.map(([file,label]) => {
    const folder=upper?path.join(art,'../Upper'):/^\d\d-/.test(ref)?path.join(art,'../Botanical'):art
    concepts[ref]??=embed(path.join(folder,ref+'.png'),'png')
    const old=oldFolder&&path.join(oldFolder,file+'.jpg')
    if(old && fs.existsSync(old))previous[file]=embed(old,'jpeg')
    return {file,label,url:embed(path.join(frames,file+'.jpg'),'jpeg')}
  })
}))
const plan=upper?embed(path.resolve(__dirname,'../../Docs/TideportUpper.svg'),'svg+xml'):''
const html = `<!doctype html>
<html lang="zh-Hans"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>子午线站 · 概念与实景</title>
<style>
:root{color-scheme:dark;--accent:#eec78e;--line:#314447;--muted:#a6bdbf}
*{box-sizing:border-box}body{background:#0b191b;color:#f9f3e6;font:15px/1.7 "Microsoft YaHei UI",sans-serif;margin:auto;padding:clamp(14px,3.4vw,60px);max-width:2100px}
button{font:inherit;cursor:pointer;color:inherit;border:0;background:transparent;line-height:1.65;padding:7px 15px;border-radius:5px}button:hover,button:focus-visible{background:#294247}
nav,header,footer,.row,#tools,figcaption,.hero,.joy{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
header,footer,figcaption,.row{justify-content:space-between}header{padding:0 0 18px;border-bottom:1px solid var(--line)}
.mono,header span,figcaption span:last-child{font:12px/1.55 Consolas,monospace;letter-spacing:1.7px;color:var(--muted)}header strong{letter-spacing:.22em;font-size:18px}
nav{padding:20px 0 18px;gap:6px}nav button{padding:6px 12px;color:#b6c8c8;background:#112628}nav small{color:var(--c);font:14px/1.4 Consolas;margin-right:8px}
nav button[aria-pressed=true],nav button[aria-pressed=true] small{background:var(--c);color:#112023;font-weight:700}
h1{display:inline;margin:0;letter-spacing:.04em;font-size:clamp(25px,2.25vw,46px)}h1+span{font:15px/1.2 Arial,sans-serif;letter-spacing:.05em;color:var(--accent)}
#route{font-size:13px;letter-spacing:.13em;color:var(--accent)}.row{margin-bottom:12px;align-items:flex-end}
#tools{gap:8px}.group{padding:3px;background:#102326;border:1px solid var(--line);border-radius:9px}
.group button{font-size:14px;margin:0 1px;padding:5px 13px}.group button[aria-pressed=true]{color:var(--accent);background:#2a4140}
#pictures{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));align-items:start;gap:15px}#pictures.single{grid-template-columns:minmax(0,1fr);max-width:1440px;margin:auto}
figure{margin:0}img{display:block;width:100%;height:auto;cursor:zoom-in;border-radius:6px;background:#091314;object-fit:contain;aspect-ratio:16/9}figure[hidden]{display:none}
figcaption{padding:7px 1px;color:var(--accent);font-size:14px}p{margin:12px 0 20px;color:#d8e5df;max-width:76em;letter-spacing:.02em}
footer{border-top:1px solid var(--line);padding-top:17px;color:var(--muted);font-size:13px}kbd{padding:3px 7px;border-radius:4px;background:#253f41;color:#fff}
dialog{background:#081113;border:none;max-width:100%;max-height:100%;padding:0;margin:auto}dialog::backdrop{background:#000e}dialog img{cursor:zoom-out;max-width:100vw;max-height:100dvh;height:auto;aspect-ratio:auto}dialog button{position:fixed;top:15px;right:15px;background:#0d2427dd;font-size:20px}
@media(max-width:950px){#pictures{grid-template-columns:minmax(0,1fr)}nav{gap:4px;padding:13px 0}nav button{font-size:13px;padding:4px 7px}nav small{margin-right:4px;font-size:12px}.hero{gap:6px 10px}header{gap:4px}h1+span{font-size:13px}.group button{font-size:13px;padding:4px 9px}figcaption span:last-child{font-size:10px}footer{gap:6px}}
details{margin:0 0 18px}summary{color:var(--accent);cursor:pointer;width:fit-content}details img{display:block;margin:12px auto;max-width:100%}
</style>
<header><strong>远星　/　子午线站</strong><span>MERIDIAN　·　HABITAT TRANSIT　/　${String(entries.length).padStart(2,"0")}</span></header>
<nav aria-label="选择场景" id="nav"></nav>
<div class="row"><div><div id="route"></div><div class="hero"><h1 id="name"></h1><span id="en"></span></div></div>
<div id="tools"><div id="views" class="group"></div><div class="group" id="mode"></div></div></div>
<div id="pictures">
<figure id="concept"><img id="source" tabindex="0"><figcaption><span id="refLabel">概念图</span><span id="refType">CONCEPT ART</span></figcaption></figure>
<figure id="real"><img id="game" tabindex="0"><figcaption><span id="caption"></span><span>UE 5.8　/　WINDOWS</span></figcaption></figure>
</div>
<p id="desc"></p>
${upper?`<details><summary>查看楼梯入口和二层步行路线图</summary><img src="${plan}" alt="从站厅走到茶廊和温室"></details>`:""}
<footer><div><kbd>F10</kbd>　游戏内搜索 <b>Tideport</b> 前往各站　 ·　点击图片放大，按左右方向键切换站点</div>
<div class="joy"><button id="prev">← 上一站</button><span class="mono" id="counter"></span><button id="next">下一站 →</button></div></footer>
<dialog id="zoom"><img id="large"><button aria-label="关闭">×</button></dialog>
<script>
const entries=${JSON.stringify(entries)}
const art=${JSON.stringify(concepts)},old=${JSON.stringify(previous)}
const $=id=>document.getElementById(id)
let i=Math.max(0,entries.findIndex(e=>e.id===location.hash.slice(1))),v=0,m=0
const nav=$('nav')
function tab(parent,label,active,click){
  const b=document.createElement('button')
  b.textContent=label
  b.setAttribute('aria-pressed',String(active))
  b.onclick=click
  parent.append(b)
  return b
}
entries.forEach((s,k)=>{
  const b=tab(nav,s.name,k===i,()=>go(k))
  b.style.setProperty('--c',s.color)
  const tag=document.createElement('small')
  tag.textContent=s.id
  b.prepend(tag)
})
const modes=['对照','游戏实拍','概念图']
if(Object.keys(old).length)modes.push('精修前后')
modes.forEach((label,k)=>tab($('mode'),label,m===k,()=>{
  if(k===3&&!old[entries[i].views[v].file])v=entries[i].views.findIndex(p=>old[p.file])
  m=k
  draw()
}))
function draw(){
 const e=entries[i],f=e.views[v]
 document.documentElement.style.setProperty('--accent',e.color)
 for(const k of ['name','en','desc','route'])$(k).textContent=e[k]
 $('counter').textContent=String(i+1).padStart(2,'0')+' / '+String(entries.length).padStart(2,'0')
 for(const [index,b] of [...nav.children].entries())b.setAttribute('aria-pressed',String(index===i))
 for(const [index,b] of [...$('mode').children].entries()){
    b.setAttribute('aria-pressed',String(index===m))
    b.hidden=index===3 && !e.views.some(p=>old[p.file])
 }
 $('views').replaceChildren()
 $('views').hidden=e.views.length<2 || m===2
 e.views.forEach((p,k)=>{
    if(m!==3 || old[p.file])tab($('views'),p.label,k===v,()=>{v=k;draw()})
 })
 $('source').src=m===3?old[f.file]:art[e.concept]
 $('refType').textContent=m===3?'PREVIOUS BUILD':'CONCEPT ART'
 $('refLabel').textContent=m===3?'上一版游戏实拍':e.concept==='03-Promenades'?'沿线四处空间的设计草图':'概念图'
 $('source').alt=e.name+' · '+$('refLabel').textContent
 $('game').src=f.url
 $('game').alt=e.name+' · '+f.label
 $('pictures').classList.toggle('single',m===1 || m===2)
 $('concept').hidden=m===1
 $('real').hidden=m===2
 $('caption').textContent=(m===3?'本次精修　/　':'游戏实拍　/　')+f.label
}
function go(k){
 i=(k+entries.length)%entries.length
 v=m===3?entries[i].views.findIndex(p=>old[p.file]):0
 if(v<0){m=0;v=0}
 draw()
 history.replaceState(null,'','#'+entries[i].id)
}
for(const photo of [$('source'),$('game')]){
 photo.onclick=()=>{$('large').src=photo.src;$('large').alt=photo.alt;$('zoom').showModal()}
 photo.onkeydown=e=>{if(e.key==='Enter')photo.click()}
}
$('zoom').onclick=()=>$('zoom').close()
$('prev').onclick=()=>go(i-1)
$('next').onclick=()=>go(i+1)
document.addEventListener('keydown',e=>{
 if($('zoom').open || e.altKey || e.ctrlKey)return
 if(e.key==='ArrowLeft')go(i-1)
 if(e.key==='ArrowRight')go(i+1)
})
draw()
</script></html>`
fs.writeFileSync(out,html)
console.log(Object.keys(concepts).length,'concepts,',entries.flatMap(e=>e.views).length,'views,',fs.statSync(out).size,'bytes')
