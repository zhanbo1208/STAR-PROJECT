"use strict";
const $ = id => document.getElementById(id);
const atlas = WeatherRecording;
const fields = ["Ground temperature (K)","Air temperature (K)","East wind (m/s)","North wind (m/s)","Surface pressure (Pa)","Air density (kg/m³)","Suspended mineral (kg/m²)","Aerosol optical depth","550 nm extinction (km⁻¹)","Solar incidence cosine","Atmospheric heat (J/m²)"];
const format = x => Number.isFinite(x) ? (Math.abs(x)>1e5 || (x!==0 && Math.abs(x)<0.001) ? x.toExponential(3) : Number(x.toPrecision(5)).toString()) : "—";
let recording, comparison, lon = 0, lat = 0;
const canvas = $("map"), ctx = canvas.getContext("2d");
function addOptions(id, values) { values.forEach((v,i) => $(id).add(new Option(v,String(i)))); }
addOptions("body",atlas.names);
addOptions("field",fields);
function gridFrame() {
    const body = recording.bodies[+$("body").value];
    $("frame").max = body.frames.length-1;
    return [body,body.frames[+$("frame").value]];
}
function row(table,values) {
    const r=table.insertRow();
    values.forEach(v => {r.insertCell().textContent=v;});
}
function draw() {
    if (!recording) return;
    const [body,frame]=gridFrame(), k=+$("field").value, rings=recording.rings;
    const {width:w,height:h}=canvas;
    const values=frame.cells.map(c=>c[k]);
    const lo=Math.min(...values),hi=Math.max(...values), scale=hi-lo;
    const palette=[[40,59,117],[43,134,142],[233,212,149]];
    const colors=values.map(v=>{
        const t=scale ? (v-lo)/scale : 0.5;
        const band=t<0.5?0:1, f=2*t-band;
        return palette[band].map((p,i)=>Math.round(p+(palette[band+1][i]-p)*f));
    });
    const image=ctx.createImageData(w,h);
    for(let y=0;y<h;y++) for(let x=0;x<w;x++){
        const latitude=90-(y+.5)*180/h, longitude=(x+.5)*360/w-180;
        const color=colors[atlas.indexAt(rings,longitude,latitude)];
        const i=4*(y*w+x);
        image.data[i]=color[0];image.data[i+1]=color[1];image.data[i+2]=color[2];image.data[i+3]=255;
    }
    ctx.putImageData(image,0,0);
    ctx.strokeStyle="rgba(255,255,255,.88)";ctx.lineWidth=1.6;ctx.beginPath();
    // For the exceptional equatorial sun the terminator is a pair of meridians.
    const [sx,sy,sz]=frame.sun;
    if(Math.abs(sz)<1e-9){
        for(const sign of [-1,1]){
            const d=(Math.atan2(sy,sx)+sign*Math.PI/2)*180/Math.PI;
            const x=(((d+180)%360+360)%360)*w/360;ctx.moveTo(x,0);ctx.lineTo(x,h);
        }
    }else{
        for(let x=0;x<=w;x++){
            const l=(x*360/w-180)*Math.PI/180;
            const d=Math.atan(-(sx*Math.cos(l)+sy*Math.sin(l))/sz);
            const y=h*(.5-d/Math.PI);if(x===0)ctx.moveTo(x,y);else ctx.lineTo(x,y);
        }
    }
    ctx.stroke();
    ctx.strokeStyle="rgba(9,23,35,.8)";ctx.lineWidth=1.3;ctx.beginPath();
    const stride=Math.max(1,rings/6);
    for(let r=0;r<rings;r+=stride) for(let j=0;j<rings*2;j+=stride){
        const i=1+r*2*rings+j, n=atlas.center(rings,i), cell=frame.cells[i], speed=Math.hypot(cell[2],cell[3]);
        if(speed<1e-7) continue;
        const x=(Math.atan2(n[1],n[0])/(2*Math.PI)+.5)*w, y=(.5-Math.asin(n[2])/Math.PI)*h;
        const dx=cell[2]/speed,dy=-cell[3]/speed, tx=x+5*dx,ty=y+5*dy;
        ctx.moveTo(x-4*dx,y-4*dy);ctx.lineTo(tx,ty);
        ctx.lineTo(tx-3*dx+2*dy,ty-3*dy-2*dx);ctx.moveTo(tx,ty);ctx.lineTo(tx-3*dx-2*dy,ty-3*dy+2*dx);
    }
    ctx.stroke();ctx.strokeStyle="white";ctx.lineWidth=2;ctx.beginPath();ctx.arc((lon+180)/360*w,(90-lat)/180*h,5,0,2*Math.PI);ctx.stroke();
    $("time").textContent=format(frame.time_s/3600)+" h";$("maptitle").textContent=body.name+" · "+fields[k];
    $("low").textContent=format(lo);$("high").textContent=format(hi);
    const index=atlas.indexAt(rings,lon,lat);
    $("coordinate").textContent="Cell "+index+" · "+lat.toFixed(1)+"° latitude, "+lon.toFixed(1)+"° longitude";
    const sample=$("cell").tBodies[0];sample.replaceChildren();fields.forEach((f,i)=>row(sample,[f,format(frame.cells[index][i])]));
    const series=$("series");series.replaceChildren();
    for(const frame of body.frames){
        const target=comparison?.bodies[body.id].frames.find(f=>f.time_s===frame.time_s);
        const ground=atlas.mean(frame,0);
        row(series,[frame.time_s/3600,ground,atlas.mean(frame,1),atlas.mean(frame,10),
            atlas.mean(frame,6)*frame.cells.length*body.area_m2,frame.mineral_kg,target ? ground-atlas.mean(target,0):NaN].map(format));
    }
    $("status").textContent=recording.configuration+" · "+frame.cells.length+" equal-area cells per planet · prerecorded solver output";
}
["body","field","frame"].forEach(id=>$(id).addEventListener("input",draw));
canvas.addEventListener("click",e=>{const b=canvas.getBoundingClientRect();lon=(e.clientX-b.left)*360/b.width-180;lat=90-(e.clientY-b.top)*180/b.height;draw();});
canvas.addEventListener("keydown",e=>{
    const delta={ArrowUp:[0,5],ArrowDown:[0,-5],ArrowLeft:[-5,0],ArrowRight:[5,0]}[e.key];
    if(delta){e.preventDefault();lon=((lon+delta[0]+540)%360)-180;lat=Math.max(-90,Math.min(90,lat+delta[1]));draw();}
});
let selectedLoad=0;
["primary","other"].forEach(id=>{
    let request=0;
    $(id).addEventListener("change",async e=>{
        const file=e.target.files[0];if(!file)return;
        const ticket=++request;if(id==="primary")++selectedLoad;
        try{
            const value=atlas.validate(JSON.parse(await file.text()));
            if(ticket!==request)return;
            if(id==="primary"){recording=value;$("frame").value=0;}else comparison=value;
            $("files").textContent=file.name+" loaded · "+value.configuration;draw();
        }catch(error){if(ticket===request)$("files").textContent=error.message;}
    });
});
fetch("reference.json").then(r=>{if(!r.ok)throw Error("Cannot load reference");return r.json();})
    .then(data=>{if(!selectedLoad){recording=atlas.validate(data);draw();}})
    .catch(()=>{if(!recording)$("status").textContent="Open Load or compare recordings and select reference.json, or serve the repository over HTTP.";});

