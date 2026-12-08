#include "dsp/AmpBank.h"
#include "dsp/CabinetBank.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <numbers>
#include <vector>
namespace { bool track = false; int allocations = 0, frees = 0; }
void* operator new(std::size_t n) { if (track) ++allocations; if (auto* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { if (track && p) ++frees; std::free(p); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }
namespace {
using namespace porto::dsp;
int failures=0;
void check(bool ok,const char* text) { if (!ok) { ++failures; std::cerr<<"FAIL: "<<text<<'\n'; } }
std::vector<float> ampResponse(AmpParameters p,float amplitude=.05f,double frequency=330) {
    AmpBank amp; amp.prepare(48000,p); std::vector<float> out(12000);
    for (std::size_t i=0;i<out.size();++i) out[i]=amp.processSample(amplitude*static_cast<float>(std::sin(2*std::numbers::pi*frequency*static_cast<double>(i)/48000)));
    return out;
}
double energy(const auto& x) { double sum=0; for (std::size_t i=x.size()/2;i<x.size();++i) sum+=static_cast<double>(x[i])*x[i]; return sum; }
double difference(const auto& a,const auto& b) { double sum=0; for (std::size_t i=a.size()/2;i<a.size();++i) sum+=std::abs(a[i]-b[i]); return sum; }
double cabinetEnergy(CabinetParameters p,double frequency) {
    CabinetBank cab; cab.prepare(48000,p); double sum=0;
    for (int i=0;i<16000;++i) { const float x=cab.processSample(.05f*static_cast<float>(std::sin(2*std::numbers::pi*frequency*i/48000))); if(i>8000)sum+=static_cast<double>(x)*x; }
    return sum;
}
}
int main() {
    check(AmpBank::modelCount==11,"eleven internal amplifiers including Dumble");
    std::array<std::vector<float>,11> responses;
    for (int model=0;model<AmpBank::modelCount;++model) {
        AmpParameters p; p.model=static_cast<AmpModel>(model); responses[static_cast<std::size_t>(model)]=ampResponse(p);
        p.gain=9; const auto driven=ampResponse(p);
        check(difference(responses[static_cast<std::size_t>(model)],driven)>1,"gain audibly changes every amp");
        p.masterDb=-18; const auto quiet=ampResponse(p);
        check(std::abs(energy(quiet)/energy(driven)-std::pow(10.,-12./10))<1e-5,"master dB gain accurate for every amp");
        p.masterDb=-6; p.gain=4; p.presence=0; const auto dark=ampResponse(p,.05f,6500);
        p.presence=10; const auto bright=ampResponse(p,.05f,6500);
        check(difference(dark,bright)>.02,"presence audibly changes every amp bandwidth");
        for (int band=0;band<3;++band) {
            p={}; p.model=static_cast<AmpModel>(model);
            if(band==0)p.bassDb=12; if(band==1)p.midDb=12; if(band==2)p.trebleDb=12;
            check(difference(responses[static_cast<std::size_t>(model)],ampResponse(p))>.1,"every tone knob changes output for every amp");
        }
    }
    for (std::size_t i=0;i<responses.size();++i) for (std::size_t j=i+1;j<responses.size();++j)
        check(difference(responses[i],responses[j])>.1,"amp models have distinct transfers");
    for (double rate:{8000.,44100.,48000.,96000.,192000.,384000.}) {
        for (int model=0;model<AmpBank::modelCount;++model) {
            AmpParameters p; p.model=static_cast<AmpModel>(model); p.gain=10; p.masterDb=0; p.bassDb=p.midDb=p.trebleDb=12;
            AmpBank a,b; a.prepare(rate,p); b.prepare(rate,p);
            bool silent=true; for(int i=0;i<100;++i)silent &= a.processSample(0)==0;
            check(silent,"all amps preserve fresh silence"); a.prepare(rate,p);
            std::array<float,2048> whole{},split{};
            for(std::size_t i=0;i<whole.size();++i)whole[i]=i%2 ? 32.f : -32.f; split=whole;
            p.model=static_cast<AmpModel>((model+1)%11);
            track=true; a.setParameters(p); b.setParameters(p);
            a.process(whole);
            for(std::size_t offset=0;offset<split.size();offset+=17)b.process(std::span<float>(split).subspan(offset,std::min<std::size_t>(17,split.size()-offset)));
            track=false;
            check(whole==split,"amp automation/type switch independent of blocks");
            check(std::all_of(whole.begin(),whole.end(),[](float x){return std::isfinite(x)&&std::abs(x)<=32;}),"amp extremes bounded across sample rates");
        }
        for (int model=0;model<CabinetBank::modelCount;++model) {
            CabinetParameters p{static_cast<CabinetModel>(model),1,0}; CabinetBank a,b; a.prepare(rate,p);b.prepare(rate,p);
            check(a.processSample(0)==0,"all cabinets preserve silence"); (void)b.processSample(0);
            bool stable=true; track=true;
            for(int i=0;i<4096;++i) {
                if(i%128==0) { p.model=static_cast<CabinetModel>((model+i/128)%6); a.setParameters(p); b.setParameters(p); }
                const auto x=a.processSample(i%2 ? 32.f : -32.f),y=b.processSample(i%2 ? 32.f : -32.f);
                stable &= x==y && std::isfinite(x)&&std::abs(x)<=32;
            }
            for(int i=0;i<static_cast<int>(rate);++i)(void)a.processSample(.1f,false);
            track=false;
            check(stable,"cabinet transitions stable and deterministic");
            check(a.processSample(.1f,false)==.1f,"cabinet bypass settles to exact zero-latency dry");
        }
    }
    for(int model=0;model<CabinetBank::modelCount;++model) {
        CabinetParameters p{static_cast<CabinetModel>(model),.5f,0};
        const double mid=cabinetEnergy(p,1000), high=cabinetEnergy(p,12000),low=cabinetEnergy(p,20);
        check(high<mid*.02 && low<mid*.02,"each cabinet attenuates sub bass and high fizz");
        p.brightness=0; const auto dark=cabinetEnergy(p,6000);p.brightness=1;
        check(cabinetEnergy(p,6000)>dark*1.5,"brightness changes audible cabinet high response");
        p.brightness=.5f;p.levelDb=-12;
        check(std::abs(cabinetEnergy(p,1000)/mid-std::pow(10.,-12./10))<.001,"cabinet level in dB accurate");
    }
    AmpBank invalid; AmpParameters p; p.model=static_cast<AmpModel>(99); p.gain=std::numeric_limits<float>::quiet_NaN();p.masterDb=std::numeric_limits<float>::infinity();
    invalid.prepare(std::numeric_limits<double>::quiet_NaN(),p);
    CabinetBank cab; cab.prepare(0,{static_cast<CabinetModel>(99),p.gain,p.masterDb});
    for(float x:{p.gain,p.masterDb,-p.masterDb,std::numeric_limits<float>::max(),0.f})check(std::isfinite(invalid.processSample(x))&&std::isfinite(cab.processSample(x)),"invalid amp/cab parameters and samples sanitized");
    check(allocations==0&&frees==0,"amp/cab parameter changes and processing allocate/free nothing");
    std::cout<<"Amp/cab tests: "<<failures<<" failure(s)\n"; return failures ? 1 : 0;
}
