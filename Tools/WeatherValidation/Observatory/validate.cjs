const {readFileSync} = require("node:fs");
const assert = require("node:assert/strict");
const atlas = require("../../../Preview/Observatory/data.js");
const file = process.argv[2] || require("node:path").join(__dirname,"../../../Preview/Observatory/reference.json");
const source = readFileSync(file,"utf8");
const recording = atlas.validate(JSON.parse(source));
for (const rings of [6,12,24]) {
    for (let i=0; i<rings*rings*2+2; ++i) {
        const [x,y,z] = atlas.center(rings,i);
        assert.equal(atlas.indexAt(rings,Math.atan2(y,x)*180/Math.PI,Math.asin(z)*180/Math.PI),i);
    }
    assert.equal(atlas.indexAt(rings,-180,0),atlas.indexAt(rings,180,0));
}
for (const [change, reason] of [
    [x => x.schema = "star.weather-atlas/2", /schema/], [x => x.fields.pop(), /fields/],
    [x => x.bodies[1].id = 0,/identifier/], [x => x.bodies[0].frames[0].cells.pop(),/grid/],
    [x => x.bodies[0].frames[0].cells[0][5] = -1,/physical/],
    [x => x.bodies[0].frames[0].cells[0][9] += 0.1,/coordinate/],
    [x => x.bodies[0].frames[0].mineral_kg = 0,/exceeds/],
    [x => x.bodies[2].frames[1].time_s = 0,/order/]
]) {
    const candidate = JSON.parse(source);
    change(candidate);
    assert.throws(() => atlas.validate(candidate),reason);
}
console.log("Validated "+recording.bodies.length+" planets, "+recording.bodies.reduce((s,b)=>s+b.frames.length,0)+" frames, all three grid mappings and eight corruption cases.");

