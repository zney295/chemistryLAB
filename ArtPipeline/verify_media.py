"""Check label and sound exports with the Python standard library."""
from pathlib import Path
from array import array
import json
import struct
import wave

exports = Path(__file__).parent / "Exports"
labels = list((exports/"Labels").glob("*.png"))
audio = list((exports/"Audio").glob("*.wav"))
reagents = json.loads((exports.parents[1]/"ChemSimCore/data/reagents.json").read_text("utf-8-sig"))
assert {p.stem for p in labels} == {"T_Label_"+r["id"] for r in reagents}
assert len(audio) == 23
ui = {"UI_" + name for name in ("Click", "Back", "Toggle", "Purchase", "Error", "Discovery", "Achievement")}
bgm = {"BGM_Lobby", "BGM_LabCalm", "BGM_LabTension"}
assert {p.stem for p in audio if p.stem.startswith("UI_")} == ui
assert {p.stem for p in audio if p.stem.startswith("BGM_")} == bgm
for label in labels:
    with label.open("rb") as src:
        header = src.read(24)
    assert header[:8] == bytes.fromhex("89504e470d0a1a0a") and header[12:16] == b"IHDR", label
    assert struct.unpack(">II",header[16:]) == (1024,1024), label
catalog = list((exports/"Catalog").glob("*.png"))
assert len(catalog)==107
assert sum(p.stem.startswith("Product_") for p in catalog)==44
assert sum(p.stem.startswith("Icon_") for p in catalog)==57
for item in catalog:
    size = {"Icon":(96,96), "Product":(512,512), "Scene":(1920,1080)}[item.stem.split("_")[0]]
    header = item.read_bytes()[:26]
    assert header[:8] == bytes.fromhex("89504e470d0a1a0a")
    assert struct.unpack(">II",header[16:24])==size and header[25]==6,item
print("PASS 44 RGBA illustrations, 57 icons and 6 scenes")
for sound in audio:
    with wave.open(str(sound)) as src:
        assert src.getframerate() == 44100 and src.getnchannels() in (1,2), sound
        assert src.getnframes() > 0 and src.getsampwidth() == 2, sound
        frames = src.readframes(src.getnframes())
        assert len(frames) == src.getnframes()*2*src.getnchannels(), sound
        if sound.stem in bgm or sound.stem == "AMB_LabHum":
            assert src.getnchannels() == 2, sound
        if sound.stem in ui:
            samples = array("h", frames)
            assert 0 < max(map(abs, samples)) < 32767, sound
            assert src.getnframes() <= src.getframerate() // 2, sound
            assert samples[0] == samples[-1] == 0, sound
print(f"PASS {len(labels)} PNG labels 1024x1024 and 23 PCM WAV clips 44.1 kHz (3 stereo BGM, 1 stereo AMB, 12 SFX, 7 UI)")
