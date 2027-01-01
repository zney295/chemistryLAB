"""Extract presentation timestamps from the recorded viewport, retaining source frames."""
import datetime
import json
from pathlib import Path
import re
import sys

import av
from PIL import Image, ImageStat

ROOT = Path(__file__).resolve().parents[2] / "Reports/PlaytestVideo_Fix"
# Scene, log event and delay from the event (seconds).
BOOKMARKS = [
    ("UI03_loading", "lobby", -.45),
    ("UI04_lobby", "lobby", 1.65),
    ("modes", "lobby", 4.25), ("lesson_01", "lobby", 6.15), ("lesson_20", "lobby", 8.1),
    ("AN02_pipette", 0, 1.3), ("AN02_reduced", 1, 1.2),
    ("AN01_stand", 2, 1.0), ("AN01_click", 3, .16), ("AN01_valve", 7, .55),
    ("spoon_empty", 9, 1.), ("spoon_scoop", 10, .38), ("spoon_loaded", 10, .95),
    ("spoon_pour", 11, .44), ("UI02_early", 12, .4), ("UI02_glucose", 12, 1.52),
    ("bottle", 13, .61), ("cap", 14, .42), ("AN03_jet", 16, -.40),
    ("UI01_fast", 18, .93), ("UI01_outside", 20, .45),
    ("UI01_hood", 22, .52), ("hood_on", 23, .65),
    ("PbI2_initial", 26, .08), ("PbI2_fall", 26, .22),
    ("precipitate", 26, .38), ("PbI2_cloud", 26, .76), ("PbI2_settled", 26, 1.65),
    ("flame", 27, 1.), ("bubble", 28, .34), ("water_level", 28, 1.35),
    ("drawer_pull", 29, .34), ("drawer_open", 29, .92),
    ("drawer_push", 30, .34), ("drawer_close", 30, 1.1),
    ("UI01_after_hood_32", 32, .95), ("recap", 34, .45),
    ("closed_bottle", 35, .44), ("closed_jar", 37, .61),
    ("UI02_many", 38, .92), ("UI02_down", 40, .62), ("UI02_up", 42, .65),
    ("bunsen", 43, .75), ("bunsen_sodium", 44, .87),
    ("low_spoon", 45, .95), ("low_bottle", 46, .95),
    ("low_rod", 47, .95), ("low_thermometer", 48, .95), ("AN01_off_target", 49, .7),
]


