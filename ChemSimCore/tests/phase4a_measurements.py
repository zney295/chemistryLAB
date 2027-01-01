"""Exercise every contract via the public Win64 ABI. Export measurements only.

Run after the C++ tests from any directory. Test inputs for unknown cases
are only used in the private catalog and temporary editor test workspace.
No answer, recipe or seed key is written to the public measurement report.
"""
import ctypes as ct
import hashlib
import json
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
DATA = CORE / "data"
import sys
REPORTS = CORE.parent / "Reports" / ("Waves" if "--waves" in sys.argv else "Phase6_Optics" if "--phase6" in sys.argv else "Overnight_Phase5" if "--phase5" in sys.argv else "Phase4B" if "--phase4b" in sys.argv else "Phase4A")
DLL = CORE / "build/msvc_win64/ChemSimCore.dll"
double = ct.c_double
ref = ct.byref


class Point(ct.Structure):
    _fields_ = [("ml", double), ("ph", double)]


class Summary(ct.Structure):
    _fields_ = [(name, ct.c_int32) for name in ("count", "recording", "indicator")] + [
        (name, double) for name in ("low", "high", "endpoint", "slope")
    ]


class Lab:
    def __init__(self):
        self.actions = None
        self.lib = ct.CDLL(str(DLL))
        self.lib.chemsim_create.restype = ct.c_void_p
        self.sim = ct.c_void_p(self.lib.chemsim_create(str(DATA).encode("utf8")))
        assert self.sim
        self.catalog = {r["id"]: r for r in json.loads((DATA / "reagents.json").read_bytes())}
        for vessel in (1, 2, 3):
            self.reset(vessel)
            assert self.lib.chemsim_vessel_configure(self.sim, vessel, double(250), 1)

    def reset(self, target=1):
        assert self.lib.chemsim_vessel_reset(self.sim, target, double(25))

    def close(self):
        self.lib.chemsim_destroy(self.sim)

    def record(self, action, item="", amount=0):
        if self.actions is not None:
            self.actions.append(dict(action=action, item=item, amount=amount))

    def dose(self, stock, ml):
        if stock in self.catalog:
            assert self.catalog[stock]["phase"] != "solid", stock
        self.record("pour", stock, ml)
        assert self.lib.chemsim_vessel_dose_volume_ml(self.sim, 1, stock.encode(), double(ml)), stock

    def powder(self, stock, grams, milled=False):
        assert self.catalog[stock]["phase"] == "solid", stock
        self.record("mill" if milled else "powder", stock, grams)
        fn = self.lib.chemsim_vessel_add_milled_sample if milled else self.lib.chemsim_vessel_add_reagent
        assert fn(self.sim, 1, stock.encode(), double(grams)), stock

    def tick(self, n=1):
        self.record("tick", amount=n)
        for _ in range(n):
            assert self.lib.chemsim_vessel_tick(self.sim, 1, double(.5), double(25), 1)

    def spectrum(self):
        self.record("scan")
        absorbance, peak, height = (ct.c_float * 371)(), ct.c_float(), ct.c_float()
        assert not self.lib.chemsim_vessel_get_uvvis_spectrum(
            self.sim, 1, len(absorbance), absorbance, ref(peak), ref(height))
        assert min(absorbance) >= 0 and max(absorbance) == height.value
        return dict(nm=peak.value, au=height.value, samples=list(absorbance))

    def titration(self, acid_first):
        self.reset()
        self.reset(2)
        # Prepare the base in its own vessel. Both directions consume the
        # titrant through the same finite aliquot transfer used in gameplay.
        acid, base = (1, 2) if acid_first else (2, 1)
        acid_ml, base_ml = (10, 20) if acid_first else (20, 10)
        assert self.lib.chemsim_vessel_dose_volume_ml(self.sim, acid, b"HCl-1M", double(acid_ml))
        assert self.lib.chemsim_vessel_add_reagent(self.sim, base, b"sodium-hydroxide", double(.04 * base_ml))
        assert self.lib.chemsim_vessel_dose_volume_ml(self.sim, base, b"water", double(base_ml))
        self.dose("water", 50)
        assert self.lib.chemsim_vessel_set_indicator(self.sim, 1, 3)
        assert not self.lib.chemsim_titration_start(self.sim, 1, 1)
        for _ in range(400):
            assert not self.lib.chemsim_pipette_transfer_ml(self.sim, 2, self.sim, 1, double(.05))
        assert self.lib.chemsim_pipette_transfer_ml(self.sim, 2, self.sim, 1, double(.05))
        info = Summary()
        assert not self.lib.chemsim_titration_read(self.sim, 1, ref(info), None, 0)
        assert info.count == 401 and info.recording == 1
        points = (Point * info.count)()
        assert not self.lib.chemsim_titration_read(self.sim, 1, ref(info), points, info.count)
        assert (info.slope > 30 if acid_first else info.slope < -30)
        assert abs(info.endpoint - 10) <= .026
        assert all(abs(point.ml - i * .05) < 1e-10 for i, point in enumerate(points))
        return dict(points=[[round(p.ml, 6), p.ph] for p in points], endpoint=info.endpoint,
                    slope=info.slope, indicator=[info.low, info.high])

    def contract(self, row, playback=None):
        self.actions = [] if playback is not None else None
        name = row["id"]
        key = name.encode()
        self.reset(2)
        self.reset(3)
        assert not self.lib.chemsim_contract_setup_vessel(self.sim, 1, key), name

        def grade(target, guess):
            score, feedback = double(), ct.create_string_buffer(2048)
            assert not self.lib.chemsim_contract_evaluate(
                self.sim, target, key, guess, ref(score), feedback, len(feedback)), name
            return score.value

        target = 1
        answers = row.get("answers", [])
        guess = (",".join(reversed(answers)) if row.get("multi") else next(iter(answers), "")).encode()
        before = grade(1, b"")
        assert before < 100, name
        powders = {
            "neutral-salt": ("sodium-hydroxide", .400), "barite": ("sodium-sulfate", .710),
            "blood-red": ("potassium-thiocyanate", .010), "permanganate": ("potassium-permanganate", .016),
            "prussian": ("potassium-ferrocyanide", .111), "phenol-test": ("iron-iii-chloride", .163),
            "iodometry": ("sodium-thiosulfate", .008),
            "glucose-standard": ("glucose", .901), "fine-glucose": ("glucose", 1.802),
            "golden-rain": ("potassium-iodide", 3.35), "chromium": ("sodium-sulfite", .189),
            "tollens": ("glucose", .2), "citrate": ("sodium-bicarbonate", .30),
            "starch-iodine": ("starch", .05),
        }
        if name in powders:
            self.powder(*powders[name], milled=name == "fine-glucose")
            self.tick(180)
        elif name in ("salt-standard", "glucose-dilution"):
            self.dose("water", 84.6 if name == "salt-standard" else 45.)
        elif name == "brine-recovery":
            self.record("distill", amount=50)
            total = double()
            for _ in range(50):
                assert self.lib.chemsim_distill_water_ml(self.sim, 1, self.sim, 2, double(1), ref(total))
            assert abs(total.value - 50) < 1e-8
        elif name == "schweizer":
            self.dose("ammonia", 3.04)
        elif name == "extraction":
            self.dose("hexane", 10.)
        elif name == "organic-unknown":
            assert grade(1, guess) == 0
            self.powder("iron-iii-chloride", .050)
        elif row.get("multi"):
            assert grade(1, guess) == 0
            if row["required"] & 1:
                self.spectrum()
                assert not self.lib.chemsim_observe(self.sim, 1, 1)
            if row["required"] & 2:
                self.record("flame")
                assert not self.lib.chemsim_observe(self.sim, 1, 2)
            if name in ("case-01", "case-04"):
                self.powder("sodium-chloride", .300)
            elif name in ("case-02", "case-06"):
                self.powder("sodium-sulfate", .700)
            elif name == "case-03":
                self.powder("potassium-iodide", .8)
            elif name == "case-05":
                self.powder("sodium-carbonate", .5)
            assert grade(1, guess) == 0
        elif name not in ("unknown-acid", "unknown-iron", "unknown-silver", "chalk-filter"):
            raise AssertionError(name)
        self.tick()
        if name == "chalk-filter" or row.get("multi"):
            self.record("filter")
            grams = double()
            assert self.lib.chemsim_filter_recover(self.sim, 1, self.sim, 2, self.sim, 3, ref(grams)), name
            assert grams.value > 0
            target = 2 if row.get("multi") else 3
        evidence = self.lib.chemsim_evidence(self.sim, target)
        required = row.get("required", 0)
        assert (evidence & required) == required
        if answers:
            assert grade(target, b"X") == 0
        score = grade(target, guess)
        assert score == 100, (name, score)
        if playback is not None:
            playback.append(dict(id=name, forensic=bool(answers), separate=bool(row.get("multi")),
                                 distill="target_distillate_ml" in row, guess=guess.decode(), actions=self.actions))
            self.actions = None
        return dict(id=name, chapter=row["chapter"], initial=before, score=score,
                    required=required, observed=evidence, missing_steps_rejected=bool(required))


