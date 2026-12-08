#include "CabinetBank.h"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace porto::dsp {
namespace {
struct Profile { double highpass,lowpass,resonance,upper,notch,resonanceDb,upperDb,notchDb; };
constexpr std::array<Profile,6> profiles{{{105,4200,150,2700,700,3,2,-3},{75,5200,115,3000,650,2,2,-4},
    {70,5800,110,2600,800,2,3,-2},{65,4800,90,2400,500,4,3,-2},{80,5100,125,2100,900,3,4,-3},{85,4300,120,1800,700,5,4,-4}}};
std::array<double,5> peak(double frequency,double db,double q,double rate) noexcept {
    const double w=2*std::numbers::pi*std::min(frequency,rate*.4)/rate;
    const double a=std::pow(10.,db/40), alpha=std::sin(w)/(2*q), a0=1+alpha/a;
    return {(1+alpha*a)/a0,-2*std::cos(w)/a0,(1-alpha*a)/a0,-2*std::cos(w)/a0,(1-alpha/a)/a0};
}
}
double CabinetBank::Biquad::process(double x) noexcept { const double y=c[0]*x+z1; z1=c[1]*x-c[3]*y+z2; z2=c[2]*x-c[4]*y; return y; }
const char* CabinetBank::name(CabinetModel model) noexcept {
    constexpr std::array<const char*,6> names{"1x8 Tweed","1x12 Americano","2x12 Aberto","4x10 Tweed","2x12 Britânico","4x12 Britânico"};
    return names[static_cast<std::size_t>(std::clamp(static_cast<int>(model),0,modelCount-1))];
}
void CabinetBank::setParameters(CabinetParameters p) noexcept {
    model_=std::clamp(static_cast<int>(p.model),0,modelCount-1);
    const float brightness=std::isfinite(p.brightness) ? std::clamp(p.brightness,0.f,1.f) : .5f;
    // Store normalized table position; each model retains its own speaker bandwidth.
    targetLowpass_=static_cast<double>(brightness)*100;
    const float db=std::isfinite(p.levelDb) ? std::clamp(p.levelDb,-24.f,0.f) : -3;
    targetLevel_=levels_[static_cast<std::size_t>(std::lround((db+24)*10))];
}
void CabinetBank::prepare(double rate,CabinetParameters p) noexcept {
    rate=std::isfinite(rate) ? std::clamp(rate,8000.,384000.) : 48000.;
    smoothing_=1-std::exp(-1/(.020*rate)); voices_={};
    for (std::size_t i=0;i<profiles.size();++i) {
        const auto profile=profiles[i]; auto& table=tables_[i];
        table.highpass=1-std::exp(-2*std::numbers::pi*profile.highpass/rate);
        for (std::size_t j=0;j<table.lowpass.size();++j) {
            const double f=profile.lowpass*(.65+.7*static_cast<double>(j)/100);
            table.lowpass[j]=1-std::exp(-2*std::numbers::pi*std::min(f,rate*.4)/rate);
        }
        voices_[i].peaks[0].c=peak(profile.resonance,profile.resonanceDb,1,rate);
        voices_[i].peaks[1].c=peak(profile.upper,profile.upperDb,1.4,rate);
        voices_[i].peaks[2].c=peak(profile.notch,profile.notchDb,.7,rate);
    }
    for (std::size_t i=0;i<levels_.size();++i) levels_[i]=std::pow(10.,(-24+.1*static_cast<double>(i))/20);
    setParameters(p); lowpass_=targetLowpass_; level_=targetLevel_; wet_=0;
    weights_.fill(0); weights_[static_cast<std::size_t>(model_)]=1; prepared_=true;
}
float CabinetBank::processSample(float input,bool enabled) noexcept {
    const double clean=std::isfinite(input) ? std::clamp(static_cast<double>(input),-32.,32.) : 0;
    if (!prepared_) return static_cast<float>(clean);
    auto smooth=[this](double x,double target) { return std::abs(x-target)<1e-8 ? target : x+smoothing_*(target-x); };
    lowpass_=smooth(lowpass_,targetLowpass_); level_=smooth(level_,targetLevel_); wet_=smooth(wet_,enabled ? 1. : 0.);
    double sum=0;
    for (std::size_t i=0;i<voices_.size();++i) {
        auto& voice=voices_[i]; const auto& table=tables_[i]; double x=clean;
        for (auto& state:voice.highpass) { state+=table.highpass*(x-state); x-=state; }
        for (auto& peak:voice.peaks) x=peak.process(x);
        const auto index=static_cast<std::size_t>(std::clamp(lowpass_,0.,100.));
        const auto next=std::min<std::size_t>(index+1,100);
        const double c=table.lowpass[index]+(lowpass_-static_cast<double>(index))*(table.lowpass[next]-table.lowpass[index]);
        for (auto& state:voice.lowpass) { state+=c*(x-state); x=state; }
        weights_[i]=smooth(weights_[i],static_cast<int>(i)==model_ ? 1. : 0.); sum+=weights_[i]*x;
    }
    const double result=clean+wet_*(sum*level_-clean);
    return std::isfinite(result) ? static_cast<float>(std::clamp(result,-32.,32.)) : 0;
}
}
