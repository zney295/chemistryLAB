"""Read-only project and ABI checks. No Unreal SDK required."""
import json
from pathlib import Path
import re
import subprocess
import shutil

root = Path(__file__).resolve().parent
module = root / "Source/ChemistryLabUE5"
core = root.parent / "ChemSimCore"
def read(path):
    return path.read_text(encoding="utf-8-sig")

project = json.loads(read(root / "ChemistryLabUE5.uproject"))
assert project["EngineAssociation"] == "5.9"
assert project["Modules"][0]["Name"] == module.name
for suffix in ("", "Editor"):
    target = read(root / f"Source/ChemistryLabUE5{suffix}.Target.cs")
    assert re.search(r"EngineIncludeOrderVersion\.(Unreal5_9|Latest)\b", target)
    assert "BuildSettingsVersion.Latest" in target and "Cpp20" in target
print("PASS project JSON and targets")

sections = {}
for file in ("Engine", "Input", "Game", "Scalability"):
    current = None
    for line in read(root / f"Config/Default{file}.ini").splitlines():
        line = line.strip()
        if not line or line.startswith(";"):
            continue
        if re.fullmatch(r"\[[^\[\]]+\]", line):
            assert line not in sections, line
            current = sections[line] = {}
            continue
        assert current is not None and "=" in line, line
        key, value = line.split("=", 1)
        assert re.fullmatch(r"[+\-]?[\w.]+", key) and (value or key == "ManualIPAddress"), line
        assert key.startswith("+") or key not in current, key
        assert value.count("(") == value.count(")") and value.count('"') % 2 == 0
        if key.startswith("r."):
            assert re.fullmatch(r"True|False|-?\d+(\.\d+)?", value), line
        current.setdefault(key, []).append(value)
assert sections["[SystemSettings]"]["r.Streaming.PoolSize"] == ["1500"]
# UE 5.9 rejects non-scalability CVars in quality sections.
tiers = "".join(read(module / "Private/LabScalabilitySubsystem.cpp").split())
for key, low in (("r.DynamicGlobalIlluminationMethod", 0), ("r.ReflectionMethod", 2),
                 ("r.Shadow.Virtual.Enable", 0)):
    assert f'LabSetCVar(TEXT("{key}"),Level>=2?1:{low});' in tiers
tier_header = "".join(read(module/"Public/LabScalabilitySubsystem.h").split())
assert "Percent[]={60,67,85,100}" in tier_header and "Percent[FMath::Clamp(Level,0,3)]" in tier_header
assert "SetResolutionPercent(DefaultScale(Level))" in tiers
assert "ULabScalabilitySubsystem::DefaultScale(Level)" in read(module/"Private/LabSettingsView.cpp")
assert 'LabSetCVar(TEXT("r.ScreenPercentage"),ResolutionPercent)' in tiers
for i in range(4):
    assert sections[f"[GlobalIlluminationQuality@{i}]"]["r.Lumen.DiffuseIndirect.Allow"] == [str(int(i >= 2))]
    assert sections[f"[ReflectionQuality@{i}]"]["r.SSR.Quality"] == [str(i + 1)]
assert set(sections["[/Script/UnrealEd.ProjectPackagingSettings]"]["+CulturesToStage"]) == set(
    "en vi zh-Hans ja ko de fr es pt-BR ru pl tr".split())
print("PASS 4 INIs,", len(sections), "sections, 4 tiers, 12 cultures")

headers = {h.name: h for h in module.rglob("*.h")}
sources = {p.name: p for p in module.rglob("*.cpp")}
for p in [*headers.values(), *sources.values(), root / "Shaders/LabBeerLambertRefraction.ush"]:
    code = read(p)
    stack = []
    code = re.sub(r"'[^']'", '', code)
    for token in re.findall(r"[(){}\[\]]", re.sub(r'//.*|"(?:\\.|[^"\\])*"', '', code)):
        if token in "([{":
            stack.append(token)
        else:
            assert stack.pop() == {")":"(", "]":"[", "}":"{"}[token], p
    assert not stack, p
    includes = re.findall(r'^#include\s+["<]([^">]+)[">]', code, re.M)
    assert len(includes) == code.count("#include"), p
    for inc in includes:
        if inc.startswith("Lab") and not inc.endswith(".generated.h"):
            assert inc in headers, inc
    if p.suffix == ".h":
        assert "#pragma once" in code
        if "UCLASS(" in code:
            assert includes[-1] == p.stem + ".generated.h" and p.stem+".cpp" in sources
        else:
            assert any(p.name in read(src) for src in sources.values())
    if p.suffix == ".cpp" and p.stem != module.name:
        assert includes[0] == ("LabDirectToolActor.h" if p.stem=="LabPourStream" else
                               "LabVesselActor.h" if p.stem=="LabVesselSurface" else "LabChemistCharacter.h" if p.stem in ("LabChemistAutomation","LabNeonReview","LabRCReview","LabPhase4Automation","LabChemistInput",
                                  "LabChemistCamera","LabChemistInteraction","LabContactAudit","LabWorkReview") else "LabSimSubsystem.h" if p.stem in ("LabProfile","LabEntitlements","LabProgress","LabAnalysisSubsystem","LabReflectionBuild") else
                               "LabMenuOverlay.h" if p.stem in ("LabTitleScreen","LabModeSelectView","LabSettingsView","LabShopView",
                                                                 "LabCareerView","LabAnalysisView","LabDispatchView","LabCabinetView","LabJournalView","LabTutorialView") else p.stem + ".h"), p
