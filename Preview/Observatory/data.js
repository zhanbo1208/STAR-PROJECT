"use strict";
const WeatherRecording = (() => {
    const fields = ["ground_K","air_K","east_m_s","north_m_s","pressure_Pa","density_kg_m3","air_dust_kg_m2","dust_tau","green_ext_km_inv","solar_cos","air_heat_J_m2"];
    const names = ["Meridian","Ferrum","Rime","Cinder"];
    function check(condition, message) { if (!condition) throw new Error(message); }
    function center(rings, i) {
        const sectors = rings * 2, count = rings * sectors + 2;
        if (i === 0 || i === count - 1) return [0, 0, i === 0 ? -1 : 1];
        const z = -1 + 2/count + (Math.floor((i-1)/sectors)+0.5)*2*sectors/count;
        const lon = 2*Math.PI*((i-1)%sectors)/sectors, h = Math.sqrt(1-z*z);
        return [h*Math.cos(lon), h*Math.sin(lon), z];
    }
    function indexAt(rings, lonDegrees, latDegrees) {
        const n = rings*2, count = n*rings+2, z = Math.sin(latDegrees*Math.PI/180);
        if (z < -1+2/count) return 0;
        if (z >= 1-2/count) return count-1;
        const row = Math.min(rings-1, Math.floor((z+1-2/count)/(2*n/count)));
        const col = ((Math.floor(lonDegrees/360*n+0.5)%n)+n)%n;
        return 1+row*n+col;
    }
    function validate(data) {
        check(data && data.schema === "star.weather-atlas/1", "Unsupported recording schema");
        check(typeof data.configuration === "string" && data.configuration.trim().length > 0, "Missing configuration");
        check([6,12,24].includes(data.rings), "Unsupported grid resolution");
        check(Array.isArray(data.fields) && fields.every((f,i) => data.fields[i] === f) && data.fields.length === fields.length, "Missing or reordered fields");
        check(Array.isArray(data.bodies) && data.bodies.length === names.length, "Four bodies are required");
        const n = 2*data.rings*data.rings+2;
        for (const [id, body] of data.bodies.entries()) {
            check(body && body.id === id && body.name === names[id], "Invalid body identifier");
            check(Number.isFinite(body.area_m2) && body.area_m2 > 0 && Number.isFinite(body.period_s) && body.period_s > 0, "Invalid area or period");
            check(Array.isArray(body.frames) && body.frames.length, "Missing frames");
            let last = -1;
            for (const frame of body.frames) {
                check(Number.isFinite(frame.time_s) && frame.time_s > last && frame.time_s >= 0, "Invalid frame order");
                last = frame.time_s;
                check(Array.isArray(frame.sun) && frame.sun.length === 3 && frame.sun.every(Number.isFinite) && Math.abs(Math.hypot(...frame.sun)-1) < 1e-7, "Invalid solar vector");
                check(Number.isFinite(frame.mineral_kg) && frame.mineral_kg >= 0, "Invalid mineral inventory");
                check(Array.isArray(frame.cells) && frame.cells.length === n, "Incomplete cell grid");
                let suspended = 0;
                frame.cells.forEach((row,i) => {
                    check(Array.isArray(row) && row.length === fields.length && row.every(Number.isFinite), "Invalid cell fields");
                    check(row[0] > 0 && row[1] > 0 && [4,5,6,7,8,10].every(k => row[k] >= 0), "Invalid physical state");
                    const normal = center(data.rings,i);
                    const solar = normal.reduce((sum,x,k) => sum+x*frame.sun[k],0);
                    check(Math.abs(solar-row[9]) < 2e-7, "Inconsistent body-fixed solar coordinate");
                    suspended += row[6]*body.area_m2;
                });
                check(suspended <= frame.mineral_kg*(1+1e-7)+1e-9, "Suspended mineral exceeds total");
            }
        }
        return data;
    }
    const mean = (frame,k) => frame.cells.reduce((sum,c) => sum+c[k],0)/frame.cells.length;
    return {fields, names, center, indexAt, validate, mean};
})();
if (typeof module !== "undefined") module.exports = WeatherRecording;

