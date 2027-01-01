"""Check a fresh BuildCookRun archive against staging and the project."""
import argparse
import hashlib
from pathlib import Path

root = Path(__file__).resolve().parents[1]
stage = root / "Saved/StagedBuilds/Windows"
game = "ChemistryLabUE5"
bootstrap = "ChemistryLabUE5.exe"
binary = game + "/Binaries/Win64/ChemistryLabUE5-Win64-Shipping.exe"


def digest(path):
    with path.open("rb") as handle:
        return hashlib.file_digest(handle, "sha256").hexdigest()


def files(path):
    return {file.relative_to(path).as_posix(): digest(file)
            for file in path.rglob("*") if file.is_file()}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--manifest", type=Path, default=root.parent/"Reports/SHA256.txt")
    args = parser.parse_args()
    archive = args.archive.resolve()
    assert (archive/bootstrap).is_file() and (archive/binary).is_file()
    for ext in ("*.pak", "*.ucas", "*.utoc"):
        assert any(p.stat().st_size > 0 for p in (archive/game/"Content/Paks").glob(ext))
    # Staging must use UFS. Use UnrealPak to read the actual payload outside
    # the archived game, then compare the decoded file bytes with source.
    import subprocess
    import tempfile
    data = root/"Content/Data"
    for name in ("reagents.json","contracts.json"):
        assert digest(data/name)==digest(root.parent/"ChemSimCore/data"/name)==digest(root/"ChemSimData"/name)
    names = ("reagents.json","contracts.json","localization.json","Lucide-LICENSE.txt",
             "BeVietnamPro-Regular.ttf","BeVietnamPro-Bold.ttf","BeVietnamPro-OFL.txt")
    exposed = [p for p in archive.rglob("*") if p.name.lower() in (n.lower() for n in names)]
    assert not exposed, exposed
    paktool = Path.home()/"Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealPak.exe"
    with tempfile.TemporaryDirectory(dir=root/"Saved") as folder:
        for pak in (archive/game/"Content/Paks").glob("*.pak"):
            subprocess.run([paktool,pak,"-Extract",folder,"-Filter=**/Content/Data/*","-unattended"],
                           check=True,stdout=subprocess.DEVNULL)
        for name in names:
            paths=list(Path(folder).rglob(name))
            assert len(paths)==1 and digest(paths[0])==digest(data/name), (name,paths)
            print("PASS in pak",name,digest(data/name))
    # The Slate brush paths are resolved at runtime. A working editor can
    # conceal an omitted cook directory, leaving an empty shop in Shipping.
    assets = {p.name for p in (root/"Content/Art/Catalog").glob("*.uasset")}
    entries = (archive/"Manifest_UFSFiles_Win64.txt").read_text(encoding="utf-8-sig").splitlines()
    packaged = {Path(line.split("\t", 1)[0]).name for line in entries
                if line.startswith(game+"/Content/Art/Catalog/") and ".uasset\t" in line}
    assert len(assets) >= 60 and packaged == assets, (assets - packaged, packaged - assets)
    staged, built = files(stage), files(archive)
    assert binary in staged
    for key, expected in staged.items():
        if key == bootstrap:
            continue  # resource paths are repaired after UAT
        assert built.get(key) == expected, key
    for name, launch_options in (("Play_Ultra_DX12.cmd", "-dx12 -LabUltra"),
                                 ("Play_Potato_DX11.cmd", "-dx11 -LabPotato -ResX=1280 -ResY=720")):
        assert launch_options in (archive/name).read_text(encoding="ascii")
    manifest = args.manifest
    manifest.write_text("".join(f"{built[k]}  {k}\n" for k in sorted(built)),encoding="utf8",newline="\n")
    for line in manifest.read_text().splitlines():
        expected, key = line.split("  ", 1)
        assert digest(archive/key) == expected
    print("PASS", len(assets), "cooked UI textures,", len(staged), "staged,",len(built),"archive files, SHA-256 verified")
