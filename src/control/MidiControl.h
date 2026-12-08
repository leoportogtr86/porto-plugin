#pragma once
#include <array>
#include <cstdint>
namespace porto::control {
enum class MidiAction { gate, drive, fx1, fx2, delay, reverb, experimental, tuner, internalAmp, cabinet, volume, count };
struct MidiEvent { std::uint8_t status=0, number=0, value=0; };
struct MidiCommand {
    MidiAction action=MidiAction::count;
    bool toggle=false;
    float value=0;
};
struct MidiBinding { bool note=false; int number=20; };
// Called only by the UI consumer. MIDI thread merely queues three-byte events.
class MidiControl {
public:
    MidiControl() noexcept { reset(); }
    void reset() noexcept {
        for (int i=0;i<10;++i) bindings_[static_cast<std::size_t>(i)]={false,20+i};
        bindings_[10]={false,7}; clearHeld();
    }
    void clearHeld() noexcept { for (auto& channel:held_) channel.fill(false); }
    void setChannel(int channel) noexcept { channel_=channel>=0 && channel<=16 ? channel : 0; clearHeld(); }
    void setFollowCC(bool follow) noexcept { follow_=follow; clearHeld(); }
    MidiBinding binding(MidiAction a) const noexcept { return a>=MidiAction::gate && a<MidiAction::count ? bindings_[static_cast<std::size_t>(a)] : MidiBinding{false,-1}; }
    bool learn(MidiAction action, MidiEvent e) noexcept {
        const auto kind=e.status & 0xf0;
        if (action<MidiAction::gate || action>=MidiAction::count || !accept(e) || (kind!=0xb0 && kind!=0x90) || (kind==0x90 && e.value==0)) return false;
        if (action==MidiAction::volume && kind!=0xb0) return false;
        const MidiBinding next{kind==0x90,e.number};
        // One gesture controls one target; unassign a conflicting target.
        for (auto& b:bindings_) if (b.note==next.note && b.number==next.number) b.number=-1;
        bindings_[static_cast<std::size_t>(action)]=next; clearHeld(); return true;
    }
    MidiCommand handle(MidiEvent e) noexcept {
        if (!accept(e)) return {};
        const int kind=e.status & 0xf0;
        if (kind!=0xb0 && kind!=0x90 && kind!=0x80) return {};
        const bool note=kind!=0xb0;
        const bool high=note ? kind==0x90 && e.value>0 : e.value>=64;
        const auto channel=static_cast<std::size_t>((e.status & 15));
        for (std::size_t i=0;i<bindings_.size();++i) {
            const auto b=bindings_[i]; if (b.note!=note || b.number!=e.number) continue;
            const bool was=held_[channel][i]; held_[channel][i]=high;
            const auto action=static_cast<MidiAction>(i);
            if (action==MidiAction::volume) return {action,false,static_cast<float>(e.value)/127};
            if (!note && follow_) return {action,false,high ? 1.f : 0.f};
            if (high && !was) return {action,true,1};
            return {};
        }
        return {};
    }
private:
    bool accept(MidiEvent e) const noexcept {
        return e.status>=0x80 && e.status<0xf0 && e.number<128 && e.value<128
            && (channel_==0 || (e.status & 15)+1==channel_);
    }
    std::array<MidiBinding,11> bindings_{};
    std::array<std::array<bool,11>,16> held_{};
    int channel_=0;
    bool follow_=false;
};
}
