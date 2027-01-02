"""Cross-check all GPU photo sets used in the visual comparison and measure brightness."""
from pathlib import Path
import json
import re
from math import dist
from PIL import Image, ImageChops, ImageStat

project = Path(__file__).resolve().parents[1]
reports = project.parent / "Reports"
screens = reports / "VisualReview"

# The game paints linear Slate brushes and writes sRGB to the back buffer.
CREAM, PAPER, SAND = (15, 21, 30), (15, 21, 30), (22, 31, 44)
INK, ACCENT = (241, 245, 249), (34, 211, 238)
HOVER = (30, 43, 61)


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def check_palette():
    """Check the actual UI swatches, including hover, in sRGB."""
    source = (project / "Source/ChemistryLabUE5/Private/LabPalette.h").read_text(encoding="utf8")
    colors = {name: tuple(bytes.fromhex(rgb)) for name, rgb in
              re.findall(r"(\w+) = Swatch\(0x([0-9A-Fa-f]{6})\)", source)}
    assert [colors[k] for k in ("TextPrimary", "AccentPrimary", "SurfaceBase", "SurfaceElevated", "SurfaceInput")] == [INK, ACCENT, CREAM, SAND, (11,16,23)]
    assert colors["SurfaceHover"] == HOVER

    def luminance(rgb):
        def linear(v):
            c = v / 255
            return c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4
        return sum(linear(v) * f for v, f in zip(rgb, (.2126, .7152, .0722)))

    ratios = {}
    for bg in ("SurfaceBase", "SurfaceElevated", "SurfaceInput", "SurfaceHover", "AccentPrimary", "StatusWarn", "StatusDanger"):
        ratios[bg] = {}
        for fg in (("TextPrimary", "TextSecondary", "AccentPrimary", "TextFormula") if bg.startswith("Surface") else ("OnAccent",)):
            a, b = sorted((luminance(colors[fg]), luminance(colors[bg])))
            ratio = (b + .05) / (a + .05)
            assert ratio >= 4.5, (fg, bg, ratio)
            ratios[bg][fg] = round(ratio, 2)
    return ratios


