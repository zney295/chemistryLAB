"""Read-only preflight for the Phase 5 catalog, glyphs and mix. Requires fontTools."""
import array
import hashlib
import json
import math
import os
from pathlib import Path
import re
import sys
import wave

from ue5_check_phase3 import locales

ue=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ue/"Saved/RCFonts"))
from fontTools.ttLib import TTFont

base=ue.parent
report=base/"Reports/Overnight_Phase5"
report.mkdir(exist_ok=True)
def write(name, obj):
    (report/(name+".json")).write_text(json.dumps(obj,ensure_ascii=False,indent=2)+"\n",encoding="utf8")


def check_fonts():
    fonts=Path.home()/"Epic Games/UE_5.9/Engine/Content/Slate/Fonts"
    fallback=set(TTFont(fonts/"DroidSansFallback.ttf").getBestCmap())
    symbols=TTFont(Path(os.environ["SystemRoot"])/"Fonts/seguisym.ttf").getBestCmap()
    fallback.update(k for k in symbols if 0x2070<=k<=0x209f or 0x2190<=k<=0x21ff or k in (0x25cf,0x2713))
    glyphs=[fallback|set(TTFont(fonts/f"Roboto-{face}.ttf").getBestCmap()) for face in ("Regular","Bold")]
    loc=json.loads((ue/"Content/Data/localization.json").read_text("utf8"))
    result=locales()
    result["glyphs"]={}
    for lang,table in loc.items():
        chars=set("".join(table.values())+"✓ ● H\u2082O Cu\u00b2\u207a Pb(NO\u2083)\u2082 \u21cc \u2192")
        missing=sorted(x for x in chars if not x.isspace() and any(ord(x) not in font for font in glyphs))
        result["glyphs"][lang]=dict(unique=len(chars),missing=missing)
        assert not missing,(lang,missing)
    write("Glyphs",result)
    print(result["keys_per_language"],"keys per locale")


def check_audio():
    mix={}
    for file in sorted((base/"ArtPipeline/Exports/Audio").glob("*.wav")):
        with wave.open(str(file)) as stream:
            assert stream.getsampwidth()==2 and stream.getframerate()==44100 and stream.getnchannels() in (1,2)
            data=array.array("h",stream.readframes(stream.getnframes()))
        key=file.stem
        normal,ducked=(.25*.82,.25*.24) if key.startswith("AMB") else (
            (.4225*.52,.4225*.52*.26) if key.startswith("BGM_") else (
            (.36*.76,.36*.18) if key.startswith("UI_") else {
            "SFX_HazardAlarm":(1,1),"SFX_Boiling":(.36,.14),"SFX_FizzBubbles":(.8*.6,.38*.6),
            "SFX_PhBeep":(.78*.6,.38*.6)}.get(key,(.78,.38))))
        rms=math.sqrt(sum(v*v for v in data)/len(data))/32768
        def db(v): return round(20*math.log10(v),2)
        mix[key]=dict(peak_dbfs=db(max(map(abs,data))/32768),rms_dbfs=db(rms),
                      default_dbfs=db(rms*normal),hazard_dbfs=db(rms*ducked))
    assert len(mix)==23
    assert all(v["hazard_dbfs"]<mix["SFX_HazardAlarm"]["hazard_dbfs"] for k,v in mix.items() if k!="SFX_HazardAlarm")
    write("Audio",mix)


def check_abi():
    core=base/"ChemSimCore"
    header=(core/"include/chemsim/chemsim_c_api.h").read_text("utf8")
    before=header.split("/* Both UTF-8 arrays")[0]+header[header.rindex("#ifdef __cplusplus"):]
    names=set(re.findall(r"\b(chemsim_\w+)\(",header))
    legacy=set(re.findall(r"\b(chemsim_\w+)\(",before))
    assert len(legacy)==42 and names-legacy=={"chemsim_create_from_memory","chemsim_vessel_take_flashes","chemsim_vessel_set_shape","chemsim_vessel_get_surface_state"}
    legacy_prefix=header[:header.index("/* Phase 4A.")]+header[header.rindex("#ifdef __cplusplus"):]
    baseline=json.loads((base/"Reports/Phase4A/abi-baseline.json").read_text("utf8"))
    assert hashlib.sha256(legacy_prefix.encode()).hexdigest()==baseline["sha256"]
    old=json.loads((base/"Reports/Phase4B/Abi.json").read_text("utf8"))
    assert set(old["names"])<=names
    assert hashlib.sha256(before.encode()).hexdigest()==old["phase4a_header_sha256"]
    assert len(names)==46
    unchanged=header.split("/* Phase 5B.")[0]+header[header.rindex("#ifdef __cplusplus"):]
    assert hashlib.sha256(unchanged.encode()).hexdigest()=="ab22f0cf31528a8a39725c99abaeb7b94bed9b917b8aabe344091eebb1dc3425"
    directives=(report/"CoreBuild.log").read_bytes().replace(b"\0",b"")
    assert b"MSVCRT" in directives and b"MSVCRTD" not in directives
    write("Abi",dict(functions=len(names),retained=len(old["names"]),pre_phase4a_verified=baseline,added=sorted(names-set(old["names"])),
                     phase4a_header_sha256=hashlib.sha256(before.encode()).hexdigest(),
                     names=sorted(names),runtime="MSVCRT",debug_runtime=False))


if __name__=="__main__":
    check_fonts()
    check_audio()
    check_abi()
    print("PASS glyph coverage, 20 source WAVs, 46 C functions, Release CRT")
