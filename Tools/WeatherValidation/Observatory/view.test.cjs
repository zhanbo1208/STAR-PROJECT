// Exercise the shipped view handlers and canvas raster in a small DOM test double.
const fs = require("node:fs");
const assert = require("node:assert/strict");
const path = require("node:path");
const vm = require("node:vm");
const root = path.resolve(__dirname,"../../../Preview/Observatory");
const recording = JSON.parse(fs.readFileSync(path.join(root,"reference.json"),"utf8"));
const data = require(path.join(root,"data.js"));
const nodes = new Map();
class El {
    constructor(){this.listeners={};this.value="0";this.textContent="";this.children=[];}
    add(option){this.children.push(option);}
    addEventListener(name,callback){this.listeners[name]=callback;}
    replaceChildren(){this.children=[];}
    insertRow(){const row=new El();this.children.push(row);return row;}
    insertCell(){return this.insertRow();}
    event(name,extra={}){return this.listeners[name]({target:this,preventDefault(){},...extra});}
}
function get(id){if(!nodes.has(id))nodes.set(id,new El());return nodes.get(id);}
get("cell").tBodies=[new El()];
let raster;
const ctx={createImageData(w,h){return {data:new Uint8ClampedArray(w*h*4)};},
    putImageData(image){raster=image.data;},beginPath(){},moveTo(){},lineTo(){},stroke(){},arc(){}};
Object.assign(get("map"),{width:180,height:90,getContext:()=>ctx,getBoundingClientRect:()=>({left:0,top:0,width:180,height:90})});
const sandbox={document:{getElementById:get},WeatherRecording:data,Option:class{},
    fetch:async()=>({ok:true,json:async()=>recording})};
vm.runInNewContext(fs.readFileSync(path.join(root,"view.js"),"utf8"),sandbox);
(async()=>{
    await new Promise(setImmediate);
    assert.match(get("status").textContent,/74 equal-area cells/);
    assert.equal(get("series").children.length,5);
    assert.equal(get("cell").tBodies[0].children.length,11);
    assert.equal(raster.length,180*90*4);
    const rgb=new Set();
    for(let i=0;i<raster.length;i+=4) rgb.add(Array.from(raster.slice(i,i+4)).join(","));
    assert(rgb.size>=4 && rgb.has("40,59,117,255") && rgb.has("233,212,149,255"));
    get("body").value="2";get("frame").value="3";get("field").value="1";get("field").event("input");
    assert.equal(get("maptitle").textContent,"Rime · Air temperature (K)");
    assert.equal(get("time").textContent,"33 h");
    get("map").event("click",{clientX:0,clientY:0});
    assert.match(get("coordinate").textContent,/Cell 73 /);
    get("map").event("keydown",{key:"ArrowDown"});
    assert.match(get("coordinate").textContent,/85.0° latitude/);
    get("other").files=[{name:"same.json",text:async()=>JSON.stringify(recording)}];
    await get("other").event("change");
    assert.equal(get("series").children[3].children[6].textContent,"0");
    get("primary").files=[{name:"invalid.json",text:async()=>'{"schema":"unsupported"}'}];
    await get("primary").event("change");
    assert.match(get("files").textContent,/Unsupported/);
    assert.equal(get("maptitle").textContent,"Rime · Air temperature (K)");
    console.log("PASS recorded map colors, body/time/field controls, keyboard and pointer sampling, comparison and atomic invalid import.");
})().catch(e=>{console.error(e);process.exitCode=1;});

