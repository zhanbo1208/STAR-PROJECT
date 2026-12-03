"use strict";
const {test} = require("node:test");
const assert = require("node:assert/strict");
const {readFileSync} = require("node:fs");
const {resolve} = require("node:path");
const {validate, measurements, loader} = require("../../../Preview/Observatory/regional.js");
const data = JSON.parse(readFileSync(resolve(__dirname, "../../../Docs/EnvironmentValidation/regional_domains_phase2.json"), "utf8"));

test("recorded road export and basin import have opposite net signs", () => {
    const recording = validate(data);
    const c = recording.cases.find(grid => grid.rings === 12);
    const road = measurements(c,"road"), basin = measurements(c,"basin");
    assert.ok(road[2][1] < 0 && basin[2][1] > 0);
    assert.deepEqual(road.map(row => row[2]), ["kg","kg","kg"]);
    assert.equal(basin.length,8);
    assert.equal(basin[7][2],"%");
    assert.ok(Math.abs(basin[7][1] - 100*Math.exp(-c.basin_extinction_m_inv*72)) < 1e-10);
    assert.throws(() => measurements(c, "unrecorded"));
});

test("rejects malformed schema, geometry and physics before rendering", () => {
    const mutations = [
        x => { x.schema = 2; }, x => {x.configuration = "other";},
        x => { x.time_step_seconds = 0; }, x => { x.cases = []; },
        x => { x.cases[0].cells = 73; }, x => { x.cases.push(x.cases[0]); },
        x => { x.cases[0].inlet = 0.5; }, x => { x.cases[0].outlet = x.cases[0].cells; },
        x => { delete x.cases[0].road_import_kg; }, x => {x.cases[0].basin_extinction_m_inv = Infinity;},
        x => { x.cases[0].basin_air_kg = -0.05; }, x => {x.cases[0].basin_72m_direct_transmission = .5;},
    ];
    for (const change of mutations) {
        const candidate = structuredClone(data);
        change(candidate);
        assert.throws(() => validate(candidate));
    }
    assert.doesNotThrow(() => validate(data));
});

test("a delayed fetch cannot replace a manual file", async () => {
    let finish;
    const events = [];
    const load = loader((r, name) => events.push(name), e => events.push(e));
    const old = load(() => new Promise(done => { finish = done; }), "default");
    await load(async () => data, "selected.json");
    finish(data);
    await old;
    assert.deepEqual(events, ["selected.json"]);
});

test("invalid files preserve the previously accepted view and report failure", async () => {
    let active;
    const errors = [];
    const load = loader(r => { active = r; }, e => errors.push(e));
    await load(async () => data,"good");
    const broken = structuredClone(data);
    broken.cases[0].basin_extinction_m_inv = -1;
    await load(async () => broken,"bad");
    assert.equal(active,data);
    assert.equal(errors.length,1);
});