for audit in ("LabNeonReview.cpp","LabContactAudit.cpp"):
    review = read(sources[audit]).strip()
    assert review.startswith('#include "LabChemistCharacter.h"\n#if WITH_EDITOR\n') and review.endswith("#endif")
print("PASS local include pairs and delimiters,", len(headers), "headers,", len(sources), "sources, 1 USH")

abi = read(core / "include/chemsim/chemsim_c_api.h")
bridge = read(sources["LabSimSubsystem.cpp"])
def functions(code):
    return set(re.findall(r"\b(chemsim_\w+)\s*\(", code))
consumers = functions(bridge) | functions(read(sources["LabProgress.cpp"])) | functions(read(sources["LabAnalysisSubsystem.cpp"]))
# Existing C clients can prepare an isolated assay. UE always checks career
# eligibility with chemsim_career_start before preparing a playable sample.
simulation_only = {"chemsim_contract_setup_vessel"}
assert functions(abi) == consumers | simulation_only and len(consumers) == 56
v3 = {"chemsim_vessel_set_conditions", "chemsim_vessel_get_conditions", "chemsim_vessel_get_ir_spectrum",
      "chemsim_vessel_run_tlc", "chemsim_vessel_extract_lle", "chemsim_vessel_distill_step",
      "chemsim_organic_perceive_smiles_json_utf8"}
assert v3 <= functions(bridge) & functions(read(core / "tests/abi.c"))
assert "LAB_CHEMSIM_V3_PASS" in read(sources["LabProgress.cpp"])
assert "sizeof(ChemVesselVisualSnapshot)==160" in read(core / "tests/abi.c")
assert "chemsim_endless_reveal" in consumers & functions(read(core / "tests/abi.c"))
assert {"chemsim_vessel_set_sealed", "chemsim_gas_collect_step", "chemsim_gas_test_splint"} <= consumers
assert not simulation_only & consumers
assert simulation_only <= functions(read(core / "tests/abi.c"))
body = re.search(r"struct ChemVesselVisualSnapshot\s*\{([^}]+)", abi)[1]
fields = set(re.findall(r"\b[a-z]\w*", body)) - {"double", "float", "int32_t"}
assert fields == set(re.findall(r"\bV\.(\w+)", bridge)) and len(fields) == 22
print("PASS ABI names, 57 functions (56 UE calls and 1 C99 setup), 22 fields, 7 v3 C99 and UE bindings")

def clang(code):
    for variant in ("0","1") if "LAB_DEMO_BUILD" in code else ("0",):
        compile_variant(code,variant)

def compile_variant(code,variant):
    subprocess.run([shutil.which("clang++") or "clang++.exe", "-std=c++20", "-fsyntax-only", "-Wall", "-Werror",
                    "-DLAB_DEMO_BUILD="+variant,
                    "-I", str(core/"include"), "-I", str(module/"Private"), "-x", "c++", "-"],
                   input=code.encode(), check=True)

tests = '''#include "LabTypography.h"
#include <cassert>
int main() {
    static_assert(LabTypography::Format("2H2 + O2 -> 2H2O")=="2H₂ + O₂ → 2H₂O");
    static_assert(LabTypography::Format("Pb2+ + 2I- -> PbI2")=="Pb²⁺ + 2I⁻ → PbI₂");
    static_assert(LabTypography::Format("Cu2+ + NH4+ + SO4(2-)")=="Cu²⁺ + NH₄⁺ + SO₄²⁻");
    static_assert(LabTypography::Format("Cu^2+ + H2O")=="Cu²⁺ + H₂O");
    static_assert(LabTypography::Format("Ca2+ + CO3(2-) -> CaCO3(s)")=="Ca²⁺ + CO₃²⁻ → CaCO₃<phase>(s)</>");
    static_assert(LabTypography::Format("Fe^{3+} <=> Fe^3+")=="Fe³⁺ ⇌ Fe³⁺");
}'''
clang(tests)
print("PASS clang++ C++20 formatter syntax and static assertions")

