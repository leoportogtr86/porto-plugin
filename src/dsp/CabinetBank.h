#pragma once
#include <array>
#include <span>
namespace porto::dsp {
enum class CabinetModel { tweed8, american12, open212, tweed410, british212, british412, count };
struct CabinetParameters { CabinetModel model=CabinetModel::american12; float brightness=.5f, levelDb=-3; };
// Algorithmic speaker/cabinet filters; not measured IRs. No block latency.
class CabinetBank {
public:
    static constexpr int modelCount=static_cast<int>(CabinetModel::count);
    static const char* name(CabinetModel) noexcept;
    void prepare(double sampleRate,CabinetParameters initial={}) noexcept;
    void setParameters(CabinetParameters) noexcept;
    float processSample(float,bool enabled=true) noexcept;
private:
    struct Biquad { std::array<double,5> c{}; double z1=0,z2=0; double process(double) noexcept; };
    struct Voice { std::array<double,2> highpass{}; std::array<double,4> lowpass{}; std::array<Biquad,3> peaks{}; };
    struct Table { double highpass=0; std::array<double,101> lowpass{}; };
    std::array<Table,modelCount> tables_{};
    std::array<Voice,modelCount> voices_{};
    std::array<double,modelCount> weights_{};
    std::array<double,241> levels_{};
    int model_=1;
    double lowpass_=0,targetLowpass_=0,level_=1,targetLevel_=1,wet_=0,smoothing_=0;
    bool prepared_=false;
};
}