def extract(api, continuous=False):
    folder = ROOT / "Review/Continuous" if continuous else ROOT
    path = folder / (api + ".mp4")
    start = float(path.with_suffix(".start").read_text())
    dest = folder / api
    dest.mkdir(exist_ok=True)
    times = {}
    log = path.with_suffix(".log").read_text("utf-8", errors="replace")
    for line in log.splitlines():
        event = re.search(r"NEON (lobby|entry|step=(\d+))", line)
        if not event:
            continue
        dt = datetime.datetime.strptime(line[1:24], "%Y.%m.%d-%H.%M.%S:%f")
        stamp = dt.replace(tzinfo=datetime.timezone.utc).timestamp()-start
        times[int(event[2]) if event[2] else event[1]] = stamp
    marks = sorted((times[k]+delay, name) for name, k, delay in BOOKMARKS)
    frames = {}
    # A log timestamp precedes presentation by a variable number of frames.
    # Locate the first blue title sample and the brightest bead in the air gap
    # in these fixed 16:9 views. Save only complete, unmodified source frames.
    best_drop = -1
    entry_samples = []
    last = -1
    expected = (1920, 1080) if api == "dx12" else (1280, 720)
    with av.open(str(path)) as movie:
        track = movie.streams.video[0]
        assert (track.codec_context.width, track.codec_context.height) == expected
        for i, frame in enumerate(movie.decode(video=0)):
            assert frame.time > last
            last = frame.time
            if times["lobby"]-.25 <= last < times["lobby"]+1 and "UI03_first_view" not in frames:
                preview = frame.to_image().resize((960, 540))
                r, g, b = ImageStat.Stat(preview.crop((535, 370, 595, 410))).mean
                if b > max(r, g)+35:
                    marks.insert(0, (last, "UI03_first_view"))
            # Inspect every frame crossing from the last lesson to the lab.
            # The old bind pose obscured the window. Exclude the ceiling,
            # which is also dark during the first frames of DX12 exposure.
            if times["entry"]-.35 <= last < times[0]:
                view = frame.to_image().resize((960, 540))
                region = view.crop((140, 165, 360, 275)).convert("L")
                # Classify entry independently so a glove can't hide its own frame.
                if ImageStat.Stat(view.crop((115, 97, 384, 297)).convert("L")).mean[0] > 70:
                    shadow = sum(region.histogram()[:50]) / (region.width * region.height)
                    entry_samples.append({"index": i, "time": round(last, 4), "dark_fraction": round(shadow, 4)})
                    if len(entry_samples) <= 3:
                        marks.insert(0, (last, f"AN04_entry_{len(entry_samples)}"))
            if times[7]+.4 <= last < times[8]:
                preview = frame.to_image().resize((960, 540))
                bright = sum(preview.crop((472, 176, 488, 201)).convert("L").histogram()[176:])
                if bright > best_drop:
                    best_drop = bright
                    drop_frame = frame.to_image(), i, last
            while marks and last >= marks[0][0]:
                _, name = marks.pop(0)
                frame.to_image().save(dest / (name+".jpg"), quality=96, subsampling=0)
                frames[name] = {"index": i, "time": round(last, 4)}
        assert i+1 == track.frames
    assert not marks and "UI03_first_view" in frames, marks
    assert best_drop >= 8, "No bright droplet in the air gap"
    shot, index, stamp = drop_frame
    shot.save(dest / "AN01_drops.jpg", quality=96, subsampling=0)
    frames["AN01_drops"] = {"index": index, "time": round(stamp, 4)}
    frames = dict(sorted(frames.items(), key=lambda pair: pair[1]["index"]))
    # The pickup tick precedes alignment. All subsequent samples must stay on axis.
    samples = [tuple(map(float, sample)) for sample in re.findall(
        r"NEON burette delta=X=(\S+) Y=(\S+) Z=(\S+) valve=(\S+) ml=(\S+)", log)][1:]
    angles = [sample[3] for sample in samples]
    volumes = list(dict.fromkeys(sample[4] for sample in samples))
    assert "NEON jet frame" not in log
    jets = []
    if not continuous:
        gpu = ROOT / "Review/GPU" / (api + ".log")
        gpu_log = gpu.read_text("utf-8", errors="replace")
        gpu_start = float(gpu.with_suffix(".start").read_text())
        assert gpu_start >= start and "NEON_STILLS_COMPLETE frames=4" in gpu_log
        assert not any(t in gpu_log for t in ("Fatal error", "Ensure condition failed", "Failed to compile Material"))
        jets = re.findall(r"\[\s*(\d+)\]LogTemp: Display: NEON jet frame=(\d) tilt=(\S+)", gpu_log)
    report = dict(resolution=expected, decoded=i+1, seconds=round(last, 4), events=times, frames=frames,
                  alignment_samples=len(samples), volume_ml=volumes,
                  valve_deg=sorted(set(angles)), gpu_frame_and_tilt=jets, entry_samples=entry_samples)
    if "NEON pour " in log:
        # Each sample refers to the visible mesh at the end of a game tick.
        pours = re.findall(r"NEON pour step=(\d+) reduced=(\d) angle=(\S+) active=(\d) gap_cm=(\S+)", log)
        report["pour"] = {}
        for step in (15, 18, 32, 35):
            rows = [(int(q), float(angle), int(visible), float(gap))
                    for s, q, angle, visible, gap in pours if int(s) == step]
            visible = [j for j, row in enumerate(rows) if row[2]]
            report["pour"][step] = {
                "ticks": len(rows), "visible": len(visible),
                "first_angle": rows[visible[0]][1] if visible else None,
                "max_gap_cm": max((rows[j][3] for j in visible), default=None),
                "interruptions": [j for j in range(visible[0], len(rows)) if not rows[j][2]] if visible else [],
            }
            if step == 35:
                assert not visible, "Jet through sealed bottle"
                continue
            assert len(visible) >= 4 and not report["pour"][step]["interruptions"], report["pour"]
            for j in visible:
                quiet, angle, _, gap = rows[j]
                assert quiet == int(continuous and step != 15) and angle >= (11 if quiet else 99) and 0 <= gap < .01, rows[j]
    (dest / "frames.json").write_text(json.dumps(report, indent=2)+"\n", "utf-8")
    print(api, i+1, last, len(frames))
    assert not any(text in log for text in ("Fatal error", "Ensure condition failed", "Failed to compile Material"))
    assert len(entry_samples) >= 3 and max(row["dark_fraction"] for row in entry_samples) < .25, entry_samples
    assert "NEON_COMPLETE" in log and "success=0" not in log and log.count("success=1") == 12
    for condition in ("scoop_pending", "scoop_cancelled", "drawer_pending", "drawer_released"):
        assert f"NEON {condition}=1" in log, condition
    assert "pour" in report
    recap = re.search(r"NEON recap closed=1 ml=([0-9.]+)", log)
    sealed = re.search(r"NEON closed_bottle ml=([0-9.]+)", log)
    assert recap and sealed and float(recap[1]) > 0 and recap[1] == sealed[1]
    assert "NEON closed_jar closed=1 empty=1" in log
    assert samples and all(abs(x)+abs(y)<.01 and abs(z-2.5)<.01 for x, y, z, _, _ in samples)
    assert min(angles)==0 and max(angles)==90
    assert len(volumes)>3 and all(abs(volumes[k]-volumes[0]-.05*k)<1e-5 for k in (1, 2))
    assert angles[-1] == 0
    if continuous:
        # Reduced Motion switches to the end pose in a single tick.
        assert set(angles) == {0., 90.}
    else:
        assert any(0 < a < 90 for a in angles)
    species = re.search(r"NEON species=(.+)", log)
    assert species and len(json.loads(species[1])["species"]) > 9
    assert "NEON flame tested=1" in log
    assert "Lab startup timeout" not in log
    if continuous:
        assert not jets
        return
    assert len(jets)==4
    for j, (tick, index, tilt) in enumerate(jets):
        assert (int(tick)-int(jets[0][0])) % 1000 == j and int(index)==j+1 and float(tilt)>=99.
        shot = ROOT / f"{api}_jet_{j+1:02}.png"
        assert shot.stat().st_mtime > gpu_start
        with Image.open(shot) as picture:
            assert picture.size == expected
            picture.verify()


if __name__ == "__main__":
    for target in [arg for arg in sys.argv[1:] if arg != "--continuous"] or ("dx12", "dx11"):
        extract(target, "--continuous" in sys.argv)
