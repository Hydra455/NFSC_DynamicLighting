#pragma once
#include <windows.h>
#include <d3d9.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cstdio>
#include <utility>
#include <string>
#include <vector>
#include <unordered_map>
#include "DaylightMath.h"
#include "ShaderIdentity.h"
#include "SkyShader.h"
#include "SkyCompiler.h"
#include "SolarLighting.h"
#include "HeadlightShader.h"
#include "NativeFlares.h"
#include "BuildingShader.h"
#include "BuildingLighting.h"
#include "BakedLighting.h"
#include "NativeSunShadows.h"
#include "NativeProjectedHeadlights.h"
#include "NativeTimeOption.h"
#include "NativeWorldClock.h"
#include "NativeGameFlow.h"
#include "W2CLoadingGuard.h"
#include "NativeStreetLighting.h"
#include "EnvironmentShadows.h"
#include "W2CLightTextures.h"
#include "W2CVehicleFill.h"

namespace CarbonLighting {
enum class Category { World, Car, Sky, Visual };
enum class Field { PowerBrightness, Fog, DiffuseMin, DiffuseRange, EnvMin, EnvRange, Bloom, MiddleGray, BrightPass, SpecMin, SpecRange, SpecPower, RoadReflection, HarmonicAmbient };
struct Binding { UINT reg; Field field; Category category; };
using Layout=std::vector<Binding>;
inline std::wstring iniPath;
inline std::wstring statusPath;
inline bool diagnostic=false,installed=false;
inline bool w2cProfile=false,w2cLightingReady=false,w2cShadowReady=false;
inline bool w2cInstallNative=true,w2cNativeInstalled=false,w2cPassthrough=false;
inline float w2cFixtureDay=0.f;
inline float w2cVehicleFill=1.f;
inline unsigned w2cVehicleFillDraws=0;
inline unsigned w2cBypassedDraws=0,w2cReadyTransitions=0;
inline unsigned creates=0,devices=0,ticks=0,drawCalls=0,matchedDraws=0,updatedRegisters=0,foundResources=0;
inline float reportedHour=0.f,reportedWeight=0.f;
inline size_t resourceLayouts=0;
inline unsigned skyDraws=0,skyCreated=0;
inline unsigned highSkyMatches=0,lowSkyMatches=0,skyCreateAttempts=0,skyMatrixFailures=0;
inline HRESULT skyCreateResult=0,lowVertexResult=0,lowPixelResult=0;
inline HRESULT skyAssembleResult=0,skyCompileResult=0;
inline std::string skyCompilerMessage;
inline unsigned solarWorldDraws=0,solarVehicleDraws=0,solarCreated=0,solarRejected=0,solarViewMisses=0;
inline HRESULT solarResult=0;
inline unsigned headlightShaderDraws=0,headlightShadersCreated=0,headlightShadersRejected=0;
inline unsigned bakedDraws=0,bakedRejected=0;
inline unsigned w2cWorldOverlayDraws=0;
inline unsigned roadMaterialDraws=0,skylineDraws=0,waterDraws=0;
inline HRESULT headlightShaderResult=0;
inline void WriteStatus(){
    if(!diagnostic||statusPath.empty())return;
    FILE* file=nullptr;
    if(_wfopen_s(&file,statusPath.c_str(),L"w")||!file)return;
    fprintf(file,"NFSC Dynamic Lighting v0.42 W2C Tunnel Flares\nImport installed: %d\nD3D factories: %u\nDevices: %u\nTicks: %u\nResources: %u\nShader layouts: %zu\nDraw calls: %u\nMatched draws: %u\nUpdated registers: %u\nSelected hour: %.2f\nDaylight weight: %.3f\nDay sky shader: %u\nDay sky draws: %u\nHigh sky matches: %u\nLow sky matches: %u\nSky create attempts: %u\nHigh pixel result: %08lX\nLow vertex result: %08lX\nLow pixel result: %08lX\nSky matrix failures: %u\nAssembled sky result: %08lX\nCompiled fallback result: %08lX\nCompiler message: %s\n",int(installed),creates,devices,ticks,foundResources,resourceLayouts,drawCalls,matchedDraws,updatedRegisters,reportedHour,reportedWeight,skyCreated,skyDraws,highSkyMatches,lowSkyMatches,skyCreateAttempts,static_cast<unsigned long>(skyCreateResult),static_cast<unsigned long>(lowVertexResult),static_cast<unsigned long>(lowPixelResult),skyMatrixFailures,static_cast<unsigned long>(skyAssembleResult),static_cast<unsigned long>(skyCompileResult),skyCompilerMessage.c_str());
    fprintf(file,"Map profile: %s\n",EnvironmentShadows::trackPath.find(L"W2CWorldShadowMesh.bin")!=std::wstring::npos?"W2C":"Stock Palmont");
    fprintf(file,"Native game state: %u\nW2C lighting ready: %d\nW2C shadows ready: %d\nW2C loading draws bypassed: %u\nW2C gameplay activations: %u\n",NativeGameFlow::CurrentState(),int(w2cLightingReady),int(w2cShadowReady),w2cBypassedDraws,w2cReadyTransitions);
    fprintf(file,"W2C native hooks requested: %d\nW2C native hooks attempted: %d\nW2C diagnostic passthrough: %d\n",int(w2cInstallNative),int(w2cNativeInstalled),int(w2cPassthrough));
    fprintf(file,"Solar world draws: %u\nSolar vehicle draws: %u\nSolar shaders created: %u\nSolar shaders rejected: %u\nSolar view misses: %u\nSolar shader result: %08lX\n",solarWorldDraws,solarVehicleDraws,solarCreated,solarRejected,solarViewMisses,static_cast<unsigned long>(solarResult));
    fprintf(file,"Native flare sites: %u\nHeadlight flare calls: %u\nWorld flare calls: %u\nHeadlight intensity: %.3f\nWorld flare intensity: %.3f\nHeadlight shader draws: %u\nHeadlight shaders created: %u\nHeadlight shaders rejected: %u\nHeadlight shader result: %08lX\n",
        NativeFlares::installed,NativeFlares::headCalls,NativeFlares::worldCalls,NativeFlares::headWeight.load(),NativeFlares::worldWeight.load(),headlightShaderDraws,headlightShadersCreated,headlightShadersRejected,static_cast<unsigned long>(headlightShaderResult));
    for(unsigned i=0;i<32;++i)if(NativeFlares::types[i])fprintf(file,"World flare type %u: %u (marker %08X)\n",i,NativeFlares::types[i],NativeFlares::typeHashes[i]);
    fprintf(file,"Native headlight switch: %d\nNative headlight override: %d\n",int(NativeFlares::nativeHeadlightsOff!=nullptr),int(NativeFlares::ownsHeadlightsOff));
    fprintf(file,"W2C lamp texture matches: %u\nW2C atlas matches: %u\nW2C projection texture matches: %u\nW2C lamp masked bindings: %u\nW2C atlas masked bindings: %u\nW2C projection masked bindings: %u\nW2C texture failures: %u\n",W2CLightTextures::matched[1],W2CLightTextures::matched[2],W2CLightTextures::matched[3],W2CLightTextures::draws[1],W2CLightTextures::draws[2],W2CLightTextures::draws[3],W2CLightTextures::failures);
    fprintf(file,"W2C ARGB projector matches: %u\nW2C DXT1 projector matches: %u\nW2C vehicle harmonic replacements: %u\n",W2CLightTextures::projectionArgb,W2CLightTextures::projectionDxt1,w2cVehicleFillDraws);
    fprintf(file,"W2C fixture flare texture matches: %u\nW2C fixture flare masked bindings: %u\n",W2CLightTextures::matched[4],W2CLightTextures::draws[4]);
    fprintf(file,"Day static query calls: %u\nDay dynamic query calls: %u\n",NativeStreetLighting::staticCalls.load(),NativeStreetLighting::dynamicCalls.load());
    for(unsigned i=0;i<256;++i){auto s=NativeStreetLighting::staticTypes[i].load(),d=NativeStreetLighting::dynamicTypes[i].load();if(s||d)fprintf(file,"Light type %u: static %u dynamic %u\n",i,s,d);}
    fprintf(file,"Rear lighting installed: %d\nRear observations: %u\nRear contributions: %u\n",int(NativeRearLighting::installed),NativeRearLighting::captured,NativeRearLighting::added);
    fprintf(file,"Building texture matches: %u\nBuilding light draws: %u\nBuilding shader rejects: %u\n",BuildingLighting::matches,BuildingLighting::draws,BuildingLighting::rejected);
    fprintf(file,"Baked world draws: %u\nBaked world shader rejects: %u\n",bakedDraws,bakedRejected);
    fprintf(file,"Road material draws: %u\nSkyline material draws: %u\n",roadMaterialDraws,skylineDraws);
    fprintf(file,"Water material draws: %u\n",waterDraws);
    fprintf(file,"Native time option sites: %u\nNative time option rows: %u\nNative time option changes: %u\n",NativeTimeOption::installed,NativeTimeOption::rows,NativeTimeOption::changes);
    fprintf(file,"Native world clock: %d\nNative static light query: %d\nStatic lights suppressed: %u\nStatic lights faded: %u\n",int(NativeWorldClock::installed),int(NativeStreetLighting::installed),NativeStreetLighting::suppressed.load(),NativeStreetLighting::scaled.load());
    fprintf(file,"Gameplay state verified: %d\nGameplay car fill active: %d\n",int(NativeGameFlow::state!=nullptr),int(NativeGameFlow::Gameplay()));
    fprintf(file,"Environmental shadow commands: %u\nEnvironmental shadow maps: %u\nEnvironmental shadow receiver draws: %u\nEnvironmental shadow rejects: %u\n",EnvironmentShadows::recorded,EnvironmentShadows::maps,EnvironmentShadows::receivers,EnvironmentShadows::rejected);
    fprintf(file,"Track caster triangles: %u\nTrack caster cells: %u\nSelected cells: %u\nSelected triangles: %u\nInline shadow receivers: %u\n",EnvironmentShadows::recorded,EnvironmentShadows::cached,EnvironmentShadows::selected,EnvironmentShadows::mapTriangles,EnvironmentShadows::inlineReceivers);
    fprintf(file,"Shadow prepass receivers: %u\nShadow target rejects: %u\nShadow map failures: %u\n",EnvironmentShadows::depthPrepassReceivers,EnvironmentShadows::targetRejects,EnvironmentShadows::mapFailures);
    fprintf(file,"Inline shadow pixels created: %u\nInline shadow pixels rejected: %u\nInline shadow vertex rejects: %u\nInline shadow state rejects: %u\nInline shadow draw rejects: %u\nInline shadow pixel HRESULT: %08lX\nShadow map view rejects: %u\nShadow map empty: %u\nShadow map device rejects: %u\n",EnvironmentShadows::inlinePixelCreated,EnvironmentShadows::inlinePixelRejected,EnvironmentShadows::inlineVertexRejected,EnvironmentShadows::inlineStateRejected,EnvironmentShadows::inlineDrawRejected,static_cast<unsigned long>(EnvironmentShadows::inlinePixelResult),EnvironmentShadows::mapViewRejected,EnvironmentShadows::mapEmpty,EnvironmentShadows::mapDeviceRejected);
    fprintf(file,"Primary shadow camera verified: %d\nPrimary shadow camera samples: %u\nNative camera maps: %u\nMatrix camera maps: %u\nNative eye: %.2f %.2f %.2f\nMatrix eye: %.2f %.2f %.2f\nShadow map eye: %.2f %.2f %.2f\n",int(NativeFlares::primaryViewVerified),NativeFlares::primaryEyeSamples,EnvironmentShadows::nativeCameraMaps,EnvironmentShadows::matrixCameraMaps,NativeFlares::primaryViewEye[0],NativeFlares::primaryViewEye[1],NativeFlares::primaryViewEye[2],EnvironmentShadows::lastMatrixEye[0],EnvironmentShadows::lastMatrixEye[1],EnvironmentShadows::lastMatrixEye[2],EnvironmentShadows::lastMapEye[0],EnvironmentShadows::lastMapEye[1],EnvironmentShadows::lastMapEye[2]);
    fprintf(file,"Inline shadow assembler: %s\n",EnvironmentShadows::inlinePixelCompilerMessage.c_str());
    fprintf(file,"Vehicle shadow receivers: %u\nVehicle shadow view samples: %u\nVehicle shadow view rejects: %u\n",EnvironmentShadows::vehicleReceivers,EnvironmentShadows::vehicleViewSamples,EnvironmentShadows::vehicleViewRejected);
    fprintf(file,"W2C matrix vehicle camera samples: %u\nW2C world overlay draws: %u\n",EnvironmentShadows::matrixVehicleViews,w2cWorldOverlayDraws);
    fprintf(file,"Moving caster captures: %u\nMoving caster replays: %u\nMoving caster rejects: %u\nMoving caster triangles: %u\n",EnvironmentShadows::movingCaptured,EnvironmentShadows::movingReplayed,EnvironmentShadows::movingRejected,EnvironmentShadows::movingTriangles);
    fprintf(file,"Scenery shadow state verified: %d\nScenery override rows matched: %u\nScenery shadows disabled: %u\nScenery state changes: %u\n",int(NativeSceneryShadows::verified),NativeSceneryShadows::matched,NativeSceneryShadows::hidden,NativeSceneryShadows::changes);
    fprintf(file,"Debris shadow list verified: %d\nDebris actors observed: %u\nDebris owners matched: %u\nDebris shadow triangles: %u\n",int(NativeDebrisShadows::verified),NativeDebrisShadows::observed,NativeDebrisShadows::matched,NativeDebrisShadows::triangles);
    fprintf(file,"Native sun shadow installed: %d\nNative shadow calls: %u\nSun-aligned shadow calls: %u\n",int(NativeSunShadows::installed),NativeSunShadows::calls.load(),NativeSunShadows::adjusted.load());
    fprintf(file,"Native dynamic headlight query: %d\nDynamic headlights suppressed: %u\nDynamic headlights faded: %u\n",int(NativeStreetLighting::dynamicInstalled),NativeStreetLighting::headSuppressed.load(),NativeStreetLighting::headScaled.load());
    fprintf(file,"Native world headlight projection: %d\nWorld projection selections suppressed: %u\n",int(NativeProjectedHeadlights::installed),NativeProjectedHeadlights::suppressed);
    fclose(file);
}
struct Profile {
    float worldPower,worldBrightness,skyBrightness;
    float fog[3],sky[3],carMin[3],carRange[3];
    float vehicleLight,vehicleReflection;
    float bloom,middleGray,brightPass;
    float vehicleAmbient=1.f,vehicleDiffuse=1.f,vehicleSpecular=.75f,vehicleSpecPower=1.2f;
    float vehicleReflectionMin=.15f;
};
inline constexpr Profile defaults[]{
    {.82f,1.10f,1.25f,{.59f,.42f,.38f},{.88f,.58f,.45f},{.19f,.17f,.20f},{.57f,.44f,.34f},1.10f,.40f,.80f,1.f,1.f,1.40f,1.24f,.65f,.85f,.15f},
    {.62f,1.42f,1.65f,{.56f,.71f,.86f},{.45f,.68f,.95f},{.32f,.35f,.40f},{.70f,.68f,.61f},1.25f,.32f,.70f,1.f,1.f,1.62f,1.32f,.57f,.75f,.10f},
    {.69f,1.48f,1.72f,{.63f,.73f,.83f},{.43f,.64f,.89f},{.33f,.34f,.37f},{.77f,.72f,.60f},1.30f,.35f,.65f,1.f,1.f,1.65f,1.35f,.60f,.77f,.11f},
    {.85f,1.12f,1.30f,{.62f,.39f,.35f},{.92f,.51f,.42f},{.21f,.17f,.21f},{.64f,.43f,.30f},1.10f,.42f,.85f,1.f,1.f,1.38f,1.24f,.65f,.85f,.16f}
};
struct Settings {
    bool testHotkeys=true;
    bool enabled=true;
    bool visual=true,reflections=true,vehicleLighting=true;
    float hour=12.f,seconds=1.f;
    bool automaticClock=true;
    float gameTimeMultiplier=30.f;
    Profile profiles[4]{defaults[0],defaults[1],defaults[2],defaults[3]};
    bool daySky=true;
    bool solar=true,solarCars=true;
    bool sunShadows=true;
    float sunShadowStrength=1.f;
    EnvironmentShadows::Options environment;
    bool vehicleSpecular=true;
    float vehicleAmbientLift=.55f,vehicleDiffuseLift=.25f;
    float gameAmbientFloor=.48f,gameDiffuseBoost=1.20f;
    float solarGain[4]{.48f,.65f,.72f,.52f};
    float solarShade[4]{.88f,.84f,.82f,.86f};
    float carSolarScale=.40f;
    bool clockHeadlights=true,clockStreetlights=true;
    bool clockStaticLights=true;
    bool buildingLights=true;
    float buildingDay[4]{.35f,.2f,.65f,0.f},buildingNight[4]{1.12f,1.18f,1.f,1.f};
    bool roadLighting=true;
    float roadDay[3]{1.30f,1.20f,1.03f},roadReflection=.12f,roadBrightness=.75f;
    bool skylineLighting=true;
    float skylineScale=.46f,skylineFill=.16f;
    bool waterLighting=true;
    float waterScale=.70f,waterFill[3]{.075f,.19f,.24f};
    bool bakedLighting=true;
    float bakedDayRemoval=1.f,bakedNeutral=1.f;
    float dayHeadlights=0.f,dayStreetlights=0.f;
    uint32_t worldFlareMask=LampClock::DefaultWorldMask;
    float sunRadius=.85f,haloRadius=12.f,halo=.22f,cloudDetail=.20f;
    float cloudScale=.8f,cloudThreshold=.48f,cloudContrast=3.f,cloudStrength=.45f;
    struct Sky {float zenith[3],azimuth,elevation,sun[3],strength;};
    Sky skies[4]{
        {{.23f,.30f,.56f},85.f,7.f,{1.f,.64f,.35f},1.15f},
        {{.20f,.43f,.78f},115.f,35.f,{1.f,.92f,.75f},1.35f},
        {{.18f,.39f,.73f},245.f,44.f,{1.f,.94f,.82f},1.35f},
        {{.27f,.25f,.46f},275.f,6.f,{1.f,.51f,.28f},1.15f}
    };
};
inline Settings settings;
inline float liveHour=12.f;
inline unsigned hourRevision=0;
inline float Read(const wchar_t* section,const wchar_t* key,float fallback,float lo,float hi){
    wchar_t buffer[48]{},def[48]{};
    swprintf_s(def,L"%.6f",static_cast<double>(fallback));
    GetPrivateProfileStringW(section,key,def,buffer,48,iniPath.c_str());
    wchar_t* end=nullptr;float v=wcstof(buffer,&end);
    return end!=buffer&&!*end&&std::isfinite(v)?std::clamp(v,lo,hi):fallback;
}
inline void Reload(){
    NativeStreetLighting::observeQueries.store(w2cProfile&&diagnostic,std::memory_order_relaxed);
    w2cFixtureDay=Read(L"W2C",L"DayFixtureIntensity",0.f,0.f,1.f);
    w2cVehicleFill=Read(L"W2C",L"DayVehicleLocalLightRemoval",1.f,0.f,1.f);
    NativeRearLighting::enabled=GetPrivateProfileIntW(L"RearLights",L"Enabled",1,iniPath.c_str())!=0;
    NativeRearLighting::brakeGain=Read(L"RearLights",L"BrakeIntensity",.65f,0.f,1.f);
    NativeRearLighting::reverseGain=Read(L"RearLights",L"ReverseIntensity",.85f,0.f,1.f);
    NativeRearLighting::brakeRadius=Read(L"RearLights",L"BrakeRadius",5.f,1.f,10.f);
    NativeRearLighting::reverseRadius=Read(L"RearLights",L"ReverseRadius",7.f,1.f,12.f);
    settings.testHotkeys=GetPrivateProfileIntW(L"Timecycle",L"TestHotkeys",1,iniPath.c_str())!=0;
    settings.enabled=GetPrivateProfileIntW(L"Timecycle",L"Enabled",1,iniPath.c_str())!=0;
    settings.hour=Read(L"Timecycle",L"Hour",12.f,0.f,24.f);
    settings.automaticClock=GetPrivateProfileIntW(L"Timecycle",L"AutomaticClock",1,iniPath.c_str())!=0;
    settings.gameTimeMultiplier=Read(L"Timecycle",L"GameTimeMultiplier",30.f,0.f,240.f);
    settings.seconds=Read(L"Timecycle",L"FadeSeconds",1.f,0.f,10.f);
    settings.visual=GetPrivateProfileIntW(L"Timecycle",L"VisualLook",1,iniPath.c_str())!=0;
    settings.reflections=GetPrivateProfileIntW(L"Timecycle",L"VehicleReflections",1,iniPath.c_str())!=0;
    settings.vehicleLighting=GetPrivateProfileIntW(L"Timecycle",L"VehicleLighting",1,iniPath.c_str())!=0;
    settings.vehicleSpecular=GetPrivateProfileIntW(L"Timecycle",L"VehicleSpecular",1,iniPath.c_str())!=0;
    settings.vehicleAmbientLift=Read(L"VehicleMaterials",L"DayAmbientLift",.55f,0.f,1.f);
    settings.vehicleDiffuseLift=Read(L"VehicleMaterials",L"DayDiffuseLift",.25f,0.f,1.f);
    settings.gameAmbientFloor=Read(L"VehicleMaterials",L"GameplayAmbientFloor",.48f,0.f,1.f);
    settings.gameDiffuseBoost=Read(L"VehicleMaterials",L"GameplayDiffuseBoost",1.20f,1.f,2.f);
    settings.sunShadows=GetPrivateProfileIntW(L"SunShadows",L"Enabled",1,iniPath.c_str())!=0;
    settings.sunShadowStrength=Read(L"SunShadows",L"Strength",1.f,0.f,1.f);
    settings.environment.enabled=GetPrivateProfileIntW(L"EnvironmentShadows",L"Enabled",1,iniPath.c_str())!=0;
    settings.environment.strength=Read(L"EnvironmentShadows",L"Strength",.42f,0.f,1.f);
    settings.environment.extent=Read(L"EnvironmentShadows",L"Range",100.f,40.f,220.f);
    const unsigned size=GetPrivateProfileIntW(L"EnvironmentShadows",L"Resolution",1536,iniPath.c_str());
    settings.environment.size=size>=2048?2048:size>=1536?1536:size>=1024?1024:512;
    settings.environment.draws=std::clamp(GetPrivateProfileIntW(L"EnvironmentShadows",L"DrawBudget",96,iniPath.c_str()),16u,256u);
    settings.environment.triangles=std::clamp(GetPrivateProfileIntW(L"EnvironmentShadows",L"TriangleBudget",60000,iniPath.c_str()),10000u,200000u);
    settings.environment.bias=Read(L"EnvironmentShadows",L"DepthBias",.0008f,.0002f,.01f);
    settings.environment.foliage=GetPrivateProfileIntW(L"EnvironmentShadows",L"Foliage",1,iniPath.c_str())!=0;
    settings.environment.vehicleCasters=GetPrivateProfileIntW(L"EnvironmentShadows",L"VehicleCasters",1,iniPath.c_str())!=0;
    settings.environment.sceneryState=GetPrivateProfileIntW(L"EnvironmentShadows",L"SceneryState",1,iniPath.c_str())!=0;
    settings.environment.debrisCasters=GetPrivateProfileIntW(L"EnvironmentShadows",L"DebrisCasters",1,iniPath.c_str())!=0;
    settings.environment.debrisTriangles=std::clamp(GetPrivateProfileIntW(L"EnvironmentShadows",L"DebrisTriangleBudget",3000,iniPath.c_str()),0u,8000u);
    settings.environment.vehicleTriangles=std::clamp(GetPrivateProfileIntW(L"EnvironmentShadows",L"VehicleTriangleBudget",8000,iniPath.c_str()),0u,20000u);
    settings.environment.vehicleDraws=std::clamp(GetPrivateProfileIntW(L"EnvironmentShadows",L"VehicleDrawBudget",96,iniPath.c_str()),0u,128u);
    settings.daySky=GetPrivateProfileIntW(L"Sky",L"Enabled",1,iniPath.c_str())!=0;
    settings.solar=GetPrivateProfileIntW(L"SunLighting",L"Enabled",1,iniPath.c_str())!=0;
    settings.solarCars=GetPrivateProfileIntW(L"SunLighting",L"Vehicles",1,iniPath.c_str())!=0;
    settings.carSolarScale=Read(L"SunLighting",L"VehicleStrength",.40f,0.f,1.f);
    settings.clockHeadlights=GetPrivateProfileIntW(L"ArtificialLights",L"Headlights",1,iniPath.c_str())!=0;
    settings.clockStreetlights=GetPrivateProfileIntW(L"ArtificialLights",L"Streetlights",1,iniPath.c_str())!=0;
    settings.clockStaticLights=GetPrivateProfileIntW(L"ArtificialLights",L"StaticWorldLighting",1,iniPath.c_str())!=0;
    settings.dayHeadlights=Read(L"ArtificialLights",L"DayHeadlightIntensity",0.f,0.f,1.f);
    settings.dayStreetlights=Read(L"ArtificialLights",L"DayStreetlightIntensity",0.f,0.f,1.f);
    settings.buildingLights=GetPrivateProfileIntW(L"BuildingLights",L"Enabled",1,iniPath.c_str())!=0;
    const wchar_t* dayKeys[]{L"DayWindows",L"DayNeon",L"DayFixtures",L"DayDecorativeFlares"};
    const wchar_t* nightKeys[]{L"NightWindows",L"NightNeon",L"NightFixtures",L"NightDecorativeFlares"};
    const float dayDefaults[]{.35f,.2f,.65f,0.f},nightDefaults[]{1.12f,1.18f,1.f,1.f};
    for(unsigned i=0;i<4;++i){
        settings.buildingDay[i]=Read(L"BuildingLights",dayKeys[i],dayDefaults[i],0.f,2.f);
        settings.buildingNight[i]=Read(L"BuildingLights",nightKeys[i],nightDefaults[i],0.f,2.f);
    }
    settings.roadLighting=GetPrivateProfileIntW(L"RoadLighting",L"Enabled",1,iniPath.c_str())!=0;
    settings.roadDay[0]=Read(L"RoadLighting",L"DayRed",1.30f,0.f,2.f);
    settings.roadDay[1]=Read(L"RoadLighting",L"DayGreen",1.20f,0.f,2.f);
    settings.roadDay[2]=Read(L"RoadLighting",L"DayBlue",1.03f,0.f,2.f);
    settings.roadReflection=Read(L"RoadLighting",L"DayReflection",.12f,0.f,1.f);
    settings.roadBrightness=Read(L"RoadLighting",L"DayBrightness",.75f,0.f,2.f);
    settings.skylineLighting=GetPrivateProfileIntW(L"SkylineLighting",L"Enabled",1,iniPath.c_str())!=0;
    settings.skylineScale=Read(L"SkylineLighting",L"DayContrast",.46f,0.f,1.f);
    settings.skylineFill=Read(L"SkylineLighting",L"DayFill",.16f,0.f,.5f);
    settings.waterLighting=GetPrivateProfileIntW(L"WaterLighting",L"Enabled",1,iniPath.c_str())!=0;
    settings.waterScale=Read(L"WaterLighting",L"DayContrast",.70f,0.f,1.f);
    settings.waterFill[0]=Read(L"WaterLighting",L"DayRed",.075f,0.f,.5f);
    settings.waterFill[1]=Read(L"WaterLighting",L"DayGreen",.19f,0.f,.5f);
    settings.waterFill[2]=Read(L"WaterLighting",L"DayBlue",.24f,0.f,.5f);
    settings.bakedLighting=GetPrivateProfileIntW(L"BakedLighting",L"Enabled",1,iniPath.c_str())!=0;
    settings.bakedDayRemoval=Read(L"BakedLighting",L"DayRemoval",1.f,0.f,1.f);
    settings.bakedNeutral=Read(L"BakedLighting",L"DayNeutral",1.f,.1f,2.f);
    wchar_t mask[32]{},*maskEnd=nullptr;
    GetPrivateProfileStringW(L"ArtificialLights",L"WorldFlareMask",L"0x5FC1E000",mask,32,iniPath.c_str());
    const unsigned long parsedMask=wcstoul(mask,&maskEnd,0);
    settings.worldFlareMask=maskEnd!=mask&&!*maskEnd?static_cast<uint32_t>(parsedMask):LampClock::DefaultWorldMask;
    settings.sunRadius=Read(L"Sky",L"SunRadius",.85f,.25f,3.f);
    settings.haloRadius=Read(L"Sky",L"HaloRadius",12.f,4.f,30.f);
    settings.halo=Read(L"Sky",L"HaloStrength",.22f,0.f,1.f);
    settings.cloudDetail=Read(L"Sky",L"CloudDetail",.20f,0.f,.5f);
    settings.cloudScale=Read(L"Sky",L"CloudScale",.8f,.05f,8.f);
    settings.cloudThreshold=Read(L"Sky",L"CloudThreshold",.48f,0.f,1.f);
    settings.cloudContrast=Read(L"Sky",L"CloudContrast",3.f,.1f,12.f);
    settings.cloudStrength=Read(L"Sky",L"CloudStrength",.45f,0.f,1.f);
    const Settings skyDefaults{};
    const wchar_t* sections[]{L"Sunrise",L"Morning",L"Afternoon",L"Sunset"};
    for(unsigned n=0;n<4;++n){
        const auto* section=sections[n];const auto& def=defaults[n];auto& p=settings.profiles[n];
        p.worldPower=Read(section,L"WorldPower",def.worldPower,.1f,3.f);
        p.worldBrightness=Read(section,L"WorldBrightness",def.worldBrightness,0.f,4.f);
        p.skyBrightness=Read(section,L"SkyBrightness",def.skyBrightness,0.f,4.f);
        p.bloom=Read(section,L"BloomScale",def.bloom,0.f,3.f);
        p.middleGray=Read(section,L"MiddleGrayScale",def.middleGray,.1f,3.f);
        p.brightPass=Read(section,L"BrightPassScale",def.brightPass,.1f,3.f);
        p.vehicleLight=Read(section,L"VehicleLightScale",def.vehicleLight,0.f,2.f);
        p.vehicleReflection=Read(section,L"VehicleReflectionScale",def.vehicleReflection,0.f,2.f);
        p.vehicleReflectionMin=Read(section,L"VehicleReflectionMinScale",p.vehicleReflection*def.vehicleReflectionMin/def.vehicleReflection,0.f,2.f);
        p.vehicleAmbient=Read(section,L"VehicleAmbientScale",p.vehicleLight*def.vehicleAmbient/def.vehicleLight,0.f,2.f);
        p.vehicleDiffuse=Read(section,L"VehicleDiffuseScale",p.vehicleLight*def.vehicleDiffuse/def.vehicleLight,0.f,2.f);
        p.vehicleSpecular=Read(section,L"VehicleSpecularScale",def.vehicleSpecular,0.f,2.f);
        p.vehicleSpecPower=Read(section,L"VehicleSpecularPowerScale",def.vehicleSpecPower,.25f,3.f);
        settings.solarGain[n]=Read(section,L"SunLightGain",skyDefaults.solarGain[n],0.f,1.5f);
        settings.solarShade[n]=Read(section,L"SunShadeFactor",skyDefaults.solarShade[n],.3f,1.f);
        auto& sky=settings.skies[n];const auto& skyDef=skyDefaults.skies[n];
        sky.azimuth=Read(section,L"SunAzimuth",skyDef.azimuth,0.f,360.f);
        sky.elevation=Read(section,L"SunElevation",skyDef.elevation,0.f,89.f);
        sky.strength=Read(section,L"SunStrength",skyDef.strength,0.f,3.f);
        const wchar_t* prefixes[]{L"Fog",L"Sky",L"CarAmbient",L"CarDiffuse"};
        const float* src[]{def.fog,def.sky,def.carMin,def.carRange};
        float* dst[]{p.fog,p.sky,p.carMin,p.carRange};
        const wchar_t* colors[]{L"Red",L"Green",L"Blue"};
        for(unsigned i=0;i<3;++i){
            std::wstring zenith=std::wstring(L"SkyZenith")+colors[i],sun=std::wstring(L"Sun")+colors[i];
            sky.zenith[i]=Read(section,zenith.c_str(),skyDef.zenith[i],0.f,1.f);
            sky.sun[i]=Read(section,sun.c_str(),skyDef.sun[i],0.f,1.f);
        }
        for(unsigned j=0;j<4;++j)for(unsigned i=0;i<3;++i){
            std::wstring key=std::wstring(prefixes[j])+colors[i];
            dst[j][i]=Read(section,key.c_str(),src[j][i],0.f,2.f);
        }
    }
}
inline uint16_t U16(const void* p){uint16_t v;memcpy(&v,p,2);return v;}
inline uint32_t U32(const void* p){uint32_t v;memcpy(&v,p,4);return v;}
inline float ReadHour(){return liveHour;}
inline bool SaveHour(float hour){
    wchar_t value[32]{};
    swprintf_s(value,L"%.2f",static_cast<double>(hour));
    if(!WritePrivateProfileStringW(L"Timecycle",L"Hour",value,iniPath.c_str()))return false;
    settings.hour=hour;liveHour=hour;++hourRevision;
    return true;
}
inline uint64_t Hash(const DWORD* code,size_t words){
    uint64_t h=14695981039346656037ull;
    for(size_t i=0;i<words;++i){h^=code[i];h*=1099511628211ull;}
    return h;
}
inline bool ShaderVersion(DWORD v){
    return v==0xfffe0101||v==0xfffe0200||v==0xfffe0300||v==0xffff0101||v==0xffff0200||v==0xffff0300;
}
inline Layout Inspect(const DWORD* code,size_t count,Category category){
    Layout result;
    if(count<10||!ShaderVersion(code[0]))return result;
    const bool vertex=(code[0]>>16)==0xfffe;
    for(size_t i=1;i+2<count;++i){
        if((code[i]&0xffff)!=0xfffe||code[i+1]!=0x42415443u)continue;
        const size_t words=(code[i]>>16)&0x7fff;
        if(words<8||words>count-i-1)continue;
        const auto* table=reinterpret_cast<const BYTE*>(code+i+2);
        size_t length=(words-1)*4;
        if(U32(table)!=28||U32(table+8)!=code[0])continue;
        uint32_t entries=U32(table+12),offset=U32(table+16);
        if(offset>length||entries>(length-offset)/20)continue;
        for(uint32_t j=0;j<entries;++j){
            const BYTE* e=table+offset+j*20;
            uint32_t name=U32(e),type=U32(e+12);
            if(name>=length||type>length||length-type<16||!memchr(table+name,0,length-name))continue;
            if(U16(e+4)!=2||U16(e+6)>=(vertex?256:224))continue;
            const BYTE* t=table+type;
            const char* s=reinterpret_cast<const char*>(table+name);
            if(vertex&&category==Category::Car&&!strcmp(s,"cavHarmonicCoeff")&&U16(e+6)==0&&U16(e+8)==10&&
               U16(t)==1&&U16(t+2)==3&&U16(t+4)==1&&U16(t+6)==4&&U16(t+8)==10){
                result.push_back({0,Field::HarmonicAmbient,category});continue;
            }
            if(U16(e+8)!=1)continue;
            if(U16(t+2)!=3||U16(t+4)!=1||U16(t+8)!=1)continue;
            const bool vector=U16(t)==1&&U16(t+6)==4;
            const bool scalar=U16(t)==0&&U16(t+6)==1;
            Field f{};
            if(category==Category::Visual){
                if(vertex||!scalar)continue;
                if(!strcmp(s,"cfBloomScale"))f=Field::Bloom;
                else if(!strcmp(s,"cfMiddleGray"))f=Field::MiddleGray;
                else if(!strcmp(s,"cfBrightPassThreshold"))f=Field::BrightPass;
                else continue;
            }
            else if(category==Category::World&&!vertex&&scalar&&!strcmp(s,"cfSurfaceReflection"))f=Field::RoadReflection;
            else if(!vector)continue;
            else if(((category==Category::World&&vertex)||(category==Category::Sky&&!vertex))&&!strcmp(s,"cvVertexPowerBrightness"))f=Field::PowerBrightness;
            else if(!vertex&&!strcmp(s,"cvFogColour"))f=Field::Fog;
            else if(vertex&&category!=Category::Sky&&!strcmp(s,"cvDiffuseMin"))f=Field::DiffuseMin;
            else if(vertex&&category!=Category::Sky&&!strcmp(s,"cvDiffuseRange"))f=Field::DiffuseRange;
            else if(vertex&&category==Category::Car&&!strcmp(s,"cvEnvmapMin"))f=Field::EnvMin;
            else if(vertex&&category==Category::Car&&!strcmp(s,"cvEnvmapRange"))f=Field::EnvRange;
            else if(!vertex&&category==Category::Car&&!strcmp(s,"cvSpecularMin"))f=Field::SpecMin;
            else if(!vertex&&category==Category::Car&&!strcmp(s,"cvSpecularRange"))f=Field::SpecRange;
            else if(category==Category::Car&&!strcmp(s,"cvPowers"))f=Field::SpecPower;
            else continue;
            result.push_back({U16(e+6),f,category});
        }
        break;
    }
    return result;
}
inline std::unordered_map<uint64_t,Layout> known;
inline std::unordered_map<uint64_t,Layout> instructions;
inline std::unordered_map<uint64_t,bool> ambiguous;
inline std::unordered_map<uint64_t,unsigned> buildingSamplers;
inline std::unordered_map<uint64_t,unsigned> shadowDiffuseSamplers;
inline unsigned BuildingSamplers(const DWORD* code,size_t count,bool diffuseOnly=false){
    if(count<10||(code[0]!=0xffff0200&&code[0]!=0xffff0300&&code[0]!=0xffff0101))return 0;
    if((code[1]&0xffffu)!=0xfffe||code[2]!=0x42415443u)return 0;
    const size_t words=(code[1]>>16)&0x7fff;
    if(words<8||words>count-2)return 0;
    const auto* t=reinterpret_cast<const BYTE*>(code+3);
    const size_t length=(words-1)*4;
    if(U32(t)!=28||U32(t+8)!=code[0])return 0;
    const auto entries=U32(t+12),offset=U32(t+16);
    if(offset>length||entries>(length-offset)/20)return 0;
    unsigned mask=0;
    for(unsigned i=0;i<entries;++i){
        const auto* e=t+offset+i*20;const auto name=U32(e);const auto reg=U16(e+6);
        if(U16(e+4)!=3||U16(e+8)!=1||reg>=16||name>=length||!memchr(t+name,0,length-name))continue;
        const char* s=reinterpret_cast<const char*>(t+name);
        if(!strcmp(s,"DIFFUSEMAP_SAMPLER")||(!diffuseOnly&&(!strcmp(s,"MISCMAP1_SAMPLER")||!strcmp(s,"MISCMAP2_SAMPLER"))))mask|=1u<<reg;
    }
    return mask;
}
inline void DiscoverBuilding(){
    const wchar_t* names[]{L"IDI_WORLD_FX",L"IDI_WORLDNORMALMAP_FX",L"IDI_WORLDNORMALMAPNOFOG_FX",L"IDI_WORLDREFLECT_FX",L"IDI_WORLDBONE_FX",L"IDI_WORLDPRELIT_FX",L"IDI_WORLDMIN_FX",L"IDI_INSTANCEMESH_FX",L"IDI_GLASSREFLECTSHADER_FX",L"IDI_PARTICLES_FX"};
    HMODULE module=GetModuleHandleW(nullptr);
    for(auto name:names){
        HRSRC res=FindResourceW(module,name,RT_RCDATA);
        if(!res)continue;
        auto* data=static_cast<const BYTE*>(LockResource(LoadResource(module,res)));
        const size_t size=SizeofResource(module,res);
        if(!data)continue;
        for(size_t i=0;i+12<=size;i+=4){
            const auto v=U32(data+i);
            if((v!=0xffff0200&&v!=0xffff0300&&v!=0xffff0101)||(U32(data+i+4)&0xffff)!=0xfffe||U32(data+i+8)!=0x42415443u)continue;
            size_t end=i+4;
            for(;end+4<=size&&end-i<65536;end+=4)if(U32(data+end)==0xffff)break;
            if(end+4>size||U32(data+end)!=0xffff)continue;
            std::vector<DWORD> code((end-i)/4+1);memcpy(code.data(),data+i,code.size()*4);
            const auto mask=BuildingSamplers(code.data(),code.size());
            const auto id=ShaderIdentity::InstructionHash(code.data(),code.size());
            if(mask&&id)buildingSamplers[id]|=mask;
            const auto diffuse=BuildingSamplers(code.data(),code.size(),true);
            if(diffuse&&id)shadowDiffuseSamplers[id]|=diffuse;
        }
    }
}
inline void Discover(){
    if(!known.empty())return;
    DiscoverBuilding();
    HMODULE module=GetModuleHandleW(nullptr);
    struct Effect {const wchar_t* name;Category category;};
    const Effect effects[]{
        {L"IDI_WORLD_FX",Category::World},{L"IDI_WORLDNORMALMAP_FX",Category::World},
        {L"IDI_WORLDREFLECT_FX",Category::World},{L"IDI_WORLDBONE_FX",Category::World},
        {L"IDI_CAR_FX",Category::Car},{L"IDI_CARNORMALMAP_FX",Category::Car},
        {L"IDI_SKY_FX",Category::Sky},{L"IDI_VISUALTREATMENT_FX",Category::Visual},{L"IDI_HDR_FX",Category::Visual}
    };
    for(const auto& effect:effects){
        HRSRC res=FindResourceW(module,effect.name,RT_RCDATA);
        if(!res)continue;
        ++foundResources;
        const auto* bytes=static_cast<const BYTE*>(LockResource(LoadResource(module,res)));
        size_t size=SizeofResource(module,res);
        if(!bytes)continue;
        for(size_t i=0;i+12<=size;i+=4){
            if(!ShaderVersion(U32(bytes+i))||(U32(bytes+i+4)&0xffff)!=0xfffe||U32(bytes+i+8)!=0x42415443u)continue;
            size_t end=i+4;
            for(;end+4<=size&&end-i<65536;end+=4)if(U32(bytes+end)==0xffff)break;
            if(end+4>size||U32(bytes+end)!=0xffff)continue;
            std::vector<DWORD> code((end-i)/4+1);memcpy(code.data(),bytes+i,code.size()*4);
            auto layout=Inspect(code.data(),code.size(),effect.category);
            if(!layout.empty()){
                known.emplace(Hash(code.data(),code.size()),layout);
                const auto key=ShaderIdentity::InstructionHash(code.data(),code.size());
                if(key&&!ambiguous.count(key)){
                    auto old=instructions.find(key);
                    if(old==instructions.end())instructions.emplace(key,layout);
                    else{
                        const auto& a=old->second;
                        if(a.size()!=layout.size()||!std::equal(a.begin(),a.end(),layout.begin(),[](const Binding& x,const Binding& y){return x.reg==y.reg&&x.field==y.field&&x.category==y.category;})){
                            instructions.erase(old);ambiguous.emplace(key,true);
                        }
                    }
                }
            }
        }
    }
    resourceLayouts=known.size();
}
}

