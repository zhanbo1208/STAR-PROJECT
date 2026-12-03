#include "Archive.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace LayerArchive;
using namespace LayeredMineral;
static const FVector Star = FVector{1., .19, .08}.GetSafeNormal();

static Live Initial(int body, int rings)
{
    Live s;
    s.body = body; s.rings = rings; s.globe.Initialize(body,rings);
    s.layers.resize(s.globe.CellCount()); s.mineral.resize(s.globe.CellCount());
    for (int i=0; i<s.globe.CellCount(); ++i)
    {
        const auto& c = s.globe.Column(i);
        s.layers[i] = {5.*s.globe.Normal(i).Z, 3., -2.};
        for (auto& b : s.mineral[i].bins)
            b = {.5*c.SurfaceDust, .5*LowerFraction*c.AirDust, .5*(1.-LowerFraction)*c.AirDust};
    }
    return s;
}

static void Advance(Live& s, int steps)
{
    const auto relaxation = Relaxation::Create(1./7200.,StepSeconds);
    const double g = SurveyAtmosphere::GravityAtAltitude(SurveyAtmosphere::GetPlanet(s.body),0.);
    for (int t=0; t<steps; ++t)
    {
        for (int i=0; i<s.globe.CellCount(); ++i)
        {
            const auto& c = s.globe.Column(i);
            s.layers[i].Advance(c.HeatCapacity(),LowerFraction,2.8*(c.GroundK-c.AirK()),relaxation);
            // A manufactured bounded gust and measured cell pressure. No external supply.
            const double pressure = c.Gas()*g;
            const auto ref = SurveyAtmosphere::Sample(SurveyAtmosphere::GetPlanet(s.body),0.);
            const double specificR = ref.PressurePa/(ref.TemperatureK*ref.DensityKgM3);
            const double density = pressure/(specificR*c.AirK());
            const bool gust = s.tick < 120 && s.globe.Normal(i).X > .5;
            const Forcing force{LowerFraction,1./1200.,c.Wind.Size()+(gust?28.:0.),density,8.,60.,140.,1.,0.};
            for (int b=0; b<2; ++b)
            {
                const auto drag = Settling(Particles[b],g,density,pressure,1.8e-5);
                Require(drag.InTestEnvelope(),"restart scenario outside settling envelope");
                AdvanceBin(s.mineral[i].bins[b],force,drag.speedMS,StepSeconds);
            }
        }
        s.globe.Step(StepSeconds,SurveyWeather::SunAt(s.body,(s.tick+.5)*StepSeconds,Star));
        ++s.tick;
    }
}

static Bytes Read(const std::filesystem::path& path)
{
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    Require(f.good(),"cannot read archive");
    const std::streamoff length = f.tellg();
    const size_t maximum = 48+8*(2*48*48+2)*(ParentStride+LocalStride);
    Require(length>=0 && static_cast<size_t>(length)<=maximum,"archive size outside supported bounds");
    f.seekg(0);
    Bytes b(static_cast<size_t>(length));
    f.read(reinterpret_cast<char*>(b.data()),length);
    Require(f.good(),"short archive read");
    return b;
}

static void Save(const Live& s, const char* path)
{
    const Bytes data = Encode(s);
    std::ofstream f(path,std::ios::binary|std::ios::trunc);
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    f.close();
    Require(f.good(),"archive write failed");
}

int main(int argc, char** argv)
{
    try
    {
        if (argc != 7) throw std::invalid_argument("mode body rings steps input output");
        const std::string mode = argv[1];
        const int body = std::stoi(argv[2]), rings = std::stoi(argv[3]), steps = std::stoi(argv[4]);
        Require(body>=0 && body<4 && rings>=4 && rings<=48 && steps>=0 && steps<=100000,"unsupported scenario");
        Live state = Initial(body,rings);
        if (mode == "reject")
        {
            Advance(state,3);
            const auto original = Encode(state), candidate = Read(argv[5]);
            bool rejected = false;
            try { Restore(candidate,body,rings,state); } catch (const std::invalid_argument&) { rejected = true; }
            Require(rejected && original==Encode(state),"rejection changed live state or accepted the candidate");
            return 0;
        }
        Require(mode=="start" || mode=="resume","unsupported operation");
        if (mode=="resume") Restore(Read(argv[5]),body,rings,state);
        Advance(state,steps);
        Save(state,argv[6]);
        return 0;
    }
    catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}