def measure(playback=None):
    lab = Lab()
    try:
        jobs = json.loads((DATA / "contracts.json").read_text("utf8"))
        campaign = [lab.contract(j, playback) for j in jobs]
        assert len(campaign) == 30
        spectra = {}
        for name, components in {
            "H₂O": [("water", 100)],
            "KMnO₄": [("water", 100), ("potassium-permanganate", .013)],
            "[Fe(SCN)]²⁺": [("water", 100), ("iron-iii-chloride", .016), ("potassium-thiocyanate", .004)],
            "Cu²⁺": [("water", 100), ("copper-sulfate", 1.596)],
            "[Cu(NH₃)₄]²⁺": [("water", 100), ("copper-sulfate", .319), ("ammonia", .65)],
            "Ni²⁺": [("water", 100), ("nickel-sulfate", 3.095)],
            "Co²⁺": [("water", 100), ("cobalt-chloride", 2.597)],
            "Cr₂O₇²⁻": [("water", 100), ("potassium-dichromate", .088)],
            "Fe₄[Fe(CN)₆]₃": [("water", 100), ("iron-iii-chloride", .003), ("potassium-ferrocyanide", .004)],
        }.items():
            lab.reset()
            for reagent, amount in components:
                (lab.powder if lab.catalog[reagent]["phase"] == "solid" else lab.dose)(reagent, amount)
            spectra[name] = lab.spectrum()
        assert spectra["H₂O"]["au"] == 0
        for key, nm in zip(list(spectra)[1:], (525, 480, 750, 610, 395, 510, 440, 700)):
            assert abs(spectra[key]["nm"] - nm) < 3, key
        return dict(status="passed", library_sha256=hashlib.sha256(DLL.read_bytes()).hexdigest(),
                    campaign=campaign, spectra=spectra, wavelength_nm=[380, 750],
                    titrations=[lab.titration(True), lab.titration(False)])
    finally:
        lab.close()


if __name__ == "__main__":
    result = measure()
    (REPORTS / "Measurements.json").write_text(json.dumps(result, ensure_ascii=False, indent=2)+"\n", "utf8")
    print("CHEMSIM_MEASUREMENTS_PASS", len(result["campaign"]), len(result["spectra"]),
          [trace["endpoint"] for trace in result["titrations"]])