class DaylightRenderer {
    using Layout=CarbonLighting::Layout;
    struct CachedShader {Layout layout;uint64_t id=0;};
    std::unordered_map<IUnknown*,CachedShader> cache;
    ULONGLONG last=0,lastRead=0;
    ULONGLONG lastStatus=0;
    float weight=0.f;
    DaylightMath::Transition transition;
    CarbonLighting::Profile profile{};
    float skyConstants[SkyShader::ConstantCount][4]{};
    struct SolarProgram{IDirect3DVertexShader9* shader=nullptr;};
    std::unordered_map<uint64_t,SolarProgram> solarPrograms;
    std::unordered_map<uint64_t,IDirect3DPixelShader9*> headlightPrograms;
    struct BuildingProgram {IDirect3DPixelShader9* source;unsigned sampler;unsigned style;IDirect3DPixelShader9* replacement;};
    std::vector<BuildingProgram> buildingPrograms;
    struct BakedProgram {IDirect3DVertexShader9* source;IDirect3DVertexShader9* replacement;};
    std::vector<BakedProgram> bakedPrograms;
    SolarLighting::Matrix inverseViewProjection{};
    bool viewReady=false,worldViewAttempted=false,lastCarReady=false,lastCarChecked=false;
    IDirect3DSurface9* targetIdentity=nullptr;
    float lastVP[16]{},lastCarMatrix[16]{};
    float solarGain=0.f,solarShade=1.f,lastLocalDirection[3]{};
    IDirect3DPixelShader9* daySky=nullptr;
    bool skyOverlay=false;
    IDirect3DVertexShader9* lowSkyVS=nullptr;
    IDirect3DPixelShader9* lowSkyPS=nullptr;
    bool lowAttempted=false;
    IDirect3DPixelShader9* checkedSky=nullptr;
    bool checkedSkySupported=false,skyAttempted=false;
    DaylightMath::Clock gameClock;
    NativeWorldClock::Sampler worldClock;
    bool lastEnabled=true;
    W2CLoadingGuard::State w2cGuard;
    EnvironmentShadows::Renderer environmentShadows;
    W2CLightTextures::Filter w2cTextures;
    bool keyDown[2]{};
    template<class Call> HRESULT DrawBuilding(IDirect3DDevice9* d,uint64_t id,Call&& call){
        using namespace CarbonLighting;
        if(!settings.enabled||(!settings.buildingLights&&!settings.roadLighting&&!settings.skylineLighting&&!settings.waterLighting))return call();
        const bool nativeWater=id==BuildingShader::NativeWater&&settings.waterLighting&&weight>0.f;
        const auto entry=buildingSamplers.find(id);
        bool worldOverlayFallback=false;
        unsigned sampler=0,mode=0;
        if(!nativeWater&&entry==buildingSamplers.end()){
            if(!w2cProfile||!settings.buildingLights||weight<=0.f)return call();
            DWORD blend=0,depth=1;
            if(FAILED(d->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend))||!blend||FAILED(d->GetRenderState(D3DRS_ZWRITEENABLE,&depth))||depth)return call();
            bool worldOverlay=false;
            mode=BuildingLighting::Classify(d,0,&worldOverlay);
            if(mode!=4||!worldOverlay)return call();
            worldOverlayFallback=true;
        }
        if(nativeWater)mode=7;
        else if(!worldOverlayFallback)for(;sampler<16;++sampler)if(entry->second&(1u<<sampler)){
            mode=BuildingLighting::Classify(d,sampler);
            if((mode>=1&&mode<=4&&settings.buildingLights)||(mode==5&&settings.roadLighting&&weight>0.f)||(mode==6&&settings.skylineLighting&&weight>0.f)||(mode==7&&settings.waterLighting&&weight>0.f))break;
            mode=0;
        }
        if(!mode)return call();
        const unsigned style=nativeWater?3u:mode==7?2u:mode==6?1u:0u;
        const float dayStrength=w2cProfile&&mode==3?w2cFixtureDay:mode<5?settings.buildingDay[mode-1]:1.f;
        const float strength=mode>=5?1.f:BuildingShader::Strength(weight,settings.buildingNight[mode-1],dayStrength);
        if(mode<5&&std::abs(strength-1.f)<.0001f)return call();
        IDirect3DPixelShader9* source=nullptr;
        if(FAILED(d->GetPixelShader(&source))||!source)return call();
        auto found=std::find_if(buildingPrograms.begin(),buildingPrograms.end(),[&](const auto& p){return p.source==source&&p.sampler==sampler&&p.style==style;});
        if(found==buildingPrograms.end()){
            if(buildingPrograms.size()>=256){source->Release();return call();}
            IDirect3DPixelShader9* program=nullptr;
            UINT bytes=0;
            if(SUCCEEDED(source->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=262144&&bytes%4==0){
                std::vector<DWORD> code(bytes/4),extended;
                if(SUCCEEDED(source->GetFunction(code.data(),&bytes))&&bytes%4==0&&bytes/4<=code.size()&&BuildingShader::Extend(code.data(),bytes/4,sampler,extended,style))
                    d->CreatePixelShader(extended.data(),&program);
            }
            if(!program)++BuildingLighting::rejected;
            source->AddRef();
            buildingPrograms.push_back({source,sampler,style,program});
            found=buildingPrograms.end()-1;
        }
        if(!found->replacement){source->Release();return call();}
        float saved[4]{};
        if(FAILED(d->GetPixelShaderConstantF(BuildingShader::Constant,saved,1))){source->Release();return call();}
        float value[4]{strength,strength,strength,mode==4?std::min(strength,1.f):1.f};
        if(mode==5)for(unsigned j=0;j<3;++j)value[j]=DaylightMath::Mix(1.f,settings.roadDay[j]*settings.roadBrightness,weight);
        if(mode==6){
            for(unsigned j=0;j<3;++j)value[j]=DaylightMath::Mix(1.f,settings.skylineScale,weight);
            value[3]=settings.skylineFill*weight;
        }
        if(mode==7){
            for(unsigned j=0;j<3;++j)value[j]=settings.waterFill[j]*weight;
            value[3]=DaylightMath::Mix(1.f,settings.waterScale,weight);
        }
        bool ok=SUCCEEDED(d->SetPixelShaderConstantF(BuildingShader::Constant,value,1))&&SUCCEEDED(d->SetPixelShader(found->replacement));
        if(!ok){d->SetPixelShader(source);d->SetPixelShaderConstantF(BuildingShader::Constant,saved,1);}
        HRESULT result=call();
        d->SetPixelShader(source);
        d->SetPixelShaderConstantF(BuildingShader::Constant,saved,1);
        source->Release();
        if(ok&&SUCCEEDED(result)){
            ++BuildingLighting::draws;
            if(worldOverlayFallback)++w2cWorldOverlayDraws;
            if(mode==5)++roadMaterialDraws;
            if(mode==6)++skylineDraws;
            if(mode==7)++waterDraws;
        }
        return result;
    }
    template<class Call> HRESULT DrawBaked(IDirect3DDevice9* d,uint64_t id,Call&& call){
        using namespace CarbonLighting;
        const float amount=weight*settings.bakedDayRemoval;
        if(!settings.bakedLighting||amount<=0.f||!BakedLighting::Supported(id))return call();
        IDirect3DVertexShader9* source=nullptr;
        if(FAILED(d->GetVertexShader(&source))||!source)return call();
        auto found=std::find_if(bakedPrograms.begin(),bakedPrograms.end(),[&](const auto& p){return p.source==source;});
        if(found==bakedPrograms.end()){
            if(bakedPrograms.size()>=64){source->Release();return call();}
            IDirect3DVertexShader9* program=nullptr;UINT bytes=0;
            if(SUCCEEDED(source->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=262144&&bytes%4==0){
                std::vector<DWORD> code(bytes/4),extended;
                if(SUCCEEDED(source->GetFunction(code.data(),&bytes))&&bytes%4==0&&bytes/4<=code.size()&&BakedLighting::Extend(code.data(),bytes/4,id,extended))
                    d->CreateVertexShader(extended.data(),&program);
            }
            if(!program)++bakedRejected;
            source->AddRef();bakedPrograms.push_back({source,program});found=bakedPrograms.end()-1;
        }
        if(!found->replacement){source->Release();return call();}
        float saved[4]{};
        if(FAILED(d->GetVertexShaderConstantF(BakedLighting::Constant,saved,1))){source->Release();return call();}
        float value[4]{1.f-amount,amount*settings.bakedNeutral,0.f,0.f};
        const bool ok=SUCCEEDED(d->SetVertexShaderConstantF(BakedLighting::Constant,value,1))&&SUCCEEDED(d->SetVertexShader(found->replacement));
        if(!ok){d->SetVertexShader(source);d->SetVertexShaderConstantF(BakedLighting::Constant,saved,1);}
        HRESULT result=call();
        d->SetVertexShader(source);d->SetVertexShaderConstantF(BakedLighting::Constant,saved,1);source->Release();
        if(ok&&SUCCEEDED(result))++bakedDraws;
        return result;
    }
    void RefreshProfile(){
        const auto& w=transition.current;
        weight=std::clamp(1.f-w[0],0.f,1.f);
        const auto& s=CarbonLighting::settings;
        if(CarbonLighting::w2cProfile&&!CarbonLighting::w2cLightingReady){
            weight=0.f;NativeFlares::headWeight.store(1.f);NativeFlares::worldWeight.store(1.f);
            NativeStreetLighting::level.store(1.f);NativeFlares::UpdateNativeHeadlights(1.f);NativeSunShadows::Update(nullptr,0.f);return;
        }
        NativeFlares::headWeight.store(s.clockHeadlights?LampClock::Intensity(weight,s.dayHeadlights):1.f,std::memory_order_relaxed);
        NativeFlares::worldWeight.store(s.clockStreetlights?LampClock::Intensity(weight,s.dayStreetlights):1.f,std::memory_order_relaxed);
        NativeStreetLighting::level.store(s.clockStreetlights&&s.clockStaticLights?LampClock::Intensity(weight,s.dayStreetlights):1.f,std::memory_order_relaxed);
        NativeFlares::worldMask.store(s.worldFlareMask,std::memory_order_relaxed);
        // W2C may not supply the alternate off-state headlamp texture. Keep
        // the native material selection intact and clock emission separately.
        if(CarbonLighting::w2cProfile)NativeFlares::UpdateNativeHeadlights(1.f);
        // Keep native headlight material selection intact; only light emissions are clocked.
        if(weight<=0.f){NativeSunShadows::Update(nullptr,0.f);return;}
        auto blend=[&](auto field){
            float value=0.f;
            for(unsigned i=0;i<4;++i)value+=w[i+1]*field(s.profiles[i]);
            return value/weight;
        };
        profile.worldPower=blend([](const auto& p){return p.worldPower;});
        profile.worldBrightness=blend([](const auto& p){return p.worldBrightness;});
        profile.skyBrightness=blend([](const auto& p){return p.skyBrightness;});
        profile.bloom=blend([](const auto& p){return p.bloom;});
        profile.middleGray=blend([](const auto& p){return p.middleGray;});
        profile.brightPass=blend([](const auto& p){return p.brightPass;});
        profile.vehicleLight=blend([](const auto& p){return p.vehicleLight;});
        profile.vehicleReflection=blend([](const auto& p){return p.vehicleReflection;});
        profile.vehicleReflectionMin=blend([](const auto& p){return p.vehicleReflectionMin;});
        profile.vehicleAmbient=blend([](const auto& p){return p.vehicleAmbient;});
        profile.vehicleDiffuse=blend([](const auto& p){return p.vehicleDiffuse;});
        profile.vehicleSpecular=blend([](const auto& p){return p.vehicleSpecular;});
        profile.vehicleSpecPower=blend([](const auto& p){return p.vehicleSpecPower;});
        for(unsigned j=0;j<3;++j){
            profile.fog[j]=blend([j](const auto& p){return p.fog[j];});
            profile.sky[j]=blend([j](const auto& p){return p.sky[j];});
            profile.carMin[j]=blend([j](const auto& p){return p.carMin[j];});
            profile.carRange[j]=blend([j](const auto& p){return p.carRange[j];});
        }
        float direction[3]{},sunStrength=0.f;
        solarGain=0.f;solarShade=1.f;
        for(unsigned j=0;j<3;++j){skyConstants[0][j]=profile.sky[j];skyConstants[1][j]=0.f;skyConstants[4][j]=0.f;}
        for(unsigned i=0;i<4;++i){
            const auto& sky=s.skies[i];const float f=w[i+1]/weight;
            auto dir=SkyShader::Direction(sky.azimuth,sky.elevation);
            for(unsigned j=0;j<3;++j){direction[j]+=f*dir[j];skyConstants[1][j]+=f*sky.zenith[j];skyConstants[4][j]+=f*sky.sun[j];}
            sunStrength+=f*sky.strength;
            solarGain+=w[i+1]*s.solarGain[i];
            solarShade+=w[i+1]*(s.solarShade[i]-1.f);
        }
        float length=std::sqrt(direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2]);
        for(unsigned j=0;j<3;++j)skyConstants[2][j]=length>0.0001f?direction[j]/length:(j==2?1.f:0.f);
        NativeSunShadows::Update(skyConstants[2],s.sunShadows?weight*s.sunShadowStrength:0.f);
        const float radius=SkyShader::SolarThreshold(s.sunRadius),halo=SkyShader::SolarThreshold(s.haloRadius);
        skyConstants[0][3]=weight;skyConstants[2][3]=radius;
        skyConstants[3][0]=1.f/std::max(.000001f,1.f-radius);
        skyConstants[3][1]=sunStrength;skyConstants[3][2]=halo;
        skyConstants[3][3]=1.f/std::max(.000001f,1.f-halo);
        skyConstants[4][3]=s.halo;
        skyConstants[5][0]=.2126f;skyConstants[5][1]=.7152f;skyConstants[5][2]=.0722f;skyConstants[5][3]=s.cloudDetail;
        skyConstants[8][0]=s.cloudScale;skyConstants[8][1]=.35f;
        skyConstants[8][2]=s.cloudThreshold;skyConstants[8][3]=s.cloudContrast;
        skyConstants[9][0]=s.cloudStrength;
        lastCarChecked=false;
    }
    template<class Call> HRESULT DrawHeadlight(IDirect3DDevice9* d,IDirect3DPixelShader9* ps,uint64_t id,Call&& call){
        using namespace CarbonLighting;
        const float level=NativeFlares::headWeight.load(std::memory_order_relaxed);
        if(level>=1.f||!HeadlightShader::Supported(id))return call();
        const bool legacy=id==HeadlightShader::Legacy;
        const unsigned reg=legacy?0:HeadlightShader::Constant;
        IDirect3DPixelShader9* replacement=nullptr;
        if(!legacy){
            auto found=headlightPrograms.find(id);
            if(found==headlightPrograms.end()){
                auto& program=headlightPrograms[id];
                UINT size=0;
                if(SUCCEEDED(ps->GetFunction(nullptr,&size))&&size>=8&&size<=262144&&size%4==0){
                    std::vector<DWORD> native(size/4),extended;
                    if(SUCCEEDED(ps->GetFunction(native.data(),&size))&&size%4==0&&size/4<=native.size()&&HeadlightShader::Extend(native.data(),size/4,extended)){
                        headlightShaderResult=d->CreatePixelShader(extended.data(),&program);
                        if(SUCCEEDED(headlightShaderResult)&&program)++headlightShadersCreated;
                        else ++headlightShadersRejected;
                    }
                }
                replacement=program;
            }else replacement=found->second;
            if(!replacement)return call();
        }
        float saved[4]{};
        if(FAILED(d->GetPixelShaderConstantF(reg,saved,1)))return call();
        float next[4]{level,level,level,level};
        if(legacy)for(unsigned j=0;j<4;++j)next[j]=saved[j]*level;
        bool ok=SUCCEEDED(d->SetPixelShaderConstantF(reg,next,1))&&(legacy||SUCCEEDED(d->SetPixelShader(replacement)));
        if(!ok&&!legacy)d->SetPixelShader(ps);
        if(!ok)d->SetPixelShaderConstantF(reg,saved,1);
        HRESULT result=call();
        if(!legacy)d->SetPixelShader(ps);
        d->SetPixelShaderConstantF(reg,saved,1);
        if(ok&&SUCCEEDED(result))++headlightShaderDraws;
        return result;
    }
    void CaptureSolarView(IDirect3DDevice9* d){
        float matrix[16]{};
        if(FAILED(d->GetVertexShaderConstantF(0,matrix,4))){viewReady=false;return;}
        if(viewReady&&memcmp(matrix,lastVP,sizeof(matrix))==0)return;
        viewReady=SolarLighting::Invert(matrix,inverseViewProjection);
        lastCarChecked=false;
        if(viewReady)memcpy(lastVP,matrix,sizeof(matrix));
    }
    void CaptureWorldView(IDirect3DDevice9* d,SolarLighting::Shape shape){
        if(viewReady||worldViewAttempted)return;
        worldViewAttempted=true;
        float wvp[16]{},world[16]{};world[15]=1.f;
        const UINT rows=shape==SolarLighting::Shape::World?4:3;
        if(FAILED(d->GetVertexShaderConstantF(0,wvp,4))||FAILED(d->GetVertexShaderConstantF(4,world,rows)))return;
        viewReady=SolarLighting::InverseFromWorld(wvp,world,inverseViewProjection);
        lastCarChecked=false;
    }
    IDirect3DVertexShader9* SolarProgramFor(IDirect3DDevice9* d,IDirect3DVertexShader9* vs,uint64_t id){
        auto found=solarPrograms.find(id);if(found!=solarPrograms.end())return found->second.shader;
        auto& program=solarPrograms[id];
        UINT size=0;
        if(FAILED(vs->GetFunction(nullptr,&size))||size<8||size>262144||size%4)return nullptr;
        std::vector<DWORD> native(size/4),extended;
        if(FAILED(vs->GetFunction(native.data(),&size))||size%4||size/4>native.size())return nullptr;
        if(!SolarLighting::Extend(native.data(),size/4,extended))return nullptr;
        CarbonLighting::solarResult=d->CreateVertexShader(extended.data(),&program.shader);
        if(SUCCEEDED(CarbonLighting::solarResult)&&program.shader)++CarbonLighting::solarCreated;
        else ++CarbonLighting::solarRejected;
        return program.shader;
    }
    template<class Call> HRESULT DrawSolar(IDirect3DDevice9* d,IDirect3DVertexShader9* vs,uint64_t id,Call&& call){
        using namespace CarbonLighting;
        const auto shape=SolarLighting::Identify(id);
        if(!settings.solar||shape==SolarLighting::Shape::None)return call();
        const bool car=shape==SolarLighting::Shape::Vehicle;
        if(car&&!settings.solarCars)return call();
        if(!car&&settings.solarCars&&(shape==SolarLighting::Shape::World||shape==SolarLighting::Shape::WorldNormal))
            CaptureWorldView(d,shape);
        float constants[2][4]{{skyConstants[2][0],skyConstants[2][1],skyConstants[2][2],0.f},{solarGain,solarShade,0.f,0.f}};
        if(car){
            float matrix[16]{};
            if(!viewReady||FAILED(d->GetVertexShaderConstantF(10,matrix,4))){++solarViewMisses;return call();}
            if(!lastCarChecked||memcmp(matrix,lastCarMatrix,sizeof(matrix))!=0){
                lastCarChecked=true;memcpy(lastCarMatrix,matrix,sizeof(matrix));
                lastCarReady=SolarLighting::LocalSun(inverseViewProjection,matrix,constants[0],lastLocalDirection);
            }
            if(!lastCarReady){++solarViewMisses;return call();}
            memcpy(constants[0],lastLocalDirection,sizeof(lastLocalDirection));
            constants[1][0]*=settings.carSolarScale;
            constants[1][1]=1.f+(constants[1][1]-1.f)*settings.carSolarScale;
        }
        auto* shader=SolarProgramFor(d,vs,id);if(!shader)return call();
        float saved[2][4]{};
        if(FAILED(d->GetVertexShaderConstantF(SolarLighting::Constant,&saved[0][0],2)))return call();
        bool ok=SUCCEEDED(d->SetVertexShaderConstantF(SolarLighting::Constant,&constants[0][0],2))&&SUCCEEDED(d->SetVertexShader(shader));
        if(!ok)d->SetVertexShader(vs);
        HRESULT result=call();
        d->SetVertexShader(vs);d->SetVertexShaderConstantF(SolarLighting::Constant,&saved[0][0],2);
        if(ok&&SUCCEEDED(result)){if(car)++solarVehicleDraws;else ++solarWorldDraws;}
        return result;
    }
    bool PrepareSky(IDirect3DDevice9* d,IDirect3DPixelShader9* ps){
        if(!ps||!CarbonLighting::settings.daySky)return false;
        if(checkedSky==ps)return checkedSkySupported&&daySky;
        if(checkedSky)checkedSky->Release();
        checkedSky=ps;ps->AddRef();checkedSkySupported=false;
        UINT size=0;
        if(FAILED(ps->GetFunction(nullptr,&size))||size<8||size>262144||size%4)return false;
        std::vector<DWORD> code(size/4),extended;
        if(FAILED(ps->GetFunction(code.data(),&size))||size%4||size/4>code.size())return false;
        if(!SkyShader::Extend(code.data(),size/4,extended))return false;
        checkedSkySupported=true;
        if(!daySky&&!skyAttempted){
            skyAttempted=true;
            ++CarbonLighting::skyCreateAttempts;
            CarbonLighting::skyCreateResult=d->CreatePixelShader(extended.data(),&daySky);
            if(!daySky){
                CarbonLighting::skyAssembleResult=SkyCompiler::AssembleNative(d,code.data(),&daySky,CarbonLighting::skyCompilerMessage);
            }
            if(!daySky&&SkyShader::Extend(code.data(),size/4,extended,false)){
                d->CreatePixelShader(extended.data(),&daySky);
            }
            if(!daySky){
                std::string compileMessage;
                CarbonLighting::skyCompileResult=SkyCompiler::CompileDay(d,&daySky,compileMessage);
                if(!compileMessage.empty()){CarbonLighting::skyCompilerMessage+="\n"+compileMessage;}
                skyOverlay=daySky!=nullptr;
            }
            if(daySky)++CarbonLighting::skyCreated;
        }
        return daySky!=nullptr;
    }
    template<class Call> HRESULT DrawLowSky(IDirect3DDevice9* d,IDirect3DVertexShader9* vs,IDirect3DPixelShader9* ps,Call&& call){
        using namespace CarbonLighting;
        if(!settings.daySky)return call();
        if(!lowAttempted){
            lowAttempted=true;++skyCreateAttempts;
            auto vertex=SkyShader::LowVertex<DWORD>();
            auto pixel=SkyShader::LowPixel<DWORD>();
            lowVertexResult=d->CreateVertexShader(vertex.data(),&lowSkyVS);
            lowPixelResult=d->CreatePixelShader(pixel.data(),&lowSkyPS);
            if(SUCCEEDED(lowVertexResult)&&SUCCEEDED(lowPixelResult)&&lowSkyVS&&lowSkyPS)++skyCreated;
        }
        if(!lowSkyVS||!lowSkyPS)return call();
        float matrix[16]{},eye[4]{};
        if(FAILED(d->GetVertexShaderConstantF(0,matrix,4))||!SkyShader::EyeFromMatrix(matrix,eye)){++skyMatrixFailures;return call();}
        float previousEye[4]{},saved[7][4]{};
        if(FAILED(d->GetPixelShaderConstantF(2,previousEye,1))||
           FAILED(d->GetPixelShaderConstantF(14,&saved[0][0],7)))return call();
        DWORD fogColor=0,fogEnable=0;
        if(FAILED(d->GetRenderState(D3DRS_FOGCOLOR,&fogColor))||FAILED(d->GetRenderState(D3DRS_FOGENABLE,&fogEnable)))return call();
        float constants[7][4]{};
        memcpy(constants,skyConstants,SkyShader::LowConstantCount*sizeof(constants[0]));
        constants[6][0]=float((fogColor>>16)&255)/255.f;
        constants[6][1]=float((fogColor>>8)&255)/255.f;
        constants[6][2]=float(fogColor&255)/255.f;
        constants[6][3]=fogEnable?0.f:1.f;
        const bool ok=SUCCEEDED(d->SetPixelShaderConstantF(2,eye,1))&&
            SUCCEEDED(d->SetPixelShaderConstantF(14,&constants[0][0],7))&&
            SUCCEEDED(d->SetVertexShader(lowSkyVS))&&SUCCEEDED(d->SetPixelShader(lowSkyPS));
        if(!ok){d->SetVertexShader(vs);d->SetPixelShader(ps);}
        HRESULT result=call();
        d->SetVertexShader(vs);d->SetPixelShader(ps);
        d->SetPixelShaderConstantF(2,previousEye,1);
        d->SetPixelShaderConstantF(14,&saved[0][0],7);
        if(ok&&SUCCEEDED(result))++skyDraws;
        return result;
    }
    template<class Call> HRESULT DrawSky(IDirect3DDevice9* d,IDirect3DPixelShader9* ps,Call&& call){
        if(!PrepareSky(d,ps))return call();
        if(skyOverlay)return DrawSkyOverlay(d,ps,call);
        float saved[SkyShader::ConstantCount][4]{};
        if(FAILED(d->GetPixelShaderConstantF(SkyShader::FirstConstant,&saved[0][0],SkyShader::ConstantCount)))return call();
        if(FAILED(d->SetPixelShaderConstantF(SkyShader::FirstConstant,&skyConstants[0][0],SkyShader::ConstantCount))){
            d->SetPixelShaderConstantF(SkyShader::FirstConstant,&saved[0][0],SkyShader::ConstantCount);return call();
        }
        if(FAILED(d->SetPixelShader(daySky))){
            d->SetPixelShaderConstantF(SkyShader::FirstConstant,&saved[0][0],SkyShader::ConstantCount);return call();
        }
        HRESULT result=call();
        d->SetPixelShader(ps);
        d->SetPixelShaderConstantF(SkyShader::FirstConstant,&saved[0][0],SkyShader::ConstantCount);
        if(SUCCEEDED(result))++CarbonLighting::skyDraws;
        return result;
    }
    template<class Call> HRESULT DrawSkyOverlay(IDirect3DDevice9* d,IDirect3DPixelShader9* ps,Call&& call){
        // The native pass runs first; only the recognized sky geometry is replayed.
        // Keep native depth/stencil tests and never write depth, stencil or alpha.
        struct State {D3DRENDERSTATETYPE type;DWORD saved,next;};
        State states[]{
            {D3DRS_ALPHABLENDENABLE,0,TRUE},{D3DRS_SRCBLEND,0,D3DBLEND_SRCALPHA},
            {D3DRS_DESTBLEND,0,D3DBLEND_INVSRCALPHA},{D3DRS_BLENDOP,0,D3DBLENDOP_ADD},
            {D3DRS_SEPARATEALPHABLENDENABLE,0,FALSE},{D3DRS_ALPHATESTENABLE,0,FALSE},
            {D3DRS_ZWRITEENABLE,0,FALSE},{D3DRS_ZFUNC,0,D3DCMP_LESSEQUAL},
            {D3DRS_STENCILWRITEMASK,0,0},{D3DRS_COLORWRITEENABLE,0,0}
        };
        for(auto& s:states)if(FAILED(d->GetRenderState(s.type,&s.saved)))return call();
        states[7].next=states[7].saved==D3DCMP_LESS?D3DCMP_LESSEQUAL:states[7].saved;
        states[9].next=states[9].saved&7u;
        if(!states[9].next)return call();
        float saved[SkyShader::ConstantCount][4]{};
        if(FAILED(d->GetPixelShaderConstantF(SkyShader::FirstConstant,&saved[0][0],SkyShader::ConstantCount)))return call();
        HRESULT result=call();
        if(FAILED(result))return result;
        bool ok=true;
        for(const auto& s:states)if(FAILED(d->SetRenderState(s.type,s.next))){ok=false;break;}
        if(ok)ok=SUCCEEDED(d->SetPixelShaderConstantF(SkyShader::FirstConstant,&skyConstants[0][0],SkyShader::ConstantCount))&&SUCCEEDED(d->SetPixelShader(daySky));
        if(ok&&SUCCEEDED(call()))++CarbonLighting::skyDraws;
        d->SetPixelShader(ps);
        d->SetPixelShaderConstantF(SkyShader::FirstConstant,&saved[0][0],SkyShader::ConstantCount);
        for(const auto& s:states)d->SetRenderState(s.type,s.saved);
        return result;
    }
    void PollPresetKeys(){
        DWORD foregroundProcess=0;
        HWND foreground=GetForegroundWindow();
        if(foreground)GetWindowThreadProcessId(foreground,&foregroundProcess);
        const bool active=foregroundProcess==GetCurrentProcessId()&&CarbonLighting::settings.testHotkeys;
        const int keys[]{'1','0'};
        for(unsigned i=0;i<2;++i){
            const bool down=(GetAsyncKeyState(keys[i])&0x8000)!=0;
            if(active&&down&&!keyDown[i]){
                CarbonLighting::SaveHour(DaylightMath::CyclePreset(CarbonLighting::ReadHour(),i==0));
            }
            keyDown[i]=down;
        }
    }
    template<class Shader> const Layout* LayoutFor(Shader* shader,uint64_t& identity){
        if(!shader)return nullptr;
        auto found=cache.find(shader);if(found!=cache.end()){identity=found->second.id;return &found->second.layout;}
        if(cache.size()>=512){for(auto& item:cache)item.first->Release();cache.clear();}
        Layout layout;UINT bytes=0;
        if(SUCCEEDED(shader->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=262144&&bytes%4==0){
            std::vector<DWORD> code(bytes/4);
            if(SUCCEEDED(shader->GetFunction(code.data(),&bytes))){
                if(bytes%4||bytes/4>code.size())return nullptr;
                code.resize(bytes/4);
                identity=ShaderIdentity::InstructionHash(code.data(),code.size());
                auto k=CarbonLighting::known.find(CarbonLighting::Hash(code.data(),code.size()));
                if(k!=CarbonLighting::known.end())layout=k->second;
                else {
                    auto j=CarbonLighting::instructions.find(ShaderIdentity::InstructionHash(code.data(),code.size()));
                    if(j!=CarbonLighting::instructions.end())layout=j->second;
                }
            }
        }
        shader->AddRef();return &cache.emplace(shader,CachedShader{std::move(layout),identity}).first->second.layout;
    }
public:
    DaylightRenderer(){CarbonLighting::Discover();CarbonLighting::Reload();const auto& s=CarbonLighting::settings;
        gameClock.Update(s.hour,CarbonLighting::hourRevision,s.automaticClock,s.gameTimeMultiplier,0u);
        CarbonLighting::liveHour=static_cast<float>(gameClock.hour);lastEnabled=s.enabled;
        transition.Reset(DaylightMath::ProfileWeights(s.enabled?CarbonLighting::liveHour:0.f));RefreshProfile();++CarbonLighting::devices;CarbonLighting::WriteStatus();}
    void ResetSky(){
        w2cTextures.Reset();
        environmentShadows.Reset();
        for(auto& p:bakedPrograms){p.source->Release();if(p.replacement)p.replacement->Release();}
        bakedPrograms.clear();
        for(auto& p:buildingPrograms){p.source->Release();if(p.replacement)p.replacement->Release();}
        buildingPrograms.clear();
        for(auto& p:headlightPrograms)if(p.second)p.second->Release();
        headlightPrograms.clear();
        for(auto& p:solarPrograms)if(p.second.shader)p.second.shader->Release();
        solarPrograms.clear();viewReady=false;worldViewAttempted=false;lastCarChecked=false;targetIdentity=nullptr;
        if(daySky)daySky->Release();
        if(checkedSky)checkedSky->Release();
        if(lowSkyVS)lowSkyVS->Release();
        if(lowSkyPS)lowSkyPS->Release();
        lowSkyVS=nullptr;lowSkyPS=nullptr;lowAttempted=false;
        daySky=nullptr;checkedSky=nullptr;checkedSkySupported=false;skyAttempted=false;skyOverlay=false;
    }
    void OnTarget(IDirect3DSurface9* target){if(target!=targetIdentity){targetIdentity=target;viewReady=false;worldViewAttempted=false;lastCarChecked=false;}}
    void OnTexture(DWORD stage,IDirect3DBaseTexture9* texture){if(CarbonLighting::w2cProfile&&CarbonLighting::w2cLightingReady)w2cTextures.Observe(stage,texture);}
    void OnPresent(){NativeFlares::Present();NativeRearLighting::Present();environmentShadows.Present();viewReady=false;worldViewAttempted=false;lastCarChecked=false;}
    ~DaylightRenderer(){NativeFlares::headWeight.store(1.f);NativeFlares::UpdateNativeHeadlights(1.f);NativeStreetLighting::level.store(1.f);NativeSunShadows::Update(nullptr,0.f);ResetSky();for(auto& item:cache)item.first->Release();}
    void Tick(){
        ULONGLONG now=GetTickCount64();
        if(CarbonLighting::w2cProfile){
            w2cGuard.Update(NativeGameFlow::Gameplay(),now);
            if(CarbonLighting::w2cShadowReady&&!w2cGuard.shadows)environmentShadows.UnloadTrack();
            if(w2cGuard.lighting&&!CarbonLighting::w2cLightingReady)++CarbonLighting::w2cReadyTransitions;
            CarbonLighting::w2cLightingReady=w2cGuard.lighting;CarbonLighting::w2cShadowReady=w2cGuard.shadows;
            if(w2cGuard.lighting&&CarbonLighting::w2cInstallNative&&!CarbonLighting::w2cNativeInstalled){
                CarbonLighting::w2cNativeInstalled=true;
                NativeFlares::Install();NativeSunShadows::Install();NativeStreetLighting::Install();NativeProjectedHeadlights::Install();
            }
            NativeRearLighting::runtimeAllowed=CarbonLighting::w2cLightingReady;
        }
        if(!lastRead||now-lastRead>=500){CarbonLighting::Reload();lastRead=now;}
        const float dt=last?std::min(.1f,float(now-last)*.001f):0.f;last=now;
        const auto& s=CarbonLighting::settings;
        PollPresetKeys();
        const uint32_t gameTicks=worldClock.Sample();
        const bool changed=gameClock.Update(s.hour,CarbonLighting::hourRevision,s.enabled&&s.automaticClock,s.gameTimeMultiplier,gameTicks);
        CarbonLighting::liveHour=static_cast<float>(gameClock.hour);
        transition.Follow(DaylightMath::ProfileWeights(s.enabled?CarbonLighting::liveHour:0.f),s.seconds,dt,changed||lastEnabled!=s.enabled);
        lastEnabled=s.enabled;
        RefreshProfile();
        ++CarbonLighting::ticks;
        if(CarbonLighting::diagnostic&&(!lastStatus||now-lastStatus>=1000)){
            lastStatus=now;CarbonLighting::reportedHour=CarbonLighting::liveHour;CarbonLighting::reportedWeight=weight;
            CarbonLighting::WriteStatus();
        }
    }
    template<class Call> HRESULT DrawWorldPrimitive(IDirect3DDevice9* d,D3DPRIMITIVETYPE type,UINT count,Call&& original,const EnvironmentShadows::IndexedDraw* indexed=nullptr){
        auto shaded=[&](auto&& draw){return Draw(d,draw);};
        const auto& options=CarbonLighting::settings.environment;
        if(CarbonLighting::w2cProfile&&(!CarbonLighting::w2cShadowReady||!NativeGameFlow::Gameplay()))return shaded(original);
        if(!options.enabled||weight<=0.f)return shaded(original);
        IDirect3DVertexShader9* vs=nullptr;
        if(FAILED(d->GetVertexShader(&vs))||!vs)return shaded(original);
        uint64_t id=0;LayoutFor(vs,id);vs->Release();
        const auto shape=EnvironmentShadowShader::Identify(id);
        int sampler=-1;
        DWORD alpha=0;
        if(options.foliage&&shape!=SolarLighting::Shape::None&&
           SUCCEEDED(d->GetRenderState(D3DRS_ALPHATESTENABLE,&alpha))&&alpha){
            IDirect3DPixelShader9* ps=nullptr;
            if(SUCCEEDED(d->GetPixelShader(&ps))&&ps){
                uint64_t pixelId=0;LayoutFor(ps,pixelId);ps->Release();
                const auto found=CarbonLighting::shadowDiffuseSamplers.find(pixelId);
                if(found!=CarbonLighting::shadowDiffuseSamplers.end()&&found->second&&!(found->second&(found->second-1)))
                    for(unsigned i=0;i<16;++i)if(found->second&(1u<<i)){sampler=static_cast<int>(i);break;}
            }
        }
        return environmentShadows.Draw(d,shape,type,count,weight,skyConstants[2],options,sampler,original,shaded,indexed);
    }
    HRESULT DrawIndexed(IDirect3DDevice9* d,D3DPRIMITIVETYPE type,INT base,UINT min,UINT num,UINT start,UINT count){
        const EnvironmentShadows::IndexedDraw indexed{base,min,num,start};
        return DrawWorldPrimitive(d,type,count,[&](){return d->DrawIndexedPrimitive(type,base,min,num,start,count);},&indexed);
    }
    template<class Call> HRESULT Draw(IDirect3DDevice9* d,Call&& call){
        ++CarbonLighting::drawCalls;
        if(CarbonLighting::w2cProfile&&(!CarbonLighting::w2cLightingReady||!NativeGameFlow::Gameplay())){++CarbonLighting::w2cBypassedDraws;return call();}
        if(CarbonLighting::known.empty())return call();
        using namespace CarbonLighting;
        W2CLightTextures::Filter::Scope lightMask(w2cTextures,d,
            w2cProfile&&settings.enabled&&NativeFlares::worldWeight.load()<=0.001f,
            w2cProfile&&settings.enabled&&NativeFlares::headWeight.load()<=0.001f);
        if(weight<=0.f){
            if(!settings.enabled||!settings.buildingLights||buildingSamplers.empty())return call();
            IDirect3DPixelShader9* ps=nullptr;
            if(FAILED(d->GetPixelShader(&ps))||!ps)return call();
            uint64_t id=0;LayoutFor(ps,id);
            auto result=DrawBuilding(d,id,call);ps->Release();return result;
        }
        IDirect3DVertexShader9* vs=nullptr;IDirect3DPixelShader9* ps=nullptr;
        d->GetVertexShader(&vs);d->GetPixelShader(&ps);
        struct Saved {bool vertex;UINT reg;float original[4];};
        Saved saved[16]{};size_t used=0;
        const bool gameplay=NativeGameFlow::Gameplay();
        float savedHarmonics[40]{};
        bool harmonicOverride=false;
        auto apply=[&](const Layout* layout,bool vertex){
            if(!layout)return;
            for(const auto& b:*layout){
                if(b.category==Category::Visual&&!settings.visual)continue;
                if(b.category==Category::Car&&b.field==Field::Fog)continue;
                if(b.field==Field::HarmonicAmbient&&(!gameplay||!settings.vehicleLighting||settings.gameAmbientFloor<=0.f))continue;
                if(b.field==Field::HarmonicAmbient&&vertex&&w2cProfile&&w2cVehicleFill>0.f&&NativeFlares::worldWeight.load()<1.f){
                    const float amount=w2cVehicleFill*(1.f-NativeFlares::worldWeight.load());
                    if(!harmonicOverride&&SUCCEEDED(d->GetVertexShaderConstantF(0,savedHarmonics,10))){
                        float next[40];memcpy(next,savedHarmonics,sizeof(next));
                        if(W2CVehicleFill::Blend(next,settings.gameAmbientFloor,amount)&&SUCCEEDED(d->SetVertexShaderConstantF(0,next,10))){
                            harmonicOverride=true;++w2cVehicleFillDraws;continue;
                        }
                    }
                }
                if(b.category==Category::Car&&(b.field==Field::DiffuseMin||b.field==Field::DiffuseRange)&&!settings.vehicleLighting)continue;
                if((b.field==Field::EnvMin||b.field==Field::EnvRange)&&!settings.reflections)continue;
                if((b.field==Field::SpecMin||b.field==Field::SpecRange||b.field==Field::SpecPower)&&!settings.vehicleSpecular)continue;
                if(b.field==Field::RoadReflection&&!settings.roadLighting)continue;
                if(used>=16)break;
                Saved value{};value.vertex=vertex;value.reg=b.reg;
                HRESULT hr=vertex?d->GetVertexShaderConstantF(b.reg,value.original,1):d->GetPixelShaderConstantF(b.reg,value.original,1);
                if(FAILED(hr)||!std::all_of(value.original,value.original+4,[](float f){return std::isfinite(f);}))continue;
                float next[4];memcpy(next,value.original,16);
                const auto& s=profile;
                if(b.field==Field::RoadReflection){
                    next[0]*=DaylightMath::Mix(1.f,settings.roadReflection,weight);
                }else if(b.field==Field::PowerBrightness){
                    if(b.category==Category::World)next[0]=DaylightMath::Mix(next[0],s.worldPower,weight);
                    next[1]=DaylightMath::Mix(next[1],b.category==Category::Sky?s.skyBrightness:s.worldBrightness,weight);
                }else if(b.category==Category::Visual){
                    const float scale=b.field==Field::Bloom?s.bloom:b.field==Field::MiddleGray?s.middleGray:s.brightPass;
                    next[0]=DaylightMath::Mix(next[0],next[0]*scale,weight);
                }else if(b.category==Category::Car){
                    if(b.field==Field::HarmonicAmbient){
                        DaylightMath::GameplayAmbient(next,settings.gameAmbientFloor,weight);
                    }else if(b.field==Field::SpecPower){
                        // cvPowers.y is used as the specular exponent in the native car effects.
                        // Preserve all other packed material values, including environment powers.
                        if(next[1]>0.f)next[1]*=DaylightMath::Mix(1.f,s.vehicleSpecPower,weight);
                    }else{
                        const float scale=b.field==Field::EnvMin?s.vehicleReflectionMin:b.field==Field::EnvRange?s.vehicleReflection:
                            (b.field==Field::SpecMin||b.field==Field::SpecRange)?s.vehicleSpecular:
                            b.field==Field::DiffuseMin?s.vehicleAmbient:s.vehicleDiffuse;
                        if(b.field==Field::DiffuseMin||b.field==Field::DiffuseRange)
                            DaylightMath::DayVehicleRGB(next,scale*(gameplay?settings.gameDiffuseBoost:1.f),b.field==Field::DiffuseMin?settings.vehicleAmbientLift:settings.vehicleDiffuseLift,weight);
                        else DaylightMath::ScaleVehicleRGB(next,scale,weight);
                    }
                }else{
                    const float* rgb=b.field==Field::Fog?(b.category==Category::Sky?s.sky:s.fog):b.field==Field::DiffuseMin?s.carMin:s.carRange;
                    for(int i=0;i<3;++i)next[i]=DaylightMath::Mix(next[i],rgb[i],weight);
                }
                if(memcmp(next,value.original,sizeof(next))==0)continue;
                hr=vertex?d->SetVertexShaderConstantF(b.reg,next,1):d->SetPixelShaderConstantF(b.reg,next,1);
                if(SUCCEEDED(hr))saved[used++]=value;
            }
        };
        uint64_t vertexId=0,pixelId=0;
        if(vs)apply(LayoutFor(vs,vertexId),true);
        if(ps){
            const auto* layout=LayoutFor(ps,pixelId);
            apply(layout,false);
        }
        if(used){++matchedDraws;updatedRegisters+=static_cast<unsigned>(used);}
        const bool high=pixelId==SkyShader::NativeHash;
        const bool low=vertexId==SkyShader::LowVertexHash&&pixelId==SkyShader::LowPixelHash;
        if(high)++highSkyMatches;
        if(low)++lowSkyMatches;
        if(high&&vertexId==SolarLighting::SkyVertex&&settings.solar)CaptureSolarView(d);
        auto drawWorld=[&](){auto baked=[&](){return DrawBaked(d,vertexId,call);};auto draw=[&](){return vs?DrawSolar(d,vs,vertexId,baked):baked();};return DrawBuilding(d,pixelId,draw);};
        HRESULT result=high?DrawSky(d,ps,call):low?DrawLowSky(d,vs,ps,call):ps?DrawHeadlight(d,ps,pixelId,drawWorld):drawWorld();
        while(used){const auto& b=saved[--used];if(b.vertex)d->SetVertexShaderConstantF(b.reg,b.original,1);else d->SetPixelShaderConstantF(b.reg,b.original,1);}
        if(harmonicOverride)d->SetVertexShaderConstantF(0,savedHarmonics,10);
        if(ps)ps->Release();
        if(vs)vs->Release();
        return result;
    }
};
