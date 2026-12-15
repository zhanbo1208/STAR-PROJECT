const {test} = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const panel = require("../../../Preview/Observatory/budgets.js");
const source = fs.readFileSync(path.join(__dirname, "../../../Docs/EnvironmentValidation/PhaseIIClimate/energy.csv"), "utf8");
const rows = panel.parse(source);

test("complete published ledger and complementary masks", () => {
    assert.equal(rows.length, 699);
    const globalRows = rows.filter(row => row.region === "global");
    assert.equal(globalRows.length, 233);
    for (const g of globalRows) {
        const n = rows.find(r => r.body === g.body && r.config === g.config && r.rings === g.rings &&
            r.rotation === g.rotation && r.region === "night");
        const d = panel.daySide(g, n);
        assert.ok(d.area_fraction > 0 && d.area_fraction + n.area_fraction === 1);
        assert.equal(d.inward_enthalpy_W_m2, n.outward_enthalpy_W_m2);
        assert.equal(d.outward_enthalpy_W_m2, n.inward_enthalpy_W_m2);
        assert.equal(d.swept_storage_W_m2 + n.swept_storage_W_m2, 0);
        for (const k of ["absorbed_SW_W_m2","surface_storage_W_m2","air_storage_W_m2","latent_release_W_m2","enthalpy_import_W_m2"]) {
            assert.ok(Math.abs(d[k] + n[k] - g[k]) < 1e-9);
        }
        assert.ok(Math.abs((panel.storage(d) + d.swept_storage_W_m2) + (panel.storage(n) + n.swept_storage_W_m2)
            - panel.storage(g)) < 1e-9);
        assert.equal(d.relative_residual, Math.abs(d.numerical_residual_W_m2)/panel.scale(d));
    }
    assert.equal(panel.daySide(globalRows[0], undefined), null);
    assert.equal(panel.daySide(globalRows[0], globalRows[1]), null);
});

test("invalid records cannot masquerade as measured budgets", () => {
    const [header, first] = source.trim().split(/\r?\n/);
    const keys = header.split(",");
    function corrupt(k, v) {
        const fields = first.split(","); fields[keys.indexOf(k)] = v;
        return header + "\n" + fields.join(",");
    }
    for (const [k, v] of [["area_fraction","0"],["rotation","1.5"],["rings","2"],["body","Other"],["config",""],
        ["absorbed_SW_W_m2","-40"],["swept_storage_W_m2","NaN"],["region","day"],["relative_residual","1"],
        ["air_storage_W_m2","1e4"]]) assert.throws(() => panel.parse(corrupt(k, v)));
    assert.throws(() => panel.parse([header,first,first].join("\n")), /Duplicate/);
    assert.throws(() => panel.parse(header.replace("absorbed_SW","incoming_SW") + "\n" + first), /schema/);
    assert.equal(panel.parse("\uFEFF" + header + "\r\n" + first + "\r\n").length, 1);
});

// A small event/option stub tests the panel's async state transitions and table output.
function element() {
    return {value:"", textContent:"", children:[], handlers:{},
        addEventListener(type, fn) { this.handlers[type] = fn; },
        append(item) { this.children.push(item); if (this.children.length === 1) this.value = item.value; },
        replaceChildren() { this.children = []; this.value = ""; },
        insertRow() { const r = {cells:[],insertCell() { const c={}; this.cells.push(c); return c; }};
            this.children.push(r); return r; }};
}
test("user file, planet, scenario, grid, region and denominator drive the selected observation", async () => {
    const nodes = Object.fromEntries(["config","rings","rotation","region","denominator","case","unit","input","status","residual"].map(k => [k, element()]));
    const body = element(); body.value = "0";
    nodes.denominator.value = "planet";
    const table = element();
    const doc = {location:{protocol:"file:"},createElement:element,getElementById:() => body};
    const target = {ownerDocument:doc, querySelector:selector => selector === "tbody" ? table : nodes[selector.match(/"([^"]+)"/)[1]]};
    panel.mount(target);
    const settle = () => new Promise(resolve => setImmediate(resolve));
    const file = (name, text) => { nodes.input.files=[{name,text}]; nodes.input.handlers.change(); };
    let delayed;
    file("slow.csv", () => new Promise(resolve => { delayed=resolve; }));
    file("real.csv", async () => source); await settle();
    delayed("unrecognized"); await settle();
    assert.match(nodes.status.textContent, /real.csv.*699/);
    assert.equal(nodes.rings.value,"12");
    body.value="1"; body.handlers.input();
    const set = (k,v) => {nodes[k].value=v; nodes[k].handlers.change();};
    set("config","reference"); set("rings","12"); set("rotation","1"); set("region","day");
    assert.match(nodes.case.textContent,/Ferrum.*Day is/);
    const getValue = label => Number(table.children.find(r=>r.cells[0].textContent === label).cells[1].textContent);
    const night = rows.find(r=>r.body === "Ferrum" && r.config === "reference" && r.rings === 12 && r.rotation === 1 && r.region === "night");
    const g = rows.find(r=>r.body === "Ferrum" && r.config === "reference" && r.rings === 12 && r.rotation === 1 && r.region === "global");
    const d = panel.daySide(g,night);
    assert.ok(Math.abs(getValue("Net enthalpy imported across boundary") - d.enthalpy_import_W_m2) < 1e-4);
    set("denominator","region");
    assert.ok(Math.abs(getValue("Absorbed shortwave") - d.absorbed_SW_W_m2 / d.area_fraction) < .002);
    assert.match(nodes.unit.textContent,/selected region/);
    file("bad.csv", async () => "incomplete"); await settle();
    assert.match(nodes.status.textContent,/schema/);
    assert.match(nodes.case.textContent,/Ferrum/);
    body.value="2"; body.handlers.input(); set("config","frost"); set("region","global");
    assert.ok(getValue("Latent heat released on condensation") > 100);
    assert.equal(table.children.length,12);
});