# Evaluate the actual gain and debounce code. Replace the audio device, clock
# and sound assets with deterministic probes so this also runs on a silent CI host.
sim_header = read(headers["LabSimSubsystem.h"])
ui_styles = read(sources["LabUiStyles.cpp"])
sound_enum = re.search(r"enum class ELabUiSound\s*:[^{]+{[^}]+};", sim_header)[0]
sound_names = re.findall(r"\w+", sound_enum.split("{")[1])
init = ui_styles.split("void ULabSimSubsystem::InitUiAudio()")[1].split("void ULabSimSubsystem::UiSound")[0]
assert re.findall(r'TEXT\("(\w+)"\)', init) == sound_names and len(sound_names) == 7
master = re.search(r"float GetMasterVolume\(\) const\s*{[^}]+}", sim_header)[0]
play = re.search(r"void ULabSimSubsystem::UiSound\(.*?\n}", ui_styles, re.S)[0]
clang(r'''
using int32 = int;
using uint8 = unsigned char;
struct FPlatformTime { static constexpr double Seconds() { return 1.; } };
struct FMath { static constexpr float FRandRange(float,float) { return 1.f; } };
struct UGameplayStatics {
    template<class T> static constexpr void PlaySound2D(T* t,int clip,float gain,float) {
        t->Calls++; t->Clip=clip; t->Gain=gain;
    }
};
''' + sound_enum + r'''
struct Probe {
    struct { float MasterVolume=.5f, UiVolume=.5f; int MutedChannels=0; } Profile;
    struct {
        constexpr bool IsValidIndex(int i) const { return i>=0 && i<7; }
        constexpr int operator[](int i) const { return i+1; }
    } UiSounds;
    int ActiveHazards=0, Calls=0, Clip=0;
    float Gain=0;
    double LastUiSound=-1;
    constexpr Probe* GetGameInstance() { return this; }
    constexpr ''' + master + "\n    constexpr " + play.replace("ULabSimSubsystem::", "") + r'''
};
static_assert([]{
    for (int mask=0; mask<32; ++mask) for (int i=0; i<7; ++i) for (int risk=0; risk<=1; ++risk) {
        Probe p;
        p.Profile.MutedChannels=mask;
        p.ActiveHazards=risk;
        p.UiSound(ELabUiSound(i));
        if (mask & 9) { if (p.Calls) return false; }
        else if (p.Calls!=1 || p.Clip!=i+1 || p.Gain!=.0625f*(risk ? .18f : .76f)) return false;
    }
    Probe p;
    p.Profile.UiVolume=0;
    p.UiSound(ELabUiSound::Click);
    if (p.Calls) return false;
    p.Profile.UiVolume=1;
    p.LastUiSound=.95;
    p.UiSound(ELabUiSound::Click);
    if (p.Calls) return false;
    p.LastUiSound=.93;
    p.UiSound(ELabUiSound::Click);
    p.UiSound(ELabUiSound::Click);
    p.UiSound(ELabUiSound::Achievement);
    return p.Calls==2 && p.Clip==int(ELabUiSound::Achievement)+1;
}());
''')
print("PASS UI sound gain, 7 clips x 32 mute masks x 2 hazard states, click debounce")
# Exercise the in-game one-shot, loop, perceptual curve and 5-channel mute paths.
audio = read(headers["LabAudio.h"])
audio = audio[audio.index("namespace LabAudio"):].replace("inline void", "constexpr void").replace("inline float", "constexpr float")
getters = "\n".join("constexpr "+re.search(r"float Get"+channel+r"Volume\(\) const\s*{[^}]+}",sim_header)[0]
                    for channel in ("Master","Sfx","Ambience","Music"))