def check_menu_surfaces(folder, frames=(6, 7, 8, 9, 10, 11, 20, 43, 44, 45, 46, 48, 49, 50, 71, 72, 73, 79, 80)):
    """Check the gradient, lab visibility and dark page surfaces on GPU captures."""
    coverage = {}
    for frame in frames:
        path = next(folder.glob(f"{frame:02d}_*.png"))
        with Image.open(path) as shot:
            w, h = shot.size
            if frame in (7, 43):
                left = shot.crop((0, 0, min(w//2,490), h))
                right = shot.crop((w*3//5, 0, w, h))
                assert ImageStat.Stat(right.convert("L")).stddev[0] > 20, (path, "room missing")
                assert ImageStat.Stat(left.convert("L")).mean[0] < ImageStat.Stat(right.convert("L")).mean[0]
                region = left
            else:
                region = shot.crop((w//2-440, h//2-240, w//2+440, h//2+240))
            sample = region.convert("RGB").resize((240, 140))
            counts = sample.getcolors(240*140)
            dark = sum(n for n,(r,g,b) in counts if b > r and max(r,g,b)<100) / (240*140)
            assert dark > (.4 if frame in (7,43) else .65), (path, "dark surface", dark)
            cyan = sum(n for n,(r,g,b) in counts if b>145 and g>130 and r<100)
            assert cyan > 2, (path, "missing accent")
            coverage[frame] = round(dark,3)
    return coverage


def measure(path):
    with Image.open(path) as shot:
        bins = shot.convert("L").histogram()
        # Count cooler pixels on the whole frame, including the artwork and the room.
        cool = ImageChops.subtract(shot.getchannel("B"), shot.getchannel("R")).histogram()
    count = sum(bins)
    return {"mean_luma_0_255": round(sum(i * n for i, n in enumerate(bins)) / count, 2),
            "percent_blue_minus_red_ge_20": round(100 * sum(cool[20:]) / count, 2),
            "percent_below_30": round(100 * sum(bins[:30]) / count, 2),
            "percent_above_245": round(100 * sum(bins[246:]) / count, 2)}


def check_narrow():
    results = {}
    for api in ("DX11", "DX12"):
        folder = screens / "Shipping" / api / "Narrow"
        with Image.open(folder / "43_Title.png") as title:
            assert title.size == (948, 847)
        coverage = check_menu_surfaces(folder, (43,))
        samples = read(folder / "startup.json")
        visible = next(s for s in samples if s["peak"] > 10)
        results[api] = dict(rail_percent=coverage["43_Title"], wordmark_letters=9,
                            first_sample_ms=samples[0]["start_ms"],
                            first_nonblack_sample_ms=visible["end_ms"],
                            longest_sample_ms=max(s["end_ms"] - s["start_ms"] for s in samples),
                            samples=len(samples))
    (reports / "shipping_title.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf8")
    print(results)


def artwork_match(im, x, y, scale, product):
    """Compare opaque samples to the intended Blender render, allowing for in-game filtering."""
    px = im.load()
    left, right = x - round(125 * scale), x + round(125 * scale)
    background = px[right, y][:3]
    # A visible scrollbar changes the available tile width.
    while left > 0 and dist(px[left-1, y][:3], background) < 10:
        left -= 1
    while right + 1 < im.width and dist(px[right+1, y][:3], background) < 10:
        right += 1
    # The tile midpoint can fall between pixels. Round only after mapping the
    # source texel centre, especially for a pipette shaft a few pixels wide.
    x = (left + right) / 2
    with Image.open(project.parent / "ArtPipeline/Exports/Catalog" / f"Product_{product}.png") as image:
        original = image.load()
        matches = total = 0
        for v in range(4, 512, 10):
            for u in range(4, 512, 10):
                point = original[u, v]
                if point[3] > 220:
                    screen_x = round(x + scale * 194 * (u+.5-256) / 512)
                    screen_y = round(y + scale * 194 * (v+.5-256) / 512)
                    matches += dist(px[screen_x, screen_y][:3], point[:3]) < 46
                    total += 1
    return matches / total


def check_shop(folder, height):
    """Check that each of the 18 Slate cards has a picture, caption and price."""
    dpi = {720: .875, 800: .925, 1080: 1.0}[height]
    contrasts, matches = [], {}
    products = {
        10: ["potassium_iodide", "sodium_hydroxide", "ammonia", "lithium_chloride", "calcium_chloride", "glucose"],
        20: ["AnalyticalScale", "Hotplate", "Colorimeter", "TransferPipette", "Microscope", "Distiller"],
        48: ["Coat", "Gloves", "Goggles", "Boots", "Respirator"],
        79: ["Mortar"],
    }
    for frame, group in products.items():
        path = next(folder.glob(f"{frame:02d}_*.png"))
        with Image.open(path) as im:
            # Mirror the shop's 36 x 12 padding and ScaleToFit/DownOnly pass.
            scale = min(dpi, (height - 24 * dpi) / 818, (im.width - 72 * dpi) / 1356)
            px = im.load()
            rail = im.width // 2 - round(552 * scale)
            assert dist(px[rail, im.height // 2 + round(225*scale)][:3], CREAM) < 6, (path, "shop rail")
            assert dist(px[rail, im.height // 2 - round(349*scale)][:3], CREAM) < 6, (path, "shop header")
            for i, product in enumerate(group):
                x = im.width // 2 + round((-235 + 360 * (i % 3)) * scale)
                # Measure the actual top and bottom on the clear outer margin of
                # each picture. Labels on the bottles may extend to the left.
                edge = x + round(127 * scale)
                y = im.height // 2 + round((244 if frame == 79 else -155 + 326 * (i // 3)) * scale)
                assert dist(px[edge, y][:3], SAND) < 7, (path, i, "photo background")
                top = bottom = y
                while top > 0 and dist(px[edge, top - 1][:3], SAND) < 7:
                    top -= 1
                while bottom + 1 < im.height and dist(px[edge, bottom + 1][:3], SAND) < 7:
                    bottom += 1
                assert abs((bottom - top + 1) / scale - 204) <= 4, (path, i, "cropped photo", top, bottom)
                y = (top + bottom) // 2
                r = round(scale * 84)
                contrast = ImageStat.Stat(im.crop((x-r, y-r, x+r, y+r))).stddev[1]
                assert contrast > 12, (path, i, "missing product", contrast)
                contrasts.append(contrast)
                match = artwork_match(im, x, (top+bottom)/2, scale, product)
                assert match > .70, (path, i, product, "unexpected artwork", match)
                matches[product] = round(match, 3)
                offset = round(46 * scale)
                assert top > offset and bottom + offset < im.height, (path, i, "cropped card")
                assert dist(px[x, top - round(7 * scale)][:3], PAPER) < 7, (path, i, "card surface")
                title = sum(dist(px[u, v][:3], INK) < 50 for v in range(top - offset, top)
                            for u in range(x - round(146 * scale), x + round(105 * scale)))
                # Digits sit just to the right of the accent coin glyph.
                price = sum(dist(px[u, v][:3], INK) < 50
                            for v in range(bottom + 1, bottom + offset)
                            for u in range(x - round(119 * scale), x - round(59 * scale)))
                assert title > 12 and price > 12, (path, i, "caption or price", title, price)
    assert len(matches) == len(contrasts) == 18
    return {"shop_cards": len(contrasts), "min_shop_contrast": round(min(contrasts), 2),
            "shop_art_samples_matched": matches}


def check_shipping_jobs(folder):
    """Measure the expanded rows after real keyboard input on a fresh 720p save."""
    jobs = ["82_Jobs", "83_Jobs_Collapsed", "84_Jobs_Second", "85_Jobs_Last"]
    for frame in jobs:
        with Image.open(folder / f"{frame}.png") as im:
            assert im.size == (1280, 720) and ImageStat.Stat(im).stddev[1] > 10, frame
            px = im.load()
            def button_pixels(top, bottom):
                return sum(min(dist(px[x, y][:3], swatch) for swatch in (INK, ACCENT)) < 20
                           for x in range(915, 1085) for y in range(top, bottom))

            if frame == "82_Jobs":
                assert dist(px[427, 347][:3], SAND) < 6, (frame, "first job missing")
            elif frame == "83_Jobs_Collapsed":
                # The second heading moves under the stationary pointer when
                # the first row closes. Its background can be hovered or idle.
                assert min(dist(px[427, 347][:3], c) for c in (HOVER, CREAM)) < 6, (
                    frame, "first job did not collapse")
                assert dist(px[427, 398][:3], CREAM) < 6, (frame, "third heading missing")
                assert button_pixels(374, 432) < 1000, (frame, "action should be hidden")
            elif frame == "84_Jobs_Second":
                assert dist(px[427, 398][:3], SAND) < 6, (frame, "wrong job expanded")
                assert button_pixels(374, 432) > 4000, (frame, "action missing")
            else:
                # The scroll position must expose the last action, not just the heading.
                assert button_pixels(540, 640) > 4000, (frame, "last action out of view")
    return jobs


def check_shipping_shop(folder, tier):
    """Verify the real Windows UI and the independent profile created by Review_Win64_Shop.ps1."""
    import shutil

    api = {"Potato": "DX11", "Ultra": "DX12"}[tier]
    assert folder.resolve().parent == (project / "Saved/Automation").resolve() and folder.name.startswith("Store-")
    profile = read(folder / "Saved/LabUserProfile.json")
    assert profile["language"] == "vi" and profile["mode"] == "Synthesis"
    assert profile["credits"] == 165 and profile["bMortar"] is True, "expected one 35-credit purchase"
    checks = check_shop(folder, 720)
    checks["menu_surface_percent"] = check_menu_surfaces(folder, (7, 10, 20, 43, 48, 79))
    frames = ["43_Title", "07_Lobby", "10_Shop", "20_Equipment_Shop", "80_Mortar",
              "81_Transaction", "79_Equipment_Last", "48_Protection"]
    for frame in frames:
        with Image.open(folder / f"{frame}.png") as im:
            assert im.size == (1280, 720) and ImageStat.Stat(im).stddev[1] > 10, frame
            if frame in ("80_Mortar", "81_Transaction"):
                # Purchase is a filled button. Ownership replaces it with a short status.
                px = im.load()
                filled = sum(min(dist(px[x, y][:3], swatch) for swatch in (INK, ACCENT)) < 20
                             for y in range(398, 455) for x in range(820, 1120))
                assert filled > 6000 if frame == "80_Mortar" else filled < 1200, (frame, filled)
    frames.extend(check_shipping_jobs(folder))
    destination = screens / "Shipping" / api
    destination.mkdir(parents=True, exist_ok=True)
    for frame in frames:
        shutil.copyfile(folder / f"{frame}.png", destination / f"{frame}.png")
    result = {"status": "passed", "tier": tier, "api": api, "game": "Win64 Shipping",
              "size": [1280, 720], "language": "vi", "initial_credits": 200,
              "saved_credits": profile["credits"], "saved_mortar": profile["bMortar"],
              "keyboard_job_rows": ["first", "collapsed", "second", "last"],
              "frames": [f"VisualReview/Shipping/{api}/{frame}.png" for frame in frames], **checks}
    (reports / f"shipping_shop_{api}.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf8")
    print("PASS", api, "Shipping,", len(frames), "captures, 18 cards, 200 -> 165 credits, mortar saved, career keyboard navigation")


def check_response_field(folder, height):
    """Look for hint text on a light field beside the dark grading button, across translations."""
    path = folder / "50_Active_Task.png"
    scale = {720: .875, 800: .925, 1080: 1.0}[height]
    with Image.open(path) as im:
        cx, cy = im.width // 2, im.height // 2
        px = im.load()
        # Locate the right hand button in a quiet part of the pending job.
        # Its y position can shift when the contract title wraps.
        rows = [y for y in range(cy - round(108 * scale), cy + round(92 * scale))
                if dist(px[cx + round(523 * scale), y][:3], INK) < 8
                and dist(px[cx + round(245 * scale), y][:3], CREAM) < 7]
        assert len(rows) > 30 * scale, (path, "missing answer field or button", len(rows))
        y = rows[len(rows) // 2]
        hint = sum(dist(px[u, v][:3], (72, 73, 81)) < 38
                   for u in range(cx - round(243 * scale), cx + round(120 * scale))
                   for v in range(y - round(15 * scale), y + round(15 * scale)))
        assert hint > 20, (path, "answer prompt missing or too faint", hint)
        return {"visible_hint_pixels": hint, "field_height_px": len(rows)}


def check_illustrations(folder, height):
    """Verify the artwork and current lesson on actual Slate frames, not just filenames."""
    scale = {720: .875, 800: .925, 1080: 1.0}[height]
    lessons = [44, *range(57, 71), *range(74, 79)]
    stats = []
    for frame in lessons + [71, 72, 73]:
        path = next(folder.glob(f"{frame:02d}_*.png"))
        with Image.open(path) as im:
            cx, cy = im.width // 2, im.height // 2
            # Regions inside the portrait tile, in Slate units relative to screen centre.
            region = (-228, -214, -62, -48) if frame in lessons else (-218, -150, 167, 167)
            bounds = tuple(round((cx, cy)[j % 2] + v * scale) for j, v in enumerate(region))
            contrast = ImageStat.Stat(im.crop(bounds)).stddev[1]
            assert contrast > 8, (path, "missing illustration", contrast)
            stats.append(contrast)
            if frame in lessons:
                chapter, pos = divmod(lessons.index(frame), 5)
                expected_x = -234 + 200 * chapter + 37.5 * pos
                px = im.load()
                stripe = [x for y in range(-264, -252) for x in range(-259, 550)
                          if dist(px[cx + round(scale*x), cy + round(scale*y)][:3], ACCENT) < 35]
                assert stripe and abs(sum(stripe)/len(stripe) - expected_x) < 4, (path, "lesson marker")
    # The step and key belong above the instruction. In the old single-line
    # layout long translations lost both their step number and last word.
    for frame in range(51, 56):
        path = next(folder.glob(f"{frame:02d}_*.png"))
        with Image.open(path) as im:
            cx = im.width // 2
            px = im.load()
            control = instruction = 0
            for y in range(round(69 * scale), round(116 * scale)):
                for x in range(cx - 38, cx + 38):
                    r, g, b = px[x, y][:3]
                    if y < round(92 * scale):
                        control += dist((r, g, b), ACCENT) < 65
                    else:
                        instruction += dist((r, g, b), INK) < 65
            assert control > 12 and instruction > 12, (path, "practice header", control, instruction)
    return {"illustrations": len(stats), "lesson_markers": len(lessons),
            "practice_headers": 5, "min_contrast": round(min(stats), 2)}


def review_sets():
    sets = (("vi", "dx12", 1920, 1080),)
    languages = read(project / "Content/Data/localization.json")
    sets += tuple((lang, "dx12" if w == 2560 and lang == "ja" else "dx11", w, h)
                  for w, h in ((1280, 720), (1280, 800), (2560, 1080)) for lang in languages)
    return sets


def capture_missing():
    """Resume a serial GPU pass, reusing only complete sets newer than the runtime and map."""
    import subprocess
    import sys

    latest = max(p.stat().st_mtime for p in (
        project / "Binaries/Win64/UnrealEditor-ChemistryLabUE5.dll",
        project / "Content/Maps/L_ChemistryLab.umap", project / "Content/Data/localization.json",
        project / "Scripts/ue5_capture_visual_review.py"))
    for lang, rhi, w, h in review_sets():
        slot = f"{rhi}_{w}x{h}_{lang}"
        folder = "" if slot == "dx12_1920x1080_vi" else slot
        manifest = reports / ("visual_review" + ("_" + folder if folder else "") + ".json")
        if manifest.is_file() and manifest.stat().st_mtime >= latest:
            items = read(manifest)
            if len(items) == 80 and all((f := screens / folder / Path(i["path"]).name).is_file()
                                        and f.stat().st_mtime >= latest and f.stat().st_size == i["bytes"]
                                        for i in items):
                print("Up to date", slot, flush=True)
                continue
        options = {(1280, 720): ["--720p"], (1280, 800): ["--compact"],
                   (2560, 1080): ["--wide"], (1920, 1080): []}[w, h]
        if rhi == "dx11":
            options.append("--potato")
        subprocess.run([sys.executable, project / "Scripts/ue5_capture_visual_review.py",
                        *options, f"--lang={lang}"], check=True)


def check():
    sets = review_sets()
    languages = read(project / "Content/Data/localization.json")
    output = {"captures": {}, "before_after": {}, "contrast_ratios": check_palette()}
    gallery = (reports / "UI_review.html").read_text("utf8")
    linked = re.findall(r'<option value="([^"]*)"', gallery)
    assert len(linked) == len(sets) == len(set(linked))
    listed = re.findall(r"\['(\d\d_[A-Za-z0-9_]+)'\s*,", gallery)
    assert len(set(listed)) == len(listed) == 50
    assert all(any(stem.endswith(f"_Lesson_{n:02d}") for stem in listed) for n in range(2, 21))
    for language, rhi, x, y in sets:
        slot = f"{rhi}_{x}x{y}_{language}"
        folder = "" if slot == "dx12_1920x1080_vi" else slot
        assert (folder + "/" if folder else "") in linked
        manifest = read(reports / ("visual_review" + ("_" + folder if folder else "") + ".json"))
        assert [int(Path(item["path"]).name[:2]) for item in manifest] == list(range(1, 81))
        for item in manifest:
            path = screens / folder / Path(item["path"]).name
            assert path.is_file() and path.stat().st_size == item["bytes"], path
            assert item["size"] == [x, y] and item["std"] > 5, path
        stems = {Path(item["path"]).stem for item in manifest}
        assert set(listed) <= stems
        output["captures"][slot] = {"frames": len(manifest), "gallery": len(listed),
                                    "menu_surface_percent": check_menu_surfaces(screens / folder),
                                    "response": check_response_field(screens / folder, y),
                                    **check_shop(screens / folder, y),
                                    **check_illustrations(screens / folder, y)}
    baseline = {p.name: p for group in ("BeforeUI", "BeforeGrid", "BeforeCream", "BeforeSplit") for p in (screens / group).glob("*.png")}
    for old in sorted(baseline.values()):
        assert old.stem in listed
        new = screens / old.name
        output["before_after"][old.stem] = {"before": measure(old), "current": measure(new)}
    assert len(output["before_after"]) == 17
    profile = read(reports / "ue5_progress_report.json")
    smoke = read(reports / "ue5_smoke_report.json")
    assert profile["status"] == smoke["status"] == "passed" and profile["tutorial_passed"] and profile["context_guide_passed"]
    assert profile["task_rows_passed"]
    assert profile["lesson_paging_passed"] and profile["shop_grid_passed"] and profile["shop_purchases_passed"]
    traces = smoke["support_traces_cm"]
    assert smoke["bench_reagents"] == 0 and smoke["reagent_shelf"] == {"SupplyCabinet": 8}
    assert smoke["cabinet"] == {"powder": 81, "alkali": 2, "amber": 3, "clear": 16}
    assert traces.keys() == smoke["bench_contact_cm"].keys() and len(traces) == 41
    feet = [g for row in traces.values() for g in row["gaps"][1:]]
    assert len(feet) == 4 * len(traces) and all(g is not None and abs(g) < .05 for g in feet)
    # The central ray can pass through the aperture in the distiller ring.
    openings = [row["label"] for row in traces.values()
                if row["gaps"][0] is None or abs(row["gaps"][0]) >= .05]
    assert all(label == "RoundFlask" for label in openings), openings
    output["support"] = {"actors": len(traces), "side_samples": len(feet),
                         "max_abs_side_gap_cm": max(map(abs, feet)), "center_openings": openings}
    assert set(smoke["language_keys"]) == set(languages)
    assert smoke["language_keys"] == {lang: len(rows) for lang, rows in languages.items()}
    assert smoke["Art/Catalog"] == 107 and len(smoke["language_keys"]) == 12
    output["status"] = "passed"
    (reports / "ui_review_checks.json").write_text(json.dumps(output, indent=2) + "\n", encoding="utf8")
    print("PASS", sum(s["frames"] for s in output["captures"].values()), "frames,",
          sum(s["shop_cards"] for s in output["captures"].values()), "shop cards,",
          len(listed) * len(sets), "gallery images")



def check_phase_one():
    """Verify the focused 1080p review separately from the full locale/release matrix."""
    slot = "Phase1_dx12_1920x1080_vi"
    folder = screens / slot
    manifest_path = reports / f"visual_review_{slot}.json"
    manifest = read(manifest_path)
    frames = [*range(1, 15), *range(43, 57), 80]
    assert [int(Path(i["path"]).name[:2]) for i in manifest] == frames
    latest = max(p.stat().st_mtime for p in (
        project / "Binaries/Win64/UnrealEditor-ChemistryLabUE5.dll",
        project / "Content/Maps/L_ChemistryLab.umap", project / "Content/Data/localization.json"))
    for item in manifest:
        path = folder / Path(item["path"]).name
        assert path.stat().st_mtime >= latest and path.stat().st_size == item["bytes"], path
        assert item["size"] == [1920, 1080] and item["std"] > 5
    result = {"frames": len(frames), "contrast": check_palette(),
              "surfaces": check_menu_surfaces(folder, (6, 7, 8, 9, 10, 11, 43, 44, 45, 46, 48, 49, 50, 80))}
    with Image.open(folder / "13_Career_HUD.png") as im:
        # Match the seven actual spectrum stops and check their order.
        strip = im.convert("RGB").crop((32, 62, 366, 108))
        positions = []
        for rgb in ("EF4444", "F97316", "EAB308", "22C55E", "06B6D4", "3B82F6", "7C3AED"):
            target = tuple(bytes.fromhex(rgb))
            xs = [x for x in range(strip.width) if any(
                dist(strip.getpixel((x, y)), target) < 15 for y in range(strip.height))]
            assert xs, ("pH stop missing", rgb)
            positions.append(xs[len(xs)//2])
        assert all(b-a > 25 for a,b in zip(positions, positions[1:])), positions
        result["ph_stops_x"] = [x+32 for x in positions]
    for n in (5, 13, 47, 52, 53, 54, 55):
        with Image.open(next(folder.glob(f"{n:02}_*.png"))) as im:
            area = im.convert("RGB").crop((500, 996, 1420, 1076))
            count = sum(num for num,rgb in area.getcolors(area.width*area.height) if dist(rgb,ACCENT)<15)
            assert count > 70, (n, "bottom key missing", count)
    result["settings"] = read(reports / "Phase1/SettingsRestart.json")
    assert result["settings"]["restart"] == result["settings"]["write"] == "passed"
    for report in ("ue5_progress_report.json", "ue5_smoke_report.json"):
        assert read(reports / report)["status"] == "passed"
    result["status"] = "passed"
    (reports / "Phase1/Checks.json").write_text(json.dumps(result,indent=2)+"\n",encoding="utf8")
    print("PASS Phase 1", len(manifest), "GPU captures, settings restart, spectrum and prompt placement")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--shipping-shop", nargs=2, metavar=("FOLDER", "TIER"))
    parser.add_argument("--capture-missing", action="store_true")
    parser.add_argument("--narrow", action="store_true")
    parser.add_argument("--phase1", action="store_true")
    args = parser.parse_args()
    if args.phase1:
        check_phase_one()
    elif args.narrow:
        check_narrow()
    elif args.shipping_shop:
        check_shipping_shop(Path(args.shipping_shop[0]), args.shipping_shop[1])
    else:
        if args.capture_missing:
            capture_missing()
        check()
