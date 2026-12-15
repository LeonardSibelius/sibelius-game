#pragma once
// Stereo frame clock for the club. One writer (the mixer) and one reader (the HUD).
// No UE objects, file reads, allocations or locks in the render loop.
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

struct FEclipseMix
{
    static constexpr int Rate=48000, Bar=Rate*2, Loop=32*Bar, Count=6;
    using Sample=int16_t;
    std::array<std::vector<Sample>,Count> Masters;
    std::atomic<int> Request{-1}, Live{0}, Blend{-1}, Pending{-1};
    std::atomic<int64_t> Frames{0}, Start{0};
    std::atomic<float> Progress{0};

    void Render(Sample* Output,int NumFrames)
    {
        // Requests arriving during a blend stay queued until the next free bar.
        const int Message=Request.exchange(-1);
        if(Message>=0 && Message<Count)
        {
            Queued=Message;
            Pending.store(Message);
        }
        for(int I=0;I<NumFrames;++I)
        {
            if(Total%Bar==0)
            {
                if(To>=0 && Incoming>=Fade)
                {
                    From=To;
                    To=-1;
                    Offset=Incoming;
                    Start.store(Total-Offset);
                    Live.store(From);
                    Blend.store(-1);
                }
                if(To<0 && (Queued>=0 || Offset>=Loop-4*Bar))
                {
                    // Automatic transitions span four bars. A request takes two.
                    To=Queued>=0?Queued:(From+1)%Count;
                    Fade=Queued>=0?2*Bar:4*Bar;
                    Queued=-1;
                    Pending.store(-1);
                    Incoming=0;
                    Blend.store(To);
                }
            }
            if(Output)
            {
                if(To<0)
                {
                    Output[2*I]=Masters[From][Offset*2];
                    Output[2*I+1]=Masters[From][Offset*2+1];
                }
                else
                {
                    const float X=float(Incoming)/Fade;
                    const float A=std::cos(X*1.57079633f), B=std::sin(X*1.57079633f);
                    for(int C=0;C<2;++C)
                    {
                        const float V=A*Masters[From][Offset*2+C]+B*Masters[To][Incoming*2+C];
                        Output[2*I+C]=Sample(std::clamp(V,-32760.f,32760.f));
                    }
                }
            }
            if(To>=0) ++Incoming;
            ++Offset;
            ++Total;
        }
        Progress.store(To<0?0.f:float(Incoming)/Fade);
        Frames.store(Total);
    }
private:
    int From=0, To=-1, Offset=0, Incoming=0, Fade=0, Queued=-1;
    int64_t Total=0;
};