vessel_mix = re.search(r"const float Gain = .*?LabAudio::Loop\(Alarm,.*?\);",read(sources["LabVesselActor.cpp"]),re.S)[0]
tool_mix = re.search(r"const float Gain = [^;]+;",read(sources["LabDirectToolActor.cpp"]))[0]
assert read(sources["LabDirectToolActor.cpp"]).count("LabAudio::Loop(Continuous,Gain);")==2
assert "BGM_Lobby" in read(sources["LabChemistCharacter.cpp"]) and "BGM_LabCalm" in read(sources["LabChemistCharacter.cpp"]) and "BGM_LabTension" in read(sources["LabChemistCharacter.cpp"])
clang(r'''
#include <string_view>
#define TEXT(x) x
using TCHAR=char;
struct USoundWave {};
struct ULabSimSubsystem {
    struct { float MasterVolume=.5f, SfxVolume=.75f, AmbienceVolume=.25f, MusicVolume=.5f; int MutedChannels=0; } Profile;
    int ActiveHazards=0;
    template<class T> constexpr T* GetSubsystem() { return this; }
''' + getters + r'''
};
struct AActor {
    ULabSimSubsystem State;
    float Heard=0, Pitch=0;
    USoundWave Wave;
    constexpr auto* GetGameInstance(){return &State;}
    constexpr int GetActorLocation(){return 0;}
};
struct UGameplayStatics {
    static constexpr void PlaySoundAtLocation(AActor* a,USoundWave*,int,float gain,float pitch=1.f){a->Heard=gain; a->Pitch=pitch;}
};
struct FCString {
    static constexpr const char* Strstr(const char* path,const char* token){
        return std::string_view(path).find(token)!=std::string_view::npos ? path : nullptr;
    }
};
struct FMath {
    static constexpr float Clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
    static constexpr float Max(float a,float b){return a>b?a:b;}
    static constexpr float Lerp(float a,float b,float t){return a+(b-a)*t;}
    static constexpr float Exp(float x){return 1.f+x;}
    static constexpr float FRandRange(float,float){return 1.f;}
};
inline USoundWave wave;
template<class T> constexpr T* LoadObject(void*,const char*) {return &wave;}
struct UAudioComponent {
    bool Live=true, bIsUISound=false, bAllowSpatialization=true, bAutoDestroy=true;
    float Volume=1;
    constexpr auto* GetSound(){return &wave;}
    constexpr void SetSound(USoundWave*){}
    constexpr void Play(){Live=true;}
    constexpr void Stop(){Live=false;}
    constexpr bool IsPlaying(){return Live;}
    constexpr void SetVolumeMultiplier(float gain){Volume=gain;}
    constexpr float level()const{return Live ? Volume : 0;}
};
''' + audio + r'''
static_assert([]{
    for(int mask=0;mask<32;++mask) for(int risk=0;risk<=1;++risk)
    for(float IncidentAlarmSeconds : {0.f,2.f}) {
        AActor Owner;
        auto* Sim=&Owner.State;
        Sim->Profile.MutedChannels=mask;
        Sim->ActiveHazards=risk;
        struct { int HazardFlags; float BubbleRateHz=35,TemperatureC=98; } Visual{risk};
        UAudioComponent A,B,C,D,E,M;
        auto *Ambience=&A,*Fizz=&B,*Boil=&C,*Alarm=&D,*Continuous=&E,*Music=&M;
        for(float master : {.5f,0.f,1.f}) {
            Sim->Profile.MasterVolume=master;
            const float m2=(mask&1)?0:master*master;
            const float lab=(mask&3)?0:m2*(.75f*.75f);
            const float room=(mask&5)?0:m2*(.25f*.25f);
            const float mus=(mask&17)?0:m2*(.5f*.5f);
            const float base=lab*(risk?.38f:.78f);
            LabAudio::Loop(Ambience,room*(risk?.24f:.82f));
            LabAudio::Loop(Music,mus*(risk?.26f:1.f)*.52f);
            { ''' + vessel_mix + r''' }
            { ''' + tool_mix + r''' LabAudio::Loop(Continuous,Gain); }
            auto near=[](float a,float b){ return (a>b?a-b:b-a)<1e-5f; };
            if(!near(A.level(),room*(risk?.24f:.82f)) || !near(B.level(),(risk?.38f:.8f)*lab*.6f) ||
               !near(C.level(),(risk?.14f:.36f)*lab) || !near(D.level(),((risk || IncidentAlarmSeconds>0)?lab:0)) ||
               !near(E.level(),base) || !near(M.level(),mus*(risk?.26f:1.f)*.52f)) return false;
            Owner.Heard=0;
            LabAudio::Play(&Owner,"SFX_CapUnscrew");
            if(!near(Owner.Heard,base)) return false;
            Owner.Heard=0;
            LabAudio::Play(&Owner,"SFX_PhBeep");
            if(!near(Owner.Heard,base*.6f)) return false;
        }
    }
    return true;
}());
''')
assert not any('LabAudio::Play(this,TEXT("/Game/Audio/SFX_HazardAlarm' in read(p) for p in sources.values())
print("PASS ambience, music, lab, alarm and live loops x 32 mute masks x 2 hazard states x 2 incident states x 3 master levels")
# Compile real implementation with a narrow mock of UE types.
mock = """
#include <cstdint>
#include <initializer_list>
#define LAB_NATIVE 1
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define TObjectPtr TMockPtr
template<class T> struct TMockPtr {};
template<class T> struct TSharedPtr { void Reset(); };
#define UFUNCTION(...)
#define CHEMISTRYLABUE5_API
#define GENERATED_BODY()
#define TEXT(x) x
#define UE_LOG(...)
#define INDEX_NONE -1
#define MoveTemp(x) x
#define TCHAR_TO_UTF8(x) x
#define UTF8_TO_TCHAR(x) x
struct FSubsystemCollectionBase;
struct FName {};
struct FKey {};
template<class K,class V> struct TPair {};
struct FVector2f {};
using uint64=uint64_t;
using uint32=uint32_t;
class UWorld;
template<class T> struct TSet { bool Contains(const T&) const; };
using int32 = int32_t;
using uint8 = uint8_t;
using TCHAR = char;
enum class ESearchCase { CaseSensitive };
struct FString {
    FString(const char* = "");
    const char* operator*() const;
    FString operator/(const char*) const;
    FString TrimStartAndEnd() const;
    FString& operator+=(const char*);
    bool EndsWith(const char*) const;
    bool Equals(FString, ESearchCase) const;
    bool IsEmpty() const;
    void Empty(); bool operator==(const FString&) const; bool operator!=(const FString&) const;
};
struct FPaths { static bool FileExists(FString); static FString LaunchDir(); static FString ConvertRelativePathToFull(FString); static FString ProjectDir(); static FString ProjectContentDir(); };
struct FFileHelper { static bool LoadFileToString(FString&,const char*); };
struct FLinearColor { static FLinearColor Black; FLinearColor(float,float,float); };
struct UGameInstanceSubsystem { virtual void Deinitialize(); virtual void Initialize(FSubsystemCollectionBase&); };
using Super = UGameInstanceSubsystem;
template<class T> struct TArray { void Reset(); void SetNumZeroed(int); T* GetData(); int Num(); void Add(T); bool Contains(T); T* begin(); T* end(); };
template<class K,class V> struct TMap {
    struct Pair { K Key; V Value; };
    Pair* begin() const; Pair* end() const;
    V& FindOrAdd(K);
    void Add(K,V); V FindRef(K) const; void Remove(K); void GetKeys(TArray<K>&); bool Contains(K) const;
};
"""
decl = re.sub(r"^#.*", "", read(headers["LabSimSubsystem.h"]), flags=re.M)
unit = mock + decl + bridge.replace('#include "LabSimSubsystem.h"', "").replace('#include "Misc/FileHelper.h"', "")
clang(unit)
clang("#define UE_BUILD_SHIPPING 1\n"+unit)
clang(unit.replace("#define LAB_NATIVE 1", "#define LAB_NATIVE 0"))
print("PASS clang++ C++20 native and disabled subsystem with UE stubs and actual chemsim_c_api.h")
for name in ("LabLocalizationSubsystem", "LabStationActor", "LabMenuOverlay", "LabHUD", "LabHudOverlay",
             "LabChemistCharacter", "LabHandIKSolverComponent", "LabDirectToolActor", "LabVesselActor"):
    assert name+".h" in headers and name+".cpp" in sources, name
