#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

namespace yodo {
constexpr float pi = std::numbers::pi_v<float>;
inline float dbGain(float db) noexcept { return std::pow(10.f, db / 20.f); }
inline float finite(float x) noexcept { return std::isfinite(x) ? x : 0.f; }
inline float pole(float hz, double rate) noexcept { return 1.f - std::exp(-2.f * pi * hz / static_cast<float>(rate)); }

// Gain dial v0.10: allocate more travel to clean and edge-of-breakup.
// (0.4 ^ 2.0704345) = 0.15, so new 4.0 reproduces the old 1.5.
inline constexpr float gainTaperExponent=2.070434545f;
inline constexpr float defaultGain=4.f;
inline float legacyGainFromDial(float dial) noexcept {
    return 10.f*std::pow(std::clamp(dial,0.f,10.f)*.1f,gainTaperExponent);
}
inline float gainDialFromLegacy(float legacy) noexcept {
    return 10.f*std::pow(std::clamp(legacy,0.f,10.f)*.1f,1.f/gainTaperExponent);
}

struct Controls {
    float input = 0.f;       // dB before the amplifier
    float gain = defaultGain; // 0..10, v0.10 dial scale
    float bass = 3.5f;
    float treble = 6.f;
    float master = 4.5f;    // output-stage drive, not DAW output
    float reverb = 1.5f;
    float output = 0.f;    // independent post-amp dB
    bool cabinet = true;
    bool tight = false;
    bool reverbAfter = false;
    float irLevel = 0.f;    // dB, loaded cabinet IR only
    int voice = 0;
    bool twelve = false;
};

struct Preset { const char* name; Controls controls; };
inline const std::array<Preset, 11> presets {{
    {"Pure clean",  {0,3,4.5f,6,4.5f,2,0}},
    {"Main clean",  {}},
    {"Edge",        {0,5,3,6,4.5f,1.8f,0}},
    {"Blues crunch",{0,6.5f,2.5f,5.5f,4.5f,1.2f,0}},
    {"Full drive",  {0,8,2,5,4.5f,.8f,0}},
    {"Bright clean",{0,4,2.5f,8,4.5f,2.5f,0}},
    {"Warm clean",  {0,4,5,4,4.5f,2,0}},
    {"'64 Clean",   {0,4,5,7,4.5f,1,-3,true,false,false,0,1}},
    {"'64 Sweet spot",{0,7,5,4,4.5f,1,-4,true,false,false,0,1}},
    {"'64 Cranked", {0,10,5,7,4.5f,.5f,-5,true,false,false,0,1}},
    {"'62 Balanced drive",{0,6,5,5,4.5f,0,0,true,false,false,0,2,true}}
}};

struct Smoother {
    float v{}, target{}, a{};
    void reset(float val, double sr, float ms=18.f) { v = target = val; a = pole(1000.f / (2.f*pi*ms), sr); }
    float tick() noexcept { return v += a * (target - v); }
};

struct OnePole {
    float z{}, a{};
    void init(float hz, double sr) { z = 0.f; a = pole(hz,sr); }
    float low(float x) noexcept { z += a*(x-z); return z; }
    float high(float x) noexcept { return x-low(x); }
};

struct Biquad {
    float b0=1.f,b1{},b2{},a1{},a2{},z1{},z2{};
    void set(float nb0,float nb1,float nb2,float na0,float na1,float na2) {
        b0=nb0/na0; b1=nb1/na0; b2=nb2/na0; a1=na1/na0; a2=na2/na0; z1=z2=0.f;
    }
    void highpass(float hz,float q,double sr) {
        float w=2.f*pi*hz/static_cast<float>(sr), c=std::cos(w), a=std::sin(w)/(2.f*q);
        set((1+c)*.5f,-1-c,(1+c)*.5f,1+a,-2*c,1-a);
    }
    void lowpass(float hz,float q,double sr) {
        float w=2.f*pi*hz/static_cast<float>(sr), c=std::cos(w), a=std::sin(w)/(2.f*q);
        set((1-c)*.5f, 1-c,(1-c)*.5f,1+a,-2*c,1-a);
    }
    void peak(float hz,float q,float db,double sr) {
        float w=2.f*pi*hz/static_cast<float>(sr), c=std::cos(w), s=std::sin(w)/(2.f*q), a=dbGain(db*.5f);
        set(1+s*a,-2*c,1-s*a,1+s/a,-2*c,1-s/a);
    }
    float tick(float x) noexcept {
        float y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y;
    }
};

// Fixed 4x linear-phase interpolation/decimation. Two 65-tap filters have
// 32 high-rate samples of delay each = 16 host samples overall.
class Oversampler {
    static constexpr int taps=65;
    std::array<float,taps> h{}, down{};
    std::array<float,17> up{};
    int iu=0, id=0;
public:
    static constexpr int latency=16;
    void reset() {
        up.fill(0);down.fill(0);iu=id=0;
        float sum=0;
        for(int i=0;i<taps;++i) {
            float n=static_cast<float>(i-32), fc=.1125f;
            float sinc=n==0.f?2.f*fc:std::sin(2.f*pi*fc*n)/(pi*n);
            float window=.42f-.5f*std::cos(2.f*pi*i/64.f)+.08f*std::cos(4.f*pi*i/64.f);
            h[static_cast<std::size_t>(i)]=sinc*window;sum+=sinc*window;
        }
        for(auto& c:h)c/=sum;
    }
    template<class Process> float tick(float x,Process&& process) noexcept {
        iu=(iu+1)%17;up[static_cast<std::size_t>(iu)]=x;
        float output=0.f;
        for(int phase=0;phase<4;++phase) {
            float y=0.f;
            for(int k=phase,j=0;k<taps;k+=4,++j)
                y+=4.f*h[static_cast<std::size_t>(k)]*up[static_cast<std::size_t>((iu-j+17)%17)];
            id=(id+1)%taps; down[static_cast<std::size_t>(id)]=process(y);
            // Decimate at phase zero so the group delay is an integer 16.
            if(phase==0)
                for(int k=0;k<taps;++k)
                    output+=h[static_cast<std::size_t>(k)]*down[static_cast<std::size_t>((id-k+taps)%taps)];
        }
        return output;
    }
};

struct Delay {
    std::vector<float> data;
    std::size_t pos{};
    float lp{};
    void prepare(double sr,float ms) { data.assign(std::max<std::size_t>(1, static_cast<std::size_t>(sr*ms*.001)),0.f); pos=0;lp=0; }
    float allpass(float x) noexcept {
        const float out=data[pos]+.57f*x;
        data[pos]=x-.57f*out;
        advance();
        return out;
    }
    void advance() noexcept { if(++pos==data.size())pos=0; }
};

// Type 4 long tank. The pickup sees a one-way transit first, then
// successive round trips. Stretched allpasses delay the upper partials
// most strongly near the spring's dispersive cutoff.
class SpringTank {
    struct Path {
        Delay travel;
        std::array<Delay,36> sections;
        std::array<Delay,4> scattering;
        float gain{},loss{},reflection{};
        void prepare(double sr,float ms,float cutoff,float seconds) {
            travel.prepare(sr,ms);
            for(size_t i=0;i<sections.size();++i) {
                const float spread=1.f+.035f*(static_cast<float>(i%7)-3.f);
                sections[i].prepare(sr,500.f*spread/cutoff+500.f/static_cast<float>(sr));
            }
            // Small reflections at the spring joins build density on
            // later passes while retaining the distinct first chirp.
            constexpr float times[]{.83f,1.63f,2.77f,4.31f};
            for(size_t i=0;i<scattering.size();++i)
                scattering[i].prepare(sr,times[i]*ms/72.f);
            gain=std::pow(.001f,(ms+11.f)/(1000.f*seconds));
            loss=pole(5700.f,sr);
            reflection=0;
        }
        float tick(float send) noexcept {
            float y=travel.data[travel.pos];
            // Tap the two-way delay at half length for the first arrival.
            float pickup=travel.data[(travel.pos+travel.data.size()/2)%travel.data.size()];
            travel.lp+=loss*(y-travel.lp);
            reflection=gain*travel.lp;
            for(auto& d:scattering)reflection=d.allpass(reflection);
            for(auto& d:sections)send=d.allpass(send);
            travel.data[travel.pos]=send;
            travel.advance();
            return pickup;
        }
    };
    Path a,b;
    Biquad driver, pickup, band;
    OnePole rumble;
public:
    void prepare(double sr,int channel) {
        a.prepare(sr,64.f+.45f*channel,4100.f,3.55f);
        b.prepare(sr,80.f-.55f*channel,3650.f,3.15f);
        driver.highpass(285.f,.68f,sr);
        band.peak(2150.f,.85f,3.5f,sr);
        pickup.lowpass(4850.f,.65f,sr);
        rumble.init(165.f,sr);
    }
    float tick(float x) noexcept {
        // Weak energy-preserving coupling at the anchors, with polarity
        // reversal on reflection. Capture both states before advancing.
        const float u=a.reflection,v=b.reflection;
        const float send=driver.tick(x);
        const float left=a.tick(send-.96f*u+.28f*v);
        const float right=b.tick(.91f*send-.28f*u-.96f*v);
        return .52f*rumble.high(pickup.tick(band.tick(left+right)));
    }
};

class AmpChannel {
    Oversampler os;
    OnePole inputHP, preLow, bright, interHP, interLow, envelope, postHP;
    OnePole cabHP,largeHP,largeShelf;
    Biquad largeBody,largeCut,largeMid,largeLP,largeLP2;
    Biquad tightHP, resonance, scoop, presence, cabBody,cabDip,cabChime,cabRim;
    std::array<Biquad,4> cabRollOff;
    SpringTank room,postRoom;
    float previousReturn{},sendSum{};
public:
    void prepare(double sr,int ch) {
        os.reset(); double fs=sr*4.;
        inputHP.init(44.f,fs);preLow.init(175.f,fs);bright.init(1200.f,fs);
        interHP.init(55.f,fs);interLow.init(7200.f,fs);
        tightHP.highpass(128.f,.63f,fs);
        resonance.peak(98.f,1.f,4.5f,fs);
        scoop.peak(480.f,.65f,-3.f,fs);
        presence.peak(3200.f,.85f,2.f,fs);
        envelope.init(6.f,fs);postHP.init(22.f,fs);
        // Larger open-back combo reference for the Brownface voice.
        largeHP.init(52.f,sr);
        largeBody.peak(79.f,2.f,4.4f,sr);
        largeCut.peak(145.f,.76f,-3.6f,sr);
        largeMid.peak(1470.f,1.f,-2.5f,sr);
        largeShelf.init(1800.f,sr);
        largeLP.lowpass(4400.f,.78f,sr);
        largeLP2.lowpass(5600.f,.71f,sr);
        // P10R combo references share a low-mid dip, cone breakup
        // around 2.7 kHz and a steep fall above the upper shoulder.
        cabHP.init(95.f,sr);
        cabBody.peak(110.f,1.65f,3.8f,sr);
        cabDip.peak(205.f,2.f,-3.6f,sr);
        cabChime.peak(2690.f,1.55f,6.f,sr);
        cabRim.peak(4890.f,2.4f,3.f,sr);
        constexpr float q[]{.5098f,.6013f,.9f,2.563f};
        for(size_t i=0;i<cabRollOff.size();++i)
            cabRollOff[i].lowpass(5380.f,q[i],sr);
        previousReturn=sendSum=0.f;
        room.prepare(sr,ch);postRoom.prepare(sr,ch);
    }
    float tick(float in,float gain,float bass,float treble,float master,float tight,float vintage,float ceiling,float verb,float after) noexcept {
        // Average the four preamp phases into the driver. Interpolate the
        // return into the phase inverter so loud tails share power-stage sag.
        const float wet=verb*room.tick(.25f*sendSum*(1.f-after));
        sendSum=0.f;
        const float step=.25f*(wet-previousReturn);
        return os.tick(in,[&](float x) {
            x=inputHP.high(x);
            x+=tight*(tightHP.tick(x)-x);
            // Biased input triode, passive tone shaping and volume pot.
            x=std::tanh(1.3f*x+.12f)-.1194273f;
            const float scooped=scoop.tick(resonance.tick(x));
            x+=vintage*(scooped-x);
            x+=(bass-1.f)*preLow.low(x)+(treble-1.f)*bright.high(x);
            const float recovery=interLow.low(interHP.high(std::tanh(gain*x-.16f)+.1586485f));
            // Cathodyne imbalance and shared supply sag in the push-pull pair.
            sendSum+=std::tanh(1.6f*recovery);
            previousReturn+=step;
            const float drive=(recovery+previousReturn)*master*2.f;
            const float supply=1.f/(1.f+.26f*envelope.low(std::abs(drive)));
            const float pair=.5f*(std::tanh(drive+.21f)-std::tanh(.92f*(.21f-drive)+.0168f));
            const float stage=postHP.high(pair*supply);
            return ceiling*(stage+vintage*(presence.tick(stage)-stage));
        });
    }
    float postAmbience(float y,float verb,float after) noexcept {
        return y+verb*postRoom.tick(1.6f*y*after);
    }
    float finish(float y,float cab,float ir,float mix,float irGain,float large) noexcept {
        float c=cabRim.tick(cabChime.tick(cabDip.tick(cabBody.tick(cabHP.high(y)))));
        for(auto& section:cabRollOff)c=section.tick(c);
        float alt=largeMid.tick(largeCut.tick(largeBody.tick(largeHP.high(y))));
        alt=largeLP2.tick(largeLP.tick(alt-.32f*largeShelf.high(alt)));
        c+=large*(alt-c);
        if(mix>0.f) c+=mix*(ir*irGain-c);
        return y+cab*(c-y);
    }
};

class AmpEngine {
    std::array<AmpChannel,2> channel;
    Smoother input,gain,bass,treble,master,reverb,output,cab,tightMode,position,irGain;
    Smoother vintage,ceiling,largeCab;
    // Interpolate small-signal gain at measured knob positions. Smooth
    // targets at audio rate so voice changes never retune filter state.
    static float drive(Controls c) noexcept {
        float v=std::clamp(c.gain,0.f,10.f);
        if(c.voice==1) return v<=4 ? v*.46f : v<=7 ? 1.84f+(v-4)*1.12f : 5.2f+(v-7)*6.8f;
        if(c.voice==2) return .32f*v*v;
        if(v<=3) return .45f*v;
        if(v<=4) return 1.35f+(v-3)*.78f;
        if(v<=5) return 2.13f+(v-4)*8.47f;
        if(v<=6.5f) return 10.6f+(v-5)*6.4f;
        return 20.2f+(v-6.5f)*6.f;
    }
    static float headroom(Controls c) noexcept {
        if(c.voice==1) return .31f;
        if(c.voice==2) return .163f;
        return .177f+.015f*std::clamp(5.f-c.gain,0.f,1.f);
    }
    static float power(float x) noexcept {
        x=std::clamp(x,0.f,10.f)*.1f;
        return .38f+2.35f*x*x;
    }
    static float tone(float x) noexcept { return dbGain((std::clamp(x,0.f,10.f)-5.f)*1.6f); }
    static float bassGain(Controls c) noexcept {
        if(c.voice) return tone(c.bass);
        return tone(c.bass+1.5f+std::clamp(5.f-c.gain,0.f,1.f)*(.75f*(c.bass-3.5f)-.6f));
    }
    static float trebleGain(Controls c) noexcept {
        if(c.voice) return tone(c.treble);
        const float clean=std::clamp(5.f-c.gain,0.f,1.f);
        return tone(c.treble-.5f+clean*(.48f*(c.treble-6.f)-.26f));
    }
    static float wet(float x) noexcept { return .105f*std::clamp(x,0.f,10.f); }
public:
    static constexpr int latencySamples=Oversampler::latency;
    void prepare(double sr,Controls c={}) {
        for(int i=0;i<2;++i)channel[static_cast<std::size_t>(i)].prepare(sr,i);
        largeCab.reset(c.twelve?1.f:0.f,sr);
        vintage.reset(c.voice?1.f:0.f,sr);ceiling.reset(headroom(c),sr);
        input.reset(dbGain(c.input),sr); gain.reset(drive(c),sr);
        bass.reset(bassGain(c),sr);treble.reset(trebleGain(c),sr);master.reset(power(c.master),sr);
        position.reset(c.reverbAfter?1.f:0.f,sr);
        irGain.reset(dbGain(std::clamp(c.irLevel,-18.f,6.f)),sr);
        reverb.reset(wet(c.reverb),sr);output.reset(dbGain(c.output),sr);cab.reset(c.cabinet?1.f:0.f,sr);tightMode.reset(c.tight?1.f:0.f,sr);
    }
    void setControls(Controls c) noexcept {
        largeCab.target=c.twelve?1.f:0.f;
        vintage.target=c.voice?1.f:0.f;ceiling.target=headroom(c);
        input.target=dbGain(c.input);gain.target=drive(c);bass.target=bassGain(c);treble.target=trebleGain(c);
        position.target=c.reverbAfter?1.f:0.f;
        irGain.target=dbGain(std::clamp(c.irLevel,-18.f,6.f));
        master.target=power(c.master);reverb.target=wet(c.reverb);output.target=dbGain(c.output);cab.target=c.cabinet?1.f:0.f;tightMode.target=c.tight?1.f:0.f;
    }
    // Process mono, stereo or mono -> stereo without allocation, locking or file access.
    template<class Cabinet>
    void processWithCabinet(float* const* outputs,int outChannels,int inChannels,int n,Cabinet&& cabinet) noexcept {
        constexpr int capacity=256;
        float after[capacity],amount[capacity];
        float dry[2][capacity],wetL[capacity],wetR[capacity],mix[capacity];
        float* wetChannels[]={wetL,wetR};
        for(int offset=0;offset<n;offset+=capacity) {
            const int size=std::min(capacity,n-offset);
            for(int i=0;i<size;++i) {
                const float in=input.tick(),g=gain.tick(),b=bass.tick(),t=treble.tick(),
                            m=master.tick(),tight=tightMode.tick(),v=vintage.tick(),limit=ceiling.tick();
                amount[i]=reverb.tick();after[i]=position.tick();
                for(int ch=0;ch<outChannels;++ch) {
                    const float x=std::clamp(finite(outputs[ch%inChannels][offset+i])*in,-16.f,16.f);
                    auto& stage=channel[static_cast<size_t>(ch)];
                    wetChannels[ch][i]=dry[ch][i]=stage.tick(x,g,b,t,m,tight,v,limit,amount[i],after[i]);
                }
            }
            cabinet(wetChannels,outChannels,size,mix);
            for(int i=0;i<size;++i) {
                const float o=output.tick(),c=cab.tick(),irTrim=irGain.tick(),large=largeCab.tick();
                for(int ch=0;ch<outChannels;++ch) {
                    auto& stage=channel[static_cast<size_t>(ch)];
                    const float filtered=stage.finish(dry[ch][i],c,wetChannels[ch][i],mix[i],irTrim,large);
                    outputs[ch][offset+i]=stage.postAmbience(filtered,amount[i],after[i])*o;
                }
            }
        }
    }
    void process(float* const* outputs,int outChannels,int inChannels,int n) noexcept {
        processWithCabinet(outputs,outChannels,inChannels,n,
            [](float**,int,int size,float* mix){std::fill_n(mix,size,0.f);});
    }
};
} // namespace yodo
