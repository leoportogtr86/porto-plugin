#include "AmpBank.h"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace porto::dsp {
// RC pairs are schematic references. Gains/bias/sag/voicing are reduced-model tuning,
// not tube operating points or a solved passive tone-stack network.
const std::array<AmpBank::Profile,AmpBank::modelCount> AmpBank::profiles_{{
    {2,1e6,22e-9,1500,25e-6, 2.8,.18,6500,.08,.32,.15,2.0}, // 5F1, SE 6V6
    {2,1e6,100e-9,820,25e-6, 3.3,.22,5800,.05,.42,0,2.4}, // 5E3, cathodyne/6V6
    {2,1e6,22e-9,820,250e-6, 2.6,.12,8000,.18,.22,.25,1.8}, // 5F6-A, follower/LTP
    {2,1e6,47e-9,1500,25e-6, 1.5,.06,10000,.42,.03,.50,1.1}, // AB763, four 6L6
    {2,1e6,22e-9,1500,25e-6, 2.0,.14,8200,.30,.19,.32,1.5}, // AA1164, cathodyne
    {2,1e6,22e-9,820,250e-6, 3.0,.12,7800,.14,.24,.22,2.0}, // JTM45, KT66
    {2,1e6,22e-9,2700,.68e-6, 4.3,.12,9000,.09,.08,.28,2.6}, // 1959 bright channel
    {3,470e3,22e-9,2700,.68e-6, 5.3,.34,7600,.07,.05,.30,2.0}, // 2203 cold clipper reduced
    {1,500e3,10e-9,2200,25e-6, 5.5,.25,7400,.02,.35,0,2.6}, // AC15 OS005 EF86
    {2,500e3,22e-9,1500,25e-6, 3.8,.19,9700,.16,.23,0,2.3}, // AC30 Top Boost
    {4,1e6,47e-9,1500,5e-6, 2.9,.10,7000,.12,.10,.36,1.6} // ODS #124 Skyline OD
}};
namespace {
double bound(float x,double lo,double hi,double fallback) noexcept { return std::isfinite(x) ? std::clamp(static_cast<double>(x),lo,hi) : fallback; }
double shape(double x,double bias) noexcept { const double v=x+bias; return v/(1+std::abs(v))-bias/(1+std::abs(bias)); }
}
const char* AmpBank::name(AmpModel model) noexcept {
    constexpr std::array<const char*,modelCount> names{"Fender Champ 5F1","Fender Deluxe 5E3","Fender Bassman 5F6-A","Fender Twin Reverb AB763","Fender Princeton AA1164","Marshall JTM45","Marshall Plexi 1959","Marshall JCM800 2203","Vox AC15 EF86","Vox AC30 Top Boost","Dumble ODS #124"};
    return names[static_cast<std::size_t>(std::clamp(static_cast<int>(model),0,modelCount-1))];
}
void AmpBank::setParameters(AmpParameters p) noexcept {
    requested_=std::clamp(static_cast<int>(p.model),0,modelCount-1);
    gainTarget_=gains_[static_cast<std::size_t>(std::lround(bound(p.gain,0,10,4)*10))];
    presenceTarget_=presenceGains_[static_cast<std::size_t>(std::lround(bound(p.presence,0,10,5)*10))];
    masterTarget_=masters_[static_cast<std::size_t>(std::lround((bound(p.masterDb,-24,0,-6)+24)*10))];
    tone_.setParameters({p.bassDb,p.midDb,p.trebleDb});
}
void AmpBank::prepare(double rate,AmpParameters p) noexcept {
    rate=std::isfinite(rate) ? std::clamp(rate,8000.,384000.) : 48000.;
    const double highRate=rate*4;
    auto coefficient=[highRate](double frequency) { return 1-std::exp(-2*std::numbers::pi*std::min(frequency,highRate*.4)/highRate); };
    for (std::size_t i=0;i<tables_.size();++i) {
        const auto& profile=profiles_[i];
        tables_[i]={coefficient(1/(2*std::numbers::pi*profile.resistance*profile.coupling)),
            coefficient(1/(2*std::numbers::pi*profile.cathodeR*profile.cathodeC)),coefficient(profile.treble),
            1-std::exp(-1/(.080*highRate)),coefficient(12),coefficient(250),coefficient(1500)};
    }
    for (std::size_t i=0;i<gains_.size();++i) { gains_[i]=.2+7.8*std::pow(static_cast<double>(i)/100,2); presenceGains_[i]=static_cast<double>(i)/100; }
    for (std::size_t i=0;i<masters_.size();++i) masters_[i]=std::pow(10.,(-24+.1*static_cast<double>(i))/20);
    double total=0;
    for (std::size_t i=0;i<fir_.size();++i) {
        const double n=static_cast<double>(i), offset=n-64;
        const double sinc=std::abs(offset)<.1 ? .2 : std::sin(.2*std::numbers::pi*offset)/(std::numbers::pi*offset);
        fir_[i]=sinc*(.42-.5*std::cos(2*std::numbers::pi*n/128)+.08*std::cos(4*std::numbers::pi*n/128)); total+=fir_[i];
    }
    for (auto& c:fir_) c/=total;
    input_.fill(0); output_.fill(0); inputHead_=outputHead_=0;
    tone_.prepare(rate,{p.bassDb,p.midDb,p.trebleDb});
    setParameters(p); gain_=gainTarget_; presence_=presenceTarget_; master_=masterTarget_;
    voices_={}; for (auto& v:voices_) v.model=requested_;
    active_=0; fade_=1; fadeStep_=1/(.020*highRate); smoothing_=1-std::exp(-1/(.020*highRate)); prepared_=true;
}
double AmpBank::voiceSample(Voice& v,double input) noexcept {
    const auto i=static_cast<std::size_t>(v.model); const auto& p=profiles_[i]; const auto& t=tables_[i];
    v.sag+=t.sag*(std::min(std::abs(input),4.)-v.sag);
    double x=input*gain_/(1+p.sag*v.sag);
    for (int stage=0;stage<p.stages;++stage) {
        const auto k=static_cast<std::size_t>(stage);
        v.coupling[k]+=t.coupling*(x-v.coupling[k]); x-=v.coupling[k];
        v.cathode[k]+=t.cathode*(x-v.cathode[k]);
        x+=.65*(x-v.cathode[k]);
        x=shape(x*p.gain/(stage==0 ? 1 : 1.4),stage%2 ? -p.bias : p.bias);
    }
    const double full=x;
    v.lowpass+=t.lowpass*(x-v.lowpass);
    x=v.lowpass+(full-v.lowpass)*presence_;
    v.lowMid+=t.lowMid*(x-v.lowMid); v.highMid+=t.highMid*(x-v.highMid);
    x-=p.scoop*(v.highMid-v.lowMid);
    x=shape(x*p.power/(1+p.feedback),p.bias*.2);
    v.dc+=t.dc*(x-v.dc); return std::clamp((x-v.dc)*(1-p.scoop*.5),-32.,32.);
}
float AmpBank::processSample(float input) noexcept {
    const double clean=std::isfinite(input) ? std::clamp(static_cast<double>(input),-32.,32.) : 0;
    if (!prepared_) return static_cast<float>(clean);
    if (fade_>=1 && voices_[static_cast<std::size_t>(active_)].model!=requested_) {
        active_=1-active_; voices_[static_cast<std::size_t>(active_)]=Voice{};
        voices_[static_cast<std::size_t>(active_)].model=requested_; fade_=0;
    }
    inputHead_=(inputHead_+input_.size()-1)%input_.size(); input_[inputHead_]=clean;
    double wet=0;
    for (std::size_t phase=0;phase<4;++phase) {
        gain_+=smoothing_*(gainTarget_-gain_); presence_+=smoothing_*(presenceTarget_-presence_); master_+=smoothing_*(masterTarget_-master_);
        double interpolated=0;
        for (std::size_t k=phase,j=0;k<fir_.size();k+=4,++j) interpolated+=fir_[k]*input_[(inputHead_+j)%input_.size()]*4;
        double sample=voiceSample(voices_[static_cast<std::size_t>(active_)],interpolated);
        if (fade_<1) { const double old=voiceSample(voices_[static_cast<std::size_t>(1-active_)],interpolated); sample=old+fade_*(sample-old); fade_=std::min(1.,fade_+fadeStep_); }
        outputHead_=(outputHead_+output_.size()-1)%output_.size(); output_[outputHead_]=sample;
        if (phase==0) for (std::size_t k=0;k<fir_.size();++k) wet+=fir_[k]*output_[(outputHead_+k)%output_.size()];
    }
    const double result=tone_.processSample(static_cast<float>(wet))*master_;
    return std::isfinite(result) ? static_cast<float>(std::clamp(result,-32.,32.)) : 0;
}
}