hud = read(sources["LabHUD.cpp"])
assert "AddViewportWidgetContent" in hud and "RemoveViewportWidgetContent" in hud
assert "GetMediumFont" not in hud and "DrawText(" not in hud
assert "LabFont::Get" in read(sources["LabHudOverlay.cpp"])
assert "FCoreStyle::GetDefaultFontStyle" in read(headers["LabFont.h"])
assert "0x2070" in read(headers["LabFont.h"])
print("PASS Slate HUD file pairs, viewport hooks and font checks")
profile = read(sources["LabProfile.cpp"])
assert all(token in profile for token in ("LabUserProfile.json", "ULabSimSubsystem::LoadProfile(", "ULabSimSubsystem::SaveProfile("))
print("PASS profile filename and load/save entry points")
pack = sections["[/Script/UnrealEd.ProjectPackagingSettings]"]
assert '(Path="Data")' in pack["+DirectoriesToAlwaysStageAsUFS"]
maps = sections["[/Script/EngineSettings.GameMapsSettings]"]
for key in ("GameDefaultMap","EditorStartupMap"):
    assert maps[key][0].split(".")[0] == "/Game/Maps/L_ChemistryLab"
translations = json.loads(read(root/"Content/Data/localization.json"))
assert set(translations) == set(pack["+CulturesToStage"])
realism_keys = {
    "FunnelMounted", "FunnelRemoved", "FunnelSpillWarn", "AlcoholLamp", "LampSnuffed",
    "LampLit", "TestTubeClamp", "TubeClamped", "GasStopperSealed", "GasWaterDisp",
    "GasUpwardAir", "GasDownwardAir", "GasWaterAbsorbed", "GasWrongDensity",
}
interaction_keys = {"CapOpened", "CapClosed", "BuretteDose", "ScoopAction", "SpoonEmpty", "SpoonPour", "DropAction", "BuretteTool",
                    "DrawerPull", "DrawerPush", "InspectShow", "InspectHide", "IndicatorChange",
                    "FreeDrop", "LiftEmpty", "GlassImpact", "RestoreGlass", "SelectAction", "SampleTongs"}
