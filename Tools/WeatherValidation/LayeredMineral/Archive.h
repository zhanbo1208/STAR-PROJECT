#pragma once

#include "Column.h"
#include "SurveyWeather.h"
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <vector>

namespace LayerArchive
{
using Bytes = std::vector<std::uint8_t>;
constexpr std::uint32_t Schema = 1, Configuration = 1;
constexpr std::uint32_t ParentStride = SurveyWeather::FGlobe::ValuesPerColumn;
constexpr std::uint32_t LocalStride = 9;
constexpr double LowerFraction = .3, StepSeconds = 15.;
constexpr std::uint64_t MaxTick = 10000000000ULL;
constexpr std::array<std::uint8_t,8> Magic = {'S','T','A','R','V','C','L','1'};

struct Live
{
    SurveyWeather::FGlobe globe;
    std::vector<LayeredMineral::Layers> layers;
    std::vector<LayeredMineral::Mineral> mineral;
    int body = -1, rings = 0;
    std::uint64_t tick = 0;
};

inline std::uint64_t Hash(std::span<const std::uint8_t> data)
{
    std::uint64_t value = 14695981039346656037ULL;
    for (std::uint8_t byte : data) value = (value ^ byte)*1099511628211ULL;
    return value;
}

inline void Append(Bytes& data, std::uint64_t value, int width)
{
    for (int i = 0; i < width; ++i) data.push_back(static_cast<std::uint8_t>(value >> (8*i)));
}

inline void AppendDouble(Bytes& data, double value)
{
    Append(data, std::bit_cast<std::uint64_t>(value), 8);
}

class Reader
{
public:
    explicit Reader(std::span<const std::uint8_t> src) : data(src) {}
    std::uint64_t Number(int width)
    {
        if (static_cast<size_t>(width) > data.size()-position) throw std::invalid_argument("truncated column record");
        std::uint64_t out = 0;
        for (int i = 0; i < width; ++i) out |= std::uint64_t(data[position++]) << (8*i);
        return out;
    }
    double Real() { return std::bit_cast<double>(Number(8)); }
    size_t Offset() const { return position; }
private:
    std::span<const std::uint8_t> data;
    size_t position = 0;
};

inline void Require(bool ok, const char* message)
{
    if (!ok) throw std::invalid_argument(message);
}

inline void CheckState(const Live& live)
{
    Require(live.body >= 0 && live.body < SurveyAtmosphere::PlanetCount && live.rings >= 4
            && live.rings <= 48 && live.tick <= MaxTick, "unsupported body, shape or epoch");
    const size_t n = 2U*live.rings*live.rings+2;
    Require(live.globe.CellCount() == static_cast<int>(n) && live.layers.size() == n
            && live.mineral.size() == n, "incomplete sidecar");
    for (size_t i=0; i<n; ++i)
    {
        const auto& l = live.layers[i];
        const auto temperatures = LayeredMineral::Reconstruct(live.globe.Column(static_cast<int>(i)).AirK(),
                                                              l.temperatureContrastK, LowerFraction);
        Require(std::isfinite(temperatures.lower) && temperatures.lower > 0. &&
                std::isfinite(temperatures.upper) && temperatures.upper > 0. &&
                std::isfinite(l.eastShearMS) && std::isfinite(l.northShearMS), "invalid layer thermodynamics or momentum");
        for (const auto& b : live.mineral[i].bins)
            Require(std::isfinite(b.Total()) && b.ground >= 0. && b.lower >= 0. && b.upper >= 0.,
                    "invalid particle stock");
    }
}

inline Bytes Encode(const Live& live)
{
    CheckState(live);
    TArray<double> packed;
    live.globe.Pack(packed);
    Require(SurveyWeather::FGlobe::ValidData(packed,live.rings), "invalid packed parent");
    // Bind the sidecar to the full parent grid plus its identity, configuration and epoch.
    Bytes parent;
    Append(parent,Configuration,4); Append(parent,live.body,4); Append(parent,live.rings,4);
    Append(parent,live.tick,8);
    for (double x : packed) AppendDouble(parent,x);
    Bytes record(Magic.begin(),Magic.end());
    Append(record,Schema,4);
    record.insert(record.end(),parent.begin(),parent.begin()+20);
    Append(record,Hash(parent),8);
    record.insert(record.end(),parent.begin()+20,parent.end());
    for (size_t i=0; i<live.layers.size(); ++i)
    {
        const auto& l = live.layers[i];
        AppendDouble(record,l.temperatureContrastK); AppendDouble(record,l.eastShearMS);
        AppendDouble(record,l.northShearMS);
        for (const auto& b : live.mineral[i].bins)
        {
            AppendDouble(record,b.ground); AppendDouble(record,b.lower); AppendDouble(record,b.upper);
        }
    }
    Append(record,Hash(record),8);
    return record;
}

// Ownership transfers only after complete on-disk and physical validation.
inline void Restore(std::span<const std::uint8_t> src, int expectedBody, int expectedRings, Live& destination)
{
    Require(src.size() >= 48 && std::equal(Magic.begin(),Magic.end(),src.begin()),"unrecognized column archive");
    Reader tail(src.last(8));
    Require(tail.Number(8) == Hash(src.first(src.size()-8)), "archive checksum mismatch");
    Reader r(src);
    r.Number(8);
    Require(r.Number(4) == Schema && r.Number(4) == Configuration, "unsupported column schema/configuration");
    const auto body = r.Number(4), rings = r.Number(4), tick = r.Number(8);
    Require(body < SurveyAtmosphere::PlanetCount && rings >= 4 && rings <= 48 && tick <= MaxTick
            && static_cast<int>(body) == expectedBody && static_cast<int>(rings) == expectedRings, "wrong target grid or epoch");
    const auto parentHash = r.Number(8);
    const size_t n = 2*rings*rings+2;
    Require(src.size() == 48+8*n*(ParentStride+LocalStride), "incomplete or trailing column payload");
    Bytes bound(src.begin()+12,src.begin()+32);
    bound.insert(bound.end(),src.begin()+40,src.begin()+40+n*ParentStride*8);
    Require(Hash(bound)==parentHash,"parent fingerprint mismatch");
    TArray<double> parent;
    parent.SetNum(static_cast<int>(n*ParentStride));
    for (double& x : parent) x = r.Real();
    Require(SurveyWeather::FGlobe::ValidData(parent,static_cast<int>(rings)), "invalid finite-volume parent");
    Live candidate;
    candidate.body = static_cast<int>(body); candidate.rings = static_cast<int>(rings); candidate.tick = tick;
    candidate.globe.Initialize(candidate.body,candidate.rings);
    candidate.globe.Unpack(parent);
    candidate.layers.resize(n); candidate.mineral.resize(n);
    for (size_t i=0; i<n; ++i)
    {
        candidate.layers[i] = {r.Real(),r.Real(),r.Real()};
        for (auto& b : candidate.mineral[i].bins) b = {r.Real(),r.Real(),r.Real()};
    }
    Require(r.Offset()+8 == src.size(), "invalid archive length");
    CheckState(candidate);
    destination = std::move(candidate);
}
}

