"use strict";

const FerrumRegions = (() => {
    const source = "../../Docs/EnvironmentValidation/regional_domains_phase2.json";
    const positiveFields = [
        "road_import_kg", "road_export_kg", "basin_import_kg", "basin_export_kg",
        "basin_air_kg", "basin_deposit_kg", "basin_concentration_kg_m3",
        "basin_extinction_m_inv", "basin_72m_direct_transmission"
    ];

    function validate(data) {
        if (!data || data.schema !== 1) throw Error("Unsupported regional recording schema. Expected version 1.");
        if (data.configuration !== "terrain-exp3-v1") throw Error("Unknown regional experiment configuration.");
        if (!Number.isFinite(data.time_step_seconds) || data.time_step_seconds <= 0) throw Error("Invalid simulation timestep.");
        if (!Array.isArray(data.cases) || data.cases.length === 0) throw Error("The recording contains no grid cases.");
        const rings = new Set();
        for (const c of data.cases) {
            if (!c || !Number.isSafeInteger(c.rings) || c.rings <= 0 || rings.has(c.rings) ||
                !Number.isSafeInteger(c.cells) || c.cells !== 2*c.rings*c.rings+2) {
                throw Error("Invalid or repeated parent grid.");
            }
            rings.add(c.rings);
            if (![c.inlet, c.outlet].every(i => Number.isSafeInteger(i) && i >= 0 && i < c.cells)) {
                throw Error("A boundary index lies outside the parent grid.");
            }
            if (!positiveFields.every(k => Number.isFinite(c[k]) && c[k] >= 0)) {
                throw Error("A required regional measurement is missing or physically invalid.");
            }
            const trans = c.basin_72m_direct_transmission;
            if (trans > 1 || Math.abs(trans - Math.exp(-72*c.basin_extinction_m_inv)) > 1e-9) {
                throw Error("Basin transmission disagrees with extinction along the 72 m path.");
            }
        }
        return data;
    }

    function measurements(c, domain) {
        if (domain !== "road" && domain !== "basin") throw Error("Unknown local domain.");
        const imported = c[domain+"_import_kg"], exported = c[domain+"_export_kg"];
        const rows = [
            ["Imported from parent", imported, "kg"],
            ["Exported to parent", exported, "kg"],
            ["Net gain from parent", imported-exported, "kg"],
        ];
        if (domain === "basin") rows.push(
            ["Airborne mineral", c.basin_air_kg, "kg"],
            ["Deposited mineral", c.basin_deposit_kg, "kg"],
            ["Airborne concentration", c.basin_concentration_kg_m3, "kg/m³"],
            ["Extinction coefficient", c.basin_extinction_m_inv, "m⁻¹"],
            ["72 m direct transmission", 100*c.basin_72m_direct_transmission, "%"]
        );
        return rows;
    }

    // A manual file selection wins even when an older fetch/read finishes later.
    function loader(accept, report) {
        let current = 0;
        return async function load(read, name) {
            const ticket = ++current;
            try {
                const recording = validate(await read());
                if (ticket === current) accept(recording, name);
            } catch (error) {
                if (ticket === current) report(error.message);
            }
        };
    }

    function mount(root) {
        const doc = root.ownerDocument;
        function el(parent, tag, label) {
            const node = doc.createElement(tag);
            if (label !== undefined) node.textContent = label;
            parent.appendChild(node);
            return node;
        }
        el(root, "h2", "Ferrum local domains");
        const status = el(root, "p", "Loading the regional recording.");
        status.setAttribute("role", "status");
        const controls = el(root, "div");
        controls.className = "options";
        const grid = el(el(controls, "label", "Parent grid"), "select");
        const domain = el(el(controls, "label", "Local domain"), "select");
        for (const [value, title] of [["road","Redbank road"],["basin","Sheltered basin (synthetic)"]]) {
            const option = el(domain, "option", title);
            option.value = value;
        }
        const input = el(el(controls, "label", "Load regional JSON"), "input");
        input.type = "file";
        input.accept = ".json,application/json";
        const meta = el(root, "p");
        meta.className = "hint";
        const table = el(root, "table");
        el(table, "caption", "Recorded mineral exchange and local conditions");
        const head = el(el(table, "thead"), "tr");
        for (const label of ["Measurement","Value","Unit"]) el(head, "th", label).scope = "col";
        const body = el(table, "tbody");
        table.hidden = true;
        grid.disabled = domain.disabled = true;
        let recording;

        function draw() {
            if (!recording) return;
            const c = recording.cases[Number(grid.value)];
            meta.textContent = "Parent inlet cell " + c.inlet + ", outlet cell " + c.outlet +
                ". Positive net gain means the local domain received mineral.";
            body.replaceChildren();
            for (const [label, value, unit] of measurements(c,domain.value)) {
                const tr = el(body, "tr");
                el(tr, "th", label).scope = "row";
                el(tr, "td", String(Number(value.toPrecision(6))));
                el(tr, "td", unit);
            }
        }
        const load = loader((candidate, name) => {
            recording = candidate;
            grid.replaceChildren();
            recording.cases.forEach((c, i) => {
                const opt = el(grid, "option", c.cells+" cells ("+c.rings+" rings)");
                opt.value = String(i);
            });
            grid.value = String(Math.max(0, recording.cases.findIndex(c => c.rings === 12)));
            grid.disabled = domain.disabled = table.hidden = false;
            status.textContent = "Recorded Ferrum experiment · " + name + " · " + candidate.time_step_seconds + " s timestep.";
            draw();
        }, message => {
            status.textContent = message + (recording ? " Showing the previously loaded recording." :
                " Select regional_domains_phase2.json from Docs/EnvironmentValidation.");
        });
        grid.addEventListener("change", draw);
        domain.addEventListener("change", draw);
        input.addEventListener("change", () => {
            const file = input.files[0];
            if (file) load(async () => JSON.parse(await file.text()), file.name);
        });
        if (doc.location.protocol === "file:") {
            status.textContent = "For offline viewing, select regional_domains_phase2.json from Docs/EnvironmentValidation.";
        } else {
            load(async () => {
                const response = await fetch(source);
                if (!response.ok) throw Error("The regional recording could not be fetched.");
                return response.json();
            }, "regional_domains_phase2.json");
        }
    }
    return {validate, measurements, loader, mount};
})();

if (typeof module !== "undefined") module.exports = FerrumRegions;
if (typeof document !== "undefined") {
    const region = document.getElementById("regional-panel");
    if (region) FerrumRegions.mount(region);
}