interaction_keys.update({"GasVented","LevelBadge","XpBadge","Dye0",*(f"Tip{i}" for i in range(1,9))})
interaction_keys.update({"AlkaliJar", "ReturnStock", "ReturnAll", "ReturnedStock", "TrayHelp", "TrayBusy",
                         "OnTray", "AimLabel", "ApproachBench", "SourceReady", "ChooseSource",
                         "ClearWorktop", "ClearSource", "AimVessel"})
assert len(translations["en"]) == 551 and (realism_keys | interaction_keys | {"Music"}) <= translations["en"].keys()
for lang, table in translations.items():
    assert len({table[f"Tip{i}"] for i in range(1,9)})==8 and table["Dye0"]!=table["Off"], lang
    assert table.keys() == translations["en"].keys() and table, lang
    assert all(not set("?□�").intersection(table[key]) for key in realism_keys | interaction_keys), lang
    assert all(part.strip() for part in table["GasStopperSealed"].partition(" · ")), lang
    assert {f"Lesson{i}" for i in range(20)} | {f"Goal{i}" for i in range(5)} <= table.keys(), lang
    assert all(isinstance(v,str) and v.strip() for v in table.values()), lang
ui = "\n".join(read(p) for p in sources.values())
keys = set(re.findall(r'(?:Tr|Status)\(TEXT\("([^"]+)"\)', ui))
keys.update(re.findall(r'(?:Choice|Group|Row)\(TEXT\("([^"]+)"\)', read(sources["LabSettingsView.cpp"]) + read(sources["LabTitleScreen.cpp"])))
keys.update({"Access", "Fullscreen", "Windowed", "Borderless", "Mute", "Unmute", "Audio",
             "Keys", "Motion", "MotionInfo", "Defaults", "MoveGroup", "LabActions", "SystemKeys", "JobsDone"})
assert keys <= translations["en"].keys(), keys - translations["en"].keys()
for dep in ("Slate","SlateCore","Json","JsonUtilities"):
    assert f'"{dep}"' in read(module/"ChemistryLabUE5.Build.cs")
print("PASS maps, dependencies and staged localization", len(translations["en"]), "keys per language")
assert 'TEXT("  ?  ")' not in ui and "\ufffd" not in ui
for lang, table in translations.items():
    assert all("\ufffd" not in text and "□" not in text and " ? " not in text for text in table.values()), lang
    assert {"Enlarge","Basics","LabTour","KitReady","RetryTask","PickUp","ZoomHint","Contracts","Target","BestScore","ForensicIntro","SynthesisIntro","ActiveTask","Health","Evacuation","Rainbow","Mirror","Stock","Insufficient","Reagents","Equipment","Cold","Rain","Foam","Sodium","Potassium","Precision","Career","Shop","Journal","Achievements","SaveError","Respirator","Guide","Safe","Menu"} <= table.keys()
for name in ("contracts.json", "reagents.json", "species.json", "equilibria.json",
             "redox_half_reactions.json", "reactions_unified.json", "organic.json"):
    assert (core/"data"/name).read_bytes() == (root/"ChemSimData"/name).read_bytes() == (root/"Content/Data"/name).read_bytes(), name
    if name in ("species.json", "reactions_unified.json"):
        for row in json.loads(read(core/"data"/name)):
            assert not re.search(r"[?\uFFFD\u25A1]", row.get("equation", "") + row.get("label", "")), row["id"]
