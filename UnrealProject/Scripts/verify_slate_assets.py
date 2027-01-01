"""Inspect the actual exported silhouettes and rasterize the Slate glyph repertoire."""
import json
import os
from functools import cache
from pathlib import Path

from PIL import Image, ImageFont


project = Path(__file__).resolve().parents[1]
data = project / "Content/Data"
catalog = project.parent / "ArtPipeline/Exports/Catalog"
fonts = Path.home() / "Epic Games/UE_5.9/Engine/Content/Slate/Fonts"


def silhouette(path):
    with Image.open(path) as image:
        assert image.mode == "RGBA" and image.size == (512, 512), path
        alpha = image.getchannel("A")
        counts = alpha.histogram()
        bounds = alpha.getbbox()
        assert bounds and min(bounds[:2]) > 0 and max(bounds[2:]) < 512, path
        assert counts[0] > 512**2 // 4 and counts[255] > 100 and sum(counts[1:255]) > 100, path
        return dict(bounds=bounds, clear=counts[0], edge=sum(counts[1:255]), opaque=counts[255])


def supports(path):
    font = ImageFont.truetype(str(path), 32, layout_engine=ImageFont.Layout.BASIC)

    def bitmap(char):
        mask = font.getmask(char)
        return mask.size, bytes(mask)

    missing = bitmap(chr(0x10FFFF))

    @cache
    def present(char):
        return bitmap(char) != missing

    return present


def coverage():
    license_text = (data / "BeVietnamPro-OFL.txt").read_text(encoding="utf-8")
    assert "Be Vietnam Pro Project Authors" in license_text and "SIL Open Font License, Version 1.1" in license_text
    tables = json.loads((data / "localization.json").read_text(encoding="utf-8-sig"))
    assert len(tables) == 12
    symbols = supports(Path(os.environ["SystemRoot"]) / "Fonts/seguisym.ttf")
    fallback = supports(fonts / "DroidSansFallback.ttf")
    results = {}
    for weight in ("Regular", "Bold"):
        latin = supports(data / f"BeVietnamPro-{weight}.ttf")
        roboto = supports(fonts / f"Roboto-{weight}.ttf")
        results[weight] = {}
        for lang, table in tables.items():
            assert table.keys() == tables["en"].keys()
            chars = set("".join(table.values()) + "H₂O Cu²⁺ Pb(NO₃)₂ ⇌ →")
            assert not chars.intersection("?\ufffd□"), lang
            for char in sorted(chars):
                if char.isspace():
                    continue
                code = ord(char)
                if code <= 0x024F or 0x1EA0 <= code <= 0x1EFF:
                    ok = latin(char)
                elif 0x2070 <= code <= 0x21FF or code in (0x25CF, 0x2713):
                    ok = symbols(char)
                else:
                    ok = roboto(char) or fallback(char)
                assert ok, (weight, lang, char, f"U+{code:04X}")
            results[weight][lang] = dict(keys=len(table), unique=len(chars))
    return results


if __name__ == "__main__":
    assert len(list(catalog.glob("*.png"))) == 107
    products = {p.name: silhouette(p) for p in sorted(catalog.glob("Product_*.png"))}
    assert len(products) == 44
    print(json.dumps(dict(products=products, glyphs=coverage()), indent=2))
