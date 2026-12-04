#include "../DaylightMath.h"
#include "../ShaderIdentity.h"
#include <cassert>
int main(){
    using namespace DaylightMath;
    const unsigned withMetadata[]{0xfffe0300,0x0002fffe,0x42415443,123,0x02000001,0x800f0000,0xffff};
    const unsigned withoutMetadata[]{0xfffe0300,0x02000001,0x800f0000,0xffff};
    const unsigned different[]{0xfffe0300,0x02000001,0x800f0001,0xffff};
    assert(ShaderIdentity::InstructionHash(withMetadata,7)==ShaderIdentity::InstructionHash(withoutMetadata,4));
    assert(ShaderIdentity::InstructionHash(different,4)!=ShaderIdentity::InstructionHash(withoutMetadata,4));
    assert(PresetHour(0)==0&&PresetHour(1)==6.5f&&PresetHour(2)==9.f&&PresetHour(3)==15.f&&PresetHour(4)==18.5f);
    assert(CyclePreset(12,true)==15&&CyclePreset(12,false)==9);
    assert(CyclePreset(18.5f,true)==0&&CyclePreset(0,false)==18.5f);
    for(unsigned i=0;i<5;++i){
        assert(CyclePreset(PresetHour(i),true)==PresetHour((i+1)%5));
        assert(CyclePreset(PresetHour(i),false)==PresetHour((i+4)%5));
    }
    assert(Factor(0)==0&&Factor(5)==0&&Factor(12)==1&&Factor(17)==1&&Factor(20)==0);
    assert(Factor(6.5f)==.5f&&Factor(18.5f)==.5f);
    assert(Mix(.2f,1.f,0.f)==.2f&&Mix(.2f,1.f,1.f)==1.f);
    assert(Approach(0,1,1,.25f)==.25f&&Approach(1,0,1,.25f)==.75f);
    for(unsigned i=0;i<5;++i){
        const auto w=ProfileWeights(PresetHour(i));
        for(unsigned j=0;j<5;++j)assert(w[j]==(i==j?1.f:0.f));
    }
    assert(ProfileWeights(24)==ProfileWeights(0));
    assert(ProfileWeights(12)[2]==.5f&&ProfileWeights(12)[3]==.5f);
    for(float h=0;h<24;h+=.125f){
        float sum=0;
        for(float w:ProfileWeights(h)){assert(w>=0&&w<=1);sum+=w;}
        assert(std::abs(sum-1.f)<.00001f);
    }
    Transition tr;
    tr.Update(ProfileWeights(9),2.f,.5f);
    assert(tr.current[0]==.75f&&tr.current[2]==.25f);
    const auto mid=tr.current;
    tr.Update(ProfileWeights(18.5f),2.f,0.f);
    assert(tr.current==mid);
    tr.Update(ProfileWeights(18.5f),2.f,1.f);
    assert(tr.current[0]==.375f&&tr.current[2]==.125f&&tr.current[4]==.5f);
    tr.Update(ProfileWeights(18.5f),2.f,1.f);
    assert(tr.current==ProfileWeights(18.5f));
    tr.Update(ProfileWeights(0),0.f,0.f);
    assert(tr.current==ProfileWeights(0));
    float paint[]{.2f,.4f,.1f,.75f};
    ScaleVehicleRGB(paint,1.5f,.5f);
    assert(std::abs(paint[0]-.25f)<.00001f);
    assert(paint[1]==2.f*paint[0]&&paint[2]==.5f*paint[0]&&paint[3]==.75f);
    float black[]{0.f,0.f,0.f,1.f};
    ScaleVehicleRGB(black,2.f,1.f);
    assert(black[0]==0.f&&black[1]==0.f&&black[2]==0.f&&black[3]==1.f);
    float native[]{.12f,.31f,.8f,.9f};
    ScaleVehicleRGB(native,2.f,0.f);
    assert(native[0]==.12f&&native[1]==.31f&&native[2]==.8f&&native[3]==.9f);
    float reflectionMin[]{.8f,.4f,.2f,.7f},reflectionRange[]{.8f,.4f,.2f,.7f};
    ScaleVehicleRGB(reflectionMin,.10f,1.f);ScaleVehicleRGB(reflectionRange,.32f,1.f);
    assert(std::abs(reflectionMin[0]-.08f)<.00001f&&std::abs(reflectionRange[0]-.256f)<.00001f);
    assert(reflectionMin[3]==.7f&&reflectionRange[3]==.7f);
    float twilight[]{.8f,.4f,.2f,.7f};ScaleVehicleRGB(twilight,.10f,.5f);
    assert(std::abs(twilight[0]-.44f)<.00001f&&twilight[3]==.7f);
    float dayPaint[]{.12f,.24f,.06f,.75f};
    DayVehicleRGB(dayPaint,1.5f,.5f,1.f);
    assert(dayPaint[0]>.18f&&std::abs(dayPaint[1]/dayPaint[0]-2.f)<.00001f);
    assert(std::abs(dayPaint[2]/dayPaint[0]-.5f)<.00001f&&dayPaint[3]==.75f);
    DayVehicleRGB(black,2.f,1.f,1.f);assert(black[0]==0&&black[1]==0&&black[2]==0);
    DayVehicleRGB(native,2.f,1.f,0.f);assert(native[0]==.12f&&native[1]==.31f&&native[2]==.8f&&native[3]==.9f);
    float ambient[]{.04f,.05f,.06f,.7f};GameplayAmbient(ambient,.48f,1.f);
    assert(std::abs(ambient[2]-.48f)<.00001f&&std::abs(ambient[2]-ambient[0]-.02f)<.00001f&&ambient[3]==.7f);
    float fading[]{.04f,.05f,.06f,.7f};GameplayAmbient(fading,.48f,.5f);assert(std::abs(fading[2]-.27f)<.00001f);
    float bright[]{.5f,.6f,.7f,.8f};GameplayAmbient(bright,.48f,1.f);assert(bright[0]==.5f&&bright[2]==.7f);
    GameplayAmbient(native,.48f,0.f);assert(native[0]==.12f&&native[1]==.31f&&native[2]==.8f&&native[3]==.9f);
    assert(WorldDelta(60,120)==60u&&WorldDelta(120,120)==0u&&WorldDelta(1000,1)==0u);
    assert(WorldDelta(0xfffffffeu,1u)==3u);
    Clock clock;
    assert(clock.Update(23.5f,0,true,30.f,0u));
    for(unsigned i=0;i<60;++i)assert(!clock.Update(23.5f,0,true,30.f,60u));
    assert(std::abs(clock.hour)<.00001);
    for(unsigned i=0;i<120;++i)clock.Update(23.5f,0,true,30.f,60u);
    assert(std::abs(clock.hour-1.)<.00001);
    clock.Update(23.5f,0,false,30.f,60u);assert(std::abs(clock.hour-1.)<.00001);
    for(unsigned i=0;i<10000;++i)clock.Update(23.5f,0,true,30.f,0u);
    assert(std::abs(clock.hour-1.)<.00001);
    assert(clock.Update(23.5f,1,true,30.f,60u)&&clock.hour==23.5);
    assert(clock.Update(9.f,1,true,30.f,60u)&&clock.hour==9.);
    Clock slower,faster;
    slower.Update(12.f,0,true,30.f,0u);faster.Update(12.f,0,true,30.f,0u);
    for(unsigned i=0;i<600;++i)slower.Update(12.f,0,true,30.f,6u);
    for(unsigned i=0;i<60;++i)faster.Update(12.f,0,true,30.f,60u);
    assert(std::abs(slower.hour-faster.hour)<1e-8);
    const double held=faster.hour;faster.Update(12.f,0,true,0.f,60u);assert(faster.hour==held);
    Transition running;
    running.Follow(ProfileWeights(9),2.f,.5f,true);
    for(unsigned i=0;i<3;++i)running.Follow(ProfileWeights(9.01f+i*.01f),2.f,.5f,false);
    const auto tracked=ProfileWeights(9.03f);
    for(unsigned i=0;i<5;++i)assert(std::abs(running.current[i]-tracked[i])<.00001f);
}