for contract in json.loads(read(core/"data/contracts.json")):
    assert contract["id"] in translations["en"], contract["id"]
print("PASS synchronized data, Career labels and HUD separators")

feel_exe = root / "Saved/lab_feel_verify.exe"
feel_exe.parent.mkdir(parents=True, exist_ok=True)
feel_test = r'''
#include "LabGameFeel.h"
#include "LabGravityDrop.h"
#include <cassert>
#include <cmath>
int main() {
    // 1. Overlapping hit-stops 30 ms apart must hold slowest speed and restore 1.0 after longer deadline.
    FLabGameFeelState F;
    double T = 10.0;
    F.Step(T, 1.0f, false);
    float S1 = F.TriggerEvent(T, ELabFeelTier::Medium, 1.0f, false, false, true);
    assert(S1 < 0.20f && S1 > 0.0f);
    T += 0.030;
    float S2 = F.TriggerEvent(T, ELabFeelTier::Large, S1, false, false, true);
    assert(S2 <= S1 && S2 < 0.10f);
    // Past first stop deadline (10.042), still inside second stop (10.030 + 0.092 = 10.122):
    auto Mid = F.Step(10.055, S2, false);
    assert(std::abs(Mid.TimeScale - S2) < 1e-5f);
    // Hit during already-slower custom slow-mo (0.04) must never speed up:
    float S3 = F.RequestHitStop(10.060, 0.02f, 0.25f, 0.04f, false);
    assert(S3 <= 0.04f + 1e-6f);
    // Once longer stop ends: exact pre-hit 1.0 restored.
    auto Done = F.Step(10.130, S3, false);
    assert(std::abs(Done.TimeScale - 1.0f) < 1e-5f);

    // 2. Trauma decays to exact 0 within 1 / decay real seconds even at time scale 0.
    F.Reset(1.0f);
    T = 20.0;
    F.Step(T, 0.0f, false);
    F.AddTrauma(T, 1.0f, false);
    const double MaxTime = 1.0 / double(F.TraumaDecay) + 0.02;
    for (double Elapsed = 0.016; Elapsed <= MaxTime; Elapsed += 0.016)
        F.Step(T + Elapsed, 0.0f, false);
    auto Quiet = F.Step(T + MaxTime + 0.016, 0.0f, false);
    assert(F.Trauma == 0.0f && Quiet.CamPitchDeg == 0.0f && Quiet.CamYawDeg == 0.0f && Quiet.CamRollDeg == 0.0f);

    // 3. Every equip/pulse tween ends at exact rest, and scene reset / ReducedMotion restores immediately.
    for (auto W : {ELabToolWeightClass::LightPrecision, ELabToolWeightClass::MediumVessel, ELabToolWeightClass::HeavyApparatus}) {
        F.Reset(1.0f);
        F.Step(30.0, 1.0f, false);
        F.TriggerEquip(W, false);
        F.TriggerPulse(-0.5f, 0.2f, 0.4f, 1.2f, -1.5f, 0.12f, false);
        auto Active = F.Step(30.05, 1.0f, false);
        assert(std::abs(Active.ArmOffsetZ) > 1e-3f);
        auto Rest = F.Step(30.35, 1.0f, false);
        assert(!F.bEquipActive && !F.bPulseActive);
        assert(Rest.ArmOffsetX == 0.f && Rest.ArmOffsetY == 0.f && Rest.ArmOffsetZ == 0.f && Rest.ArmPitchDeg == 0.f && Rest.ArmRollDeg == 0.f);
    }
    F.TriggerEvent(40.0, ELabFeelTier::Large, 1.0f, false, false, true);
    auto Reduced = F.Step(40.01, 0.07f, true);
    assert(Reduced.TimeScale == 1.0f && F.Trauma == 0.0f && Reduced.FlashAlpha == 0.0f);

    // 4. WCAG 2.3.1 photosensitivity: max 3 flashes per rolling 1.0 s window.
    F.Reset(1.0f);
    assert(F.TryTriggerFlash(50.00, 0.4f, false, false));
    assert(F.TryTriggerFlash(50.25, 0.4f, false, false));
    assert(F.TryTriggerFlash(50.50, 0.4f, false, false));
    assert(!F.TryTriggerFlash(50.75, 0.4f, false, false));
    assert(F.TryTriggerFlash(51.05, 0.4f, false, false));

    // 5. 3D volume conservation across 0..180 deg tilts (including 102 deg bottle pour and conical flask).
    for (float R1 : {2.5f, 1.25f}) {
        for (float Fill : {0.12f, 0.38f, 0.65f, 0.88f}) {
            for (float Deg : {0.f, 28.f, 45.f, 90.f, 102.f, 135.f, 180.f}) {
                const float Rad = Deg * float(LabFeelMath::Pi) / 180.f;
                const float Ux = std::sin(Rad), Uz = std::cos(Rad);
                const float S = LabVolumePhysics::SolveTiltedPlaneCm(8.115f, 2.5f, R1, Ux, 0.f, Uz, Fill);
                const float Got = LabVolumePhysics::ComputeTiltedVolumeFraction(8.115f, 2.5f, R1, Ux, 0.f, Uz, S);
                assert(std::abs(Got - Fill) < 0.008f);
            }
        }
    }
        // Compare against independent dense disk integration in each slab.
    for (bool Amber : {false, true}) {
        const LabVolumePhysics::FStockProfile P(Amber ? 13.35 : 12.45, Amber ? 3.11 : 3.31, Amber);
        assert(std::abs(P.Z[3] - (Amber ? 11.7 : 10.8)) < .0001);
        assert(std::abs(P.R[4] - (Amber ? 1.29 : 1.89)) < .0001);
        for (float Deg : {0.f, .3f, 28.f, 89.f, 90.f, 102.f, 130.f, 179.7f, 180.f}) {
            const double A = Deg * LabFeelMath::Pi / 180.;
            double Previous = -100.;
            for (float Fill : {0.f, .012f, .03f, .12f, .27f, .45f, .88f, .98f, 1.f}) {
                const float Level = P.PlaneCm(std::cos(A), Fill);
                assert(Level > Previous);
                Previous = Level;
                double Wet = 0., Total = 0.;
                for (int I=0; I<4; ++I) {
                    const double V=P.SlabVolume(I,0.,1.);
                    Total += V;
                    Wet += V * LabVolumePhysics::ComputeTiltedVolumeFraction(P.Z[I+1]-P.Z[I], P.R[I], P.R[I+1],
                        std::sin(A), 0.f, std::cos(A), Level - P.Z[I]*std::cos(A));
                }
                assert(std::abs(Wet / Total - Fill) < .0025);
            }
        }
    }
    F.Reset();
    F.ShakeStrength = 1.f;
    F.UpdateBubbles(55.f, .04f, false, false);
    const float Vibration = F.Step(60., 1.f, false).CamPitchDeg;
    assert(std::abs(Vibration)>0.f && std::abs(Vibration)<.035f && !F.Trauma);
    F.ShakeStrength = .5f;
    assert(F.Step(60., 1.f, false).CamPitchDeg == .5f*Vibration);
    F.UpdateBubbles(55.f, .04f, false, true);
    assert(F.Step(60.04, 1.f, false).CamPitchDeg==0.f);
    F.UpdateBubbles(55.f, .04f, true, false);
    assert(!F.BubbleStrength && !F.BubbleClock);
    for (double Dt : {.004, .016, .075, 1.}) {
        FLabGravityDrop D;
        D.Begin(40.);
        double Speed = 0.;
        for (int I=0; I<300 && D.Active; ++I) {
            const double V = D.Step(Dt, false);
            if (V>0. && Speed==0.) Speed=V;
            else if (V>0.) assert(V < .22*Speed);
            assert(D.Height>=0.);
        }
        assert(std::abs(Speed-std::sqrt(80.*D.Gravity))<.0001 && Speed>D.BreakSpeed);
        assert(!D.Active && D.Height==0.);
        D.Begin(6.);
        const double Soft = D.Step(0., true);
        assert(!D.Active && Soft<D.BreakSpeed && D.ImpactGain(Soft)<D.ImpactGain(Speed));
    }
    return 0;
}
'''
subprocess.run([shutil.which("clang++") or "clang++.exe", "-std=c++20", "-O2", "-Wall", "-Werror",
                "-I", str(module/"Private"), "-I", str(module/"Public"), "-x", "c++", "-", "-o", str(feel_exe)],
               input=feel_test.encode(), check=True)
subprocess.run([str(feel_exe)], check=True)
feel_exe.unlink(missing_ok=True)
print("PASS game-feel trauma, overlapping hit-stop, WCAG 2.3.1 flash limit bubbles, damped impact, 0-180 deg tilted volume and segmented stock conservation")
print("Win64 static library present:", (core/"lib/Win64/ChemSimCore.lib").is_file())
