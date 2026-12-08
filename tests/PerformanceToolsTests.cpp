#include "dsp/NoiseGate.h"
#include "dsp/Tuner.h"
#include "control/MidiControl.h"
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
using namespace porto::dsp; using namespace porto::control;
int failures=0;
void check(bool condition,const char* text) { if (!condition) { ++failures; std::cerr<<"FAIL: "<<text<<'\n'; } }
}
int main() {
    for (double rate:{8000.,44100.,48000.,96000.,192000.,384000.}) {
        NoiseGateParameters p{-40,2,30,120,true}; NoiseGate a,b; a.prepare(rate,p); b.prepare(rate,p);
        check(a.processSample(0)==0,"gate preserves silence");
        track=true;
        for (int i=0;i<static_cast<int>(rate*.3);++i) { (void)a.processSample(.1f); (void)b.processSample(.1f); }
        track=false;
        check(a.isOpen() && a.gain()>.999f,"gate passes playing amplitude");
        // A signal in the hysteresis zone holds an open gate without reopening a closed one.
        for (int i=0;i<static_cast<int>(rate*.3);++i) (void)a.processSample(.007f);
        b.prepare(rate,p);
        for (int i=0;i<static_cast<int>(rate*.3);++i) (void)b.processSample(.007f);
        check(a.isOpen() && !b.isOpen(),"6 dB hysteresis prevents chatter");
        p.holdMs=200; a.prepare(rate,p);
        for (int i=0;i<static_cast<int>(rate*.1);++i) (void)a.processSample(.1f);
        for (int i=0;i<static_cast<int>(rate*.1);++i) (void)a.processSample(0);
        check(a.isOpen(),"hold retains opening through short gaps");
        for (int i=0;i<static_cast<int>(rate);++i) (void)a.processSample(.0001f);
        check(!a.isOpen() && a.processSample(.0001f)<1e-6,"gate attenuates noise below threshold");
        a.prepare(rate,p); b.prepare(rate,p);
        std::vector<float> whole(4096),split;
        for (std::size_t i=0;i<whole.size();++i) whole[i]=i<2000 ? .1f : .0001f;
        split=whole; p.thresholdDb=-30; a.setParameters(p); b.setParameters(p);
        track=true;
        for (auto& x:whole) x=a.processSample(x);
        for (std::size_t offset=0;offset<split.size();offset+=17)
            for (std::size_t i=offset;i<std::min(offset+17,split.size());++i) split[i]=b.processSample(split[i]);
        p.enabled=false; a.setParameters(p);
        for (int i=0;i<static_cast<int>(rate);++i) (void)a.processSample(.1f);
        track=false;
        check(whole==split,"gate automation independent of block boundaries");
        check(a.processSample(.123f)==.123f,"gate bypass converges to exact dry with no latency");
        p={-90,.5f,0,10,true}; a.prepare(rate,p);
        bool stable=true;
        for (int i=0;i<4096;++i) { auto x=a.processSample(i%2 ? 32.f : -32.f); stable &= std::isfinite(x) && std::abs(x)<=32; }
        check(stable,"gate extreme controls/input remain bounded");
        for (double frequency:{30.8677,41.2034,82.4069,110.,440.,987.7666}) {
            TunerCapture capture; capture.prepare(rate); TunerFrame frame,last; bool found=false;
            track=true;
            for (int i=0;i<static_cast<int>(rate*.7);++i) {
                const double phase=2*std::numbers::pi*frequency*i/rate;
                capture.push(static_cast<float>(.15*std::sin(phase)+.06*std::sin(2*phase)+.02*std::sin(3*phase)));
                if (capture.pop(frame)) { last=frame; found=true; }
            }
            track=false;
            PitchDetector detector; const auto reading=detector.analyze(last.samples,last.sampleRate);
            check(found && last.generation==capture.generation(),"capture provides frames with rate/generation metadata");
            check(reading.frequencyHz>0 && std::abs(1200*std::log2(reading.frequencyHz/frequency))<5,"tuner detects harmonic guitar/bass signal within 5 cents across rates");
        }
    }
    NoiseGate fast,slow; fast.prepare(48000,{-40,2,0,10,true}); slow.prepare(48000,{-40,2,0,500,true});
    for (int i=0;i<24000;++i) { (void)fast.processSample(.1f); (void)slow.processSample(.1f); }
    for (int i=0;i<10000;++i) { (void)fast.processSample(.0001f); (void)slow.processSample(.0001f); }
    check(slow.gain()>fast.gain()*20,"release control preserves audible note decay longer");
    NoiseGate quickAttack,slowAttack; quickAttack.prepare(48000,{-40,.5f,0,120,true}); slowAttack.prepare(48000,{-40,20,0,120,true});
    for (int i=0;i<240;++i) { (void)quickAttack.processSample(.1f); (void)slowAttack.processSample(.1f); }
    check(quickAttack.gain()>slowAttack.gain()*3,"attack control changes audible transient");
    PitchDetector detector; std::array<float,4096> data{};
    check(detector.analyze(data,12000).frequencyHz==0,"tuner rejects silence");
    data.fill(.1f); check(detector.analyze(data,12000).frequencyHz==0,"tuner rejects DC");
    unsigned random=17;
    for (auto& x:data) { random=random*1664525u+1013904223u; x=(static_cast<float>(random>>8)/16777216-.5f)*.2f; }
    check(detector.analyze(data,12000).frequencyHz==0,"tuner rejects nonperiodic noise");
    data[100]=std::numeric_limits<float>::quiet_NaN();
    check(detector.analyze(data,12000).frequencyHz==0,"tuner rejects nonfinite frames");
    const auto e=PitchDetector::note(82.406889); check(e.midiNote==40 && std::abs(e.cents)<.01,"tuner names guitar E2");
    const auto sharp=PitchDetector::note(440*std::pow(2.,25./1200)); check(sharp.midiNote==69 && std::abs(sharp.cents-25)<.01,"tuner reports cents");
    check(PitchDetector::note(442,442).midiNote==69 && std::abs(PitchDetector::note(442,442).cents)<.01,"A4 calibration works");
    SpscQueue<int,4> queue; int value=-1;
    check(!queue.pop(value),"empty queue does not read");
    check(queue.push(1) && queue.push(2) && queue.push(3) && !queue.push(4),"queue overrun drops new data");
    check(queue.pop(value) && value==1 && queue.push(4),"queue wraps without overwriting unread data");
    check(queue.pop(value) && value==2 && queue.pop(value) && value==3 && queue.pop(value) && value==4,"queue retains ordering");
    MidiControl midi;
    track=true;
    auto command=midi.handle({0xb0,20,127});
    check(command.action==MidiAction::gate && command.toggle,"CC20 toggles gate");
    check(midi.handle({0xb0,20,127}).action==MidiAction::count,"held CC does not retrigger");
    check(midi.handle({0xb0,20,0}).action==MidiAction::count,"momentary release ignored");
    check(midi.handle({0xb0,20,64}).action==MidiAction::gate,"next press retriggers");
    midi.setFollowCC(true); command=midi.handle({0xb0,21,0});
    check(command.action==MidiAction::drive && !command.toggle && command.value==0,"latched CC follows off state");
    check(midi.handle({0xb0,21,127}).value==1,"latched CC follows on state");
    midi.setChannel(2); check(midi.handle({0xb0,22,127}).action==MidiAction::count,"channel filter rejects other channel");
    check(midi.handle({0xb1,22,127}).action==MidiAction::fx1,"channel filter accepts selected channel");
    midi.setChannel(0); midi.setFollowCC(false);
    check(midi.learn(MidiAction::tuner,{0x90,60,100}),"learn accepts note on");
    check(midi.handle({0x90,60,100}).action==MidiAction::tuner,"learned note toggles tuner");
    check(midi.handle({0x90,60,100}).action==MidiAction::count,"repeated note on does not retrigger");
    check(midi.handle({0x90,60,0}).action==MidiAction::count,"velocity-zero note on releases");
    check(midi.handle({0x90,60,100}).action==MidiAction::tuner,"note retriggers after release");
    check(!midi.learn(MidiAction::volume,{0x90,60,100}),"volume learn requires CC");
    check(midi.learn(MidiAction::gate,{0xb0,7,100}) && midi.binding(MidiAction::volume).number==-1,"learn resolves duplicate assignment explicitly");
    check(!midi.learn(static_cast<MidiAction>(-1),{0xb0,2,127}),"invalid learn target rejected");
    check(midi.binding(MidiAction::count).number==-1,"invalid binding query rejected");
    midi.reset(); command=midi.handle({0xb0,7,127});
    check(command.action==MidiAction::volume && command.value==1,"CC7 maps normalized volume maximum");
    check(midi.handle({0xf0,20,127}).action==MidiAction::count,"system messages ignored");
    track=false;
    check(allocations==0 && frees==0,"gate audio/capture/MIDI processing allocate and free nothing");
    std::cout<<"Performance tools: "<<failures<<" failure(s)\n"; return failures ? 1 : 0;
}
