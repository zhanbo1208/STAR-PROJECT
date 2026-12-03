"use strict";
const ClimateBudgets = (() => {
    const filePath = "../../Docs/EnvironmentValidation/PhaseIIClimate/energy.csv";
    const bodies = ["Meridian", "Ferrum", "Rime", "Cinder"];
    const regions = {global: "Whole planet", night: "Night side", day: "Day side (derived)", high_latitude: "High latitudes"};
    const columns = ("body config rings rotation region area_fraction absorbed_SW_W_m2 down_IR_W_m2 " +
        "surface_emission_W_m2 sensible_to_air_W_m2 surface_storage_W_m2 air_storage_W_m2 latent_release_W_m2 " +
        "phase_sensible_to_surface_W_m2 enthalpy_import_W_m2 capacity_import_W_m2_K gas_import_kg_m2_s " +
        "inward_enthalpy_W_m2 outward_enthalpy_W_m2 inward_capacity_W_m2_K outward_capacity_W_m2_K " +
        "reference_anomaly_import_W_m2 swept_storage_W_m2 swept_mass_kg_m2_s numerical_residual_W_m2 relative_residual").split(" ");
    const measurements = [
        ["absorbed_SW_W_m2", "Absorbed shortwave"], ["down_IR_W_m2", "Prescribed downward infrared"],
        ["surface_emission_W_m2", "Surface emission (outgoing)"], ["sensible_to_air_W_m2", "Sensible heat to air"],
        ["surface_storage_W_m2", "Surface sensible storage change"], ["air_storage_W_m2", "Air enthalpy storage change"],
        ["latent_release_W_m2", "Latent heat released on condensation"],
        ["phase_sensible_to_surface_W_m2", "Sensible enthalpy carried to surface by phase transfer"],
        ["enthalpy_import_W_m2", "Net enthalpy imported across boundary"],
        ["swept_storage_W_m2", "Stored energy carried into mask as boundary moves"],
        ["endpoint", "Total endpoint storage change including moving boundary"],
        ["numerical_residual_W_m2", "Signed closure residual"]
    ];
    const scale = r => r.absorbed_SW_W_m2 + r.down_IR_W_m2 + r.surface_emission_W_m2 +
        r.inward_enthalpy_W_m2 + r.outward_enthalpy_W_m2;
    const storage = r => r.surface_storage_W_m2 + r.air_storage_W_m2 - r.latent_release_W_m2;
    function parse(text) {
        const lines = text.replace(/^\uFEFF/, "").trim().split(/\r?\n/);
        if (lines.shift() !== columns.join(",")) throw Error("Unrecognized energy.csv column schema.");
        const keys = new Set();
        const rows = lines.map((line, index) => {
            const values = line.split(",");
            const row = {};
            const invalid = () => { throw Error("Invalid climate budget at line " + (index + 2) + "."); };
            if (values.length !== columns.length || values.some(v => v.trim().length === 0)) invalid();
            columns.forEach((k, i) => {
                row[k] = ["body", "config", "region"].includes(k) ? values[i] : Number(values[i]);
                if (typeof row[k] === "number" && !Number.isFinite(row[k])) invalid();
            });
            if (!bodies.includes(row.body) || !/^[a-z][a-z0-9_-]*$/i.test(row.config) ||
                !["global", "night", "high_latitude"].includes(row.region) || !Number.isInteger(row.rings) ||
                row.rings < 4 || row.rings > 48 || !Number.isSafeInteger(row.rotation) || row.rotation < 1 ||
                !(row.area_fraction > 0 && row.area_fraction <= 1) ||
                (row.region === "global" && Math.abs(row.area_fraction - 1) > 1e-10)) invalid();
            if (["absorbed_SW_W_m2","down_IR_W_m2","surface_emission_W_m2","inward_enthalpy_W_m2",
                 "outward_enthalpy_W_m2","relative_residual"].some(k => row[k] < 0)) invalid();
            const norm = scale(row);
            const residual = storage(row) - (row.absorbed_SW_W_m2 + row.down_IR_W_m2 -
                row.surface_emission_W_m2 + row.enthalpy_import_W_m2);
            // Rows carry rounded CSV values; test closure and the signed/relative pair separately.
            if (!(norm > 0) || Math.abs(residual - row.numerical_residual_W_m2) > 2e-9 * Math.max(1, norm)
                || Math.abs(row.relative_residual - Math.abs(row.numerical_residual_W_m2) / norm) >
                    2e-10 * Math.max(1e-12, row.relative_residual)) invalid();
            const key = [row.body, row.config, row.rings, row.rotation, row.region].join("/");
            if (keys.has(key)) throw Error("Duplicate budget identity at line " + (index + 2) + ".");
            keys.add(key);
            return row;
        });
        if (!rows.length) throw Error("The budget contains no records.");
        return rows;
    }

    function daySide(global, night) {
        if (!global || !night || global.region !== "global" || night.region !== "night" ||
            ["body","config","rings","rotation"].some(k => global[k] !== night[k])) return null;
        const day = {...global, region: "day"};
        for (const key of columns.slice(columns.indexOf("area_fraction"))) day[key] = global[key] - night[key];
        if (!(day.area_fraction > 0)) return null;
        // The two complementary control volumes share boundary faces with opposite normals.
        day.inward_enthalpy_W_m2 = night.outward_enthalpy_W_m2;
        day.outward_enthalpy_W_m2 = night.inward_enthalpy_W_m2;
        day.inward_capacity_W_m2_K = night.outward_capacity_W_m2_K;
        day.outward_capacity_W_m2_K = night.inward_capacity_W_m2_K;
        day.relative_residual = Math.abs(day.numerical_residual_W_m2) / scale(day);
        return day;
    }
    const format = v => v === 0 ? "0" : Math.abs(v) < 1e-3 || Math.abs(v) >= 1e6 ?
        v.toExponential(4) : Number(v.toPrecision(6)).toString();
    function mount(panel) {
        const doc = panel.ownerDocument;
        panel.innerHTML = `<h2>Climate energy budget</h2>
<p class="hint">Each row is averaged over one simulated rotation. The kernel measures absorbed shortwave only. Separate incident and reflected fluxes require an independent albedo.</p>
<div class="options"><label>Experiment<select data-id="config"></select></label>
<label>Grid<select data-id="rings"></select></label><label>Rotation<select data-id="rotation"></select></label>
<label>Region<select data-id="region"></select></label><label>Rate denominator<select data-id="denominator">
<option value="planet">Whole planet area</option><option value="region">Selected region area</option></select></label></div>
<p class="hint" data-id="case" role="status"></p><table><thead><tr><th>Measured or derived term</th><th data-id="unit">W/m²</th></tr></thead><tbody></tbody></table>
<p class="hint" data-id="residual"></p>
<details><summary>Load energy ledger</summary><label>Climate experiment CSV<input data-id="input" type="file" accept=".csv,text/csv"></label>
<p data-id="status" role="status"></p></details>`;
        const field = id => panel.querySelector('[data-id="' + id + '"]');
        const bodyPicker = doc.getElementById("body");
        const table = panel.querySelector("tbody");
        let rows = [], ticket = 0;
        function options(id, values, label, preferred) {
            const select = field(id), previous = select.value;
            select.replaceChildren();
            for (const value of values) {
                const option = doc.createElement("option");
                option.value = String(value); option.textContent = label(value); select.append(option);
            }
            const candidates = values.map(String);
            if (candidates.includes(previous)) select.value = previous;
            else if (candidates.includes(String(preferred))) select.value = String(preferred);
            select.disabled = !values.length;
            return select.value;
        }
        function draw() {
            const body = bodies[Number(bodyPicker.value)], byBody = rows.filter(r => r.body === body);
            const config = options("config", [...new Set(byBody.map(r => r.config))].sort(), s => s, "reference");
            const byExperiment = byBody.filter(r => r.config === config);
            const rings = Number(options("rings", [...new Set(byExperiment.map(r => r.rings))].sort((a,b) => a-b),
                r => (2*r*r+2) + " cells", 12));
            const byGrid = byExperiment.filter(r => r.rings === rings);
            const rotation = Number(options("rotation", [...new Set(byGrid.map(r => r.rotation))].sort((a,b) => a-b),
                r => String(r), 1));
            const matching = byGrid.filter(r => r.rotation === rotation);
            const byRegion = new Map(matching.map(r => [r.region, r]));
            const day = daySide(byRegion.get("global"), byRegion.get("night"));
            if (day) byRegion.set("day", day);
            const selected = options("region", Object.keys(regions).filter(r => byRegion.has(r)), r => regions[r], "global");
            table.replaceChildren();
            const row = byRegion.get(selected);
            if (!row) {
                field("case").textContent = rows.length ? "No ledger entries for " + body + "." : "Load energy.csv to inspect a budget.";
                field("residual").textContent = "";
                return;
            }
            const perRegion = field("denominator").value === "region";
            field("unit").textContent = perRegion ? "W/m² of selected region" : "W/m² of whole planet";
            field("case").textContent = body + " · " + format(100*row.area_fraction) + "% mean area. " +
                (selected === "day" ? "Day is the whole-planet budget minus the moving night mask." :
                selected === "night" ? "The night mask follows the stellar terminator." :
                selected === "high_latitude" ? "Includes cells centred at absolute latitude of at least 45°." : "");
            for (const [key, label] of measurements) {
                const value = key === "endpoint" ? storage(row) + row.swept_storage_W_m2 : row[key];
                const tr = table.insertRow();
                tr.insertCell().textContent = label;
                tr.insertCell().textContent = format(value / (perRegion ? row.area_fraction : 1));
            }
            field("residual").textContent = "Absolute residual / gross flux = " + format(row.relative_residual) +
                ". Gross flux sums absorbed sunlight, downward infrared, emission and both directions of boundary enthalpy. " +
                "The moving-mask term affects endpoint storage; it is separate from material transport.";
        }
        async function load(getText, label) {
            const thisTicket = ++ticket;
            try {
                const candidate = parse(await getText());
                if (thisTicket !== ticket) return;
                rows = candidate; draw(); field("status").textContent = label + " · " + rows.length + " measured region records.";
            } catch (error) {
                if (thisTicket === ticket) field("status").textContent = String(error.message);
            }
        }
        for (const id of ["config","rings","rotation","region","denominator"]) field(id).addEventListener("change", draw);
        bodyPicker.addEventListener("input", draw);
        field("input").addEventListener("change", () => {
            const file = field("input").files[0];
            if (file) load(() => file.text(), file.name);
        });
        draw();
        if (doc.location.protocol === "file:") field("status").textContent = "Choose Docs/EnvironmentValidation/PhaseIIClimate/energy.csv.";
        else load(async () => {
            const response = await fetch(filePath);
            if (!response.ok) throw Error("The repository ledger could not be loaded. Choose energy.csv.");
            return response.text();
        }, "energy.csv");
    }
    return {parse, daySide, scale, storage, mount};
})();
if (typeof module !== "undefined") module.exports = ClimateBudgets;
if (typeof document !== "undefined") {
    const panel = document.getElementById("budget-panel");
    if (panel) ClimateBudgets.mount(panel);
}
