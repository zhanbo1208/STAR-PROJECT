"""Compile the orbital surface and limb HLSL entry points outside Unreal's material cooker."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


def compile_shaders(project, dxc):
    folder = project / "Tools/SurfaceShaders"
    shared = (folder / "PlanetWeather.ush").read_text() + (folder / "PlanetProxy.ush").read_text()
    shader = """
cbuffer Environment : register(b0) {
    float4 ToStar, Optical, Atmosphere, Art, Weather, Lowland, Highland;
    float WeatherTime, MockStyle;
};
struct Interpolants { float4 Position : SV_Position; float3 NormalWS : TEXCOORD0;
    float3 ViewWS : TEXCOORD1; float3 SharedAlbedo : TEXCOORD2; };
struct OrbitFunctions {
""" + shared + """
};
float4 Surface(Interpolants i) : SV_Target {
    OrbitFunctions p;
    float3 n = normalize(i.NormalWS), v = normalize(i.ViewWS), sun = normalize(ToStar.xyz);
    float detail = 1. - smoothstep(.008, .030, max(length(ddx(n)), length(ddy(n))));
    float3 a = p.proxyAlbedo(n, i.SharedAlbedo, Lowland.rgb, Highland.rgb, MockStyle, Art.y, detail);
    float3 ground = p.proxySurface(n, v, sun, a, Optical, Atmosphere, Art);
    return float4(p.weatherOverSurface(ground, n, v, sun, Weather, WeatherTime), 1.);
}
float4 Limb(Interpolants i) : SV_Target {
    OrbitFunctions p;
    return float4(p.proxyLimb(normalize(i.NormalWS), normalize(i.ViewWS),
        normalize(ToStar.xyz), Optical, Atmosphere, Art, Weather, WeatherTime), 1.);
}
"""
    with tempfile.TemporaryDirectory() as temp:
        temp = Path(temp)
        source = temp / "Orbit.hlsl"
        source.write_text(shader)
        for entry in ("Surface", "Limb"):
            binary = temp / (entry + ".dxil")
            subprocess.run([str(dxc), "-T", "ps_6_0", "-E", entry, "-WX", "-Ges", "-Fo", str(binary), str(source)],
                           check=True)
            data = binary.read_bytes()
            print(entry, "ps_6_0", len(data), hashlib.sha256(data).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, required=True, help="Prepared gallery worktree")
    parser.add_argument("--dxc", type=Path, default=Path("dxc"))
    options = parser.parse_args()
    compile_shaders(options.project, options.dxc)

