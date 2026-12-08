#include "Tuner.h"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace porto::dsp {
void TunerCapture::prepare(double rate) noexcept {
    rate=std::isfinite(rate) ? std::clamp(rate,8000.,384000.) : 48000.;
    decimation_=static_cast<int>(std::ceil(rate/12000)); pending_.sampleRate=rate/decimation_;
    ++pending_.generation; filled_=0; phase_=0; low1_=low2_=0;
    coefficient_=static_cast<float>(1-std::exp(-2*std::numbers::pi*1800/rate));
}
void TunerCapture::push(float input) noexcept {
    const float x=std::isfinite(input) ? std::clamp(input,-1.f,1.f) : 0;
    low1_+=coefficient_*(x-low1_); low2_+=coefficient_*(low1_-low2_);
    if (++phase_ < decimation_) return;
    phase_=0; pending_.samples[filled_++]=low2_;
    if (filled_ == pending_.samples.size()) { (void)frames_.push(pending_); filled_=0; }
}
PitchReading PitchDetector::analyze(std::span<const float> x, double rate) noexcept {
    if (x.size()<1024 || x.size()>4096 || !std::isfinite(rate) || rate<4000 || rate>12000) return {};
    double mean=0;
    for (float value:x) { if (!std::isfinite(value)) return {}; mean+=value; }
    mean/=static_cast<double>(x.size());
    double power=0; for (float value:x) power+=(value-mean)*(value-mean);
    if (power/static_cast<double>(x.size()) < 1e-7) return {};
    const int minLag=std::max(2,static_cast<int>(rate/1200));
    const int maxLag=std::min(static_cast<int>(x.size()/2)-1,static_cast<int>(std::ceil(rate/30))+1);
    const auto window=x.size()-static_cast<std::size_t>(maxLag)-4;
    difference_[0]=1; double sum=0;
    for (int lag=1;lag<=maxLag;++lag) {
        double d=0;
        for (std::size_t i=0;i<window;++i) { const double delta=static_cast<double>(x[i])-x[i+static_cast<std::size_t>(lag)]; d+=delta*delta; }
        sum+=d; difference_[static_cast<std::size_t>(lag)]=sum>0 ? d*lag/sum : 1;
    }
    for (int lag=minLag;lag<maxLag;++lag) {
        if (difference_[static_cast<std::size_t>(lag)] >= .15) continue;
        while (lag+1<maxLag && difference_[static_cast<std::size_t>(lag+1)]<difference_[static_cast<std::size_t>(lag)]) ++lag;
        const auto i=static_cast<std::size_t>(lag);
        const double a=difference_[i-1], b=difference_[i], c=difference_[i+1];
        const double denominator=a-2*b+c;
        const double offset=std::abs(denominator)>1e-12 ? std::clamp(.5*(a-c)/denominator,-.5,.5) : 0;
        // Refine fractional lag with cubic waveform interpolation. A parabolic
        // CMNDF estimate alone is noticeably biased on high guitar notes.
        auto error=[&](double period) {
            double result=0;
            for (std::size_t sample=1;sample<window;++sample) {
                const double position=static_cast<double>(sample)+period;
                const auto j=static_cast<std::size_t>(position); const double t=position-static_cast<double>(j);
                const double a0=x[j-1],a1=x[j],a2=x[j+1],a3=x[j+2];
                const double interpolated=a1+.5*t*(a2-a0+t*(2*a0-5*a1+4*a2-a3+t*(3*(a1-a2)+a3-a0)));
                const double delta=static_cast<double>(x[sample])-interpolated; result+=delta*delta;
            }
            return result;
        };
        double lo=std::max(2.,lag+offset-.75),hi=lag+offset+.75;
        constexpr double ratio=.6180339887498949;
        double l=hi-ratio*(hi-lo),r=lo+ratio*(hi-lo),el=error(l),er=error(r);
        for (int iteration=0;iteration<14;++iteration) {
            if (el<er) { hi=r; r=l; er=el; l=hi-ratio*(hi-lo); el=error(l); }
            else { lo=l; l=r; el=er; r=lo+ratio*(hi-lo); er=error(r); }
        }
        const double frequency=rate/((lo+hi)*.5);
        if (frequency<30 || frequency>1200) return {};
        return {frequency,std::clamp(1-b,0.,1.)};
    }
    return {};
}
TunerNote PitchDetector::note(double frequency, double reference) noexcept {
    if (!std::isfinite(frequency) || frequency<=0 || !std::isfinite(reference) || reference<430 || reference>450) return {};
    const double midi=69+12*std::log2(frequency/reference);
    const int nearest=static_cast<int>(std::lround(midi));
    if (nearest<0 || nearest>127) return {};
    return {nearest,100*(midi-nearest)};
}
}
