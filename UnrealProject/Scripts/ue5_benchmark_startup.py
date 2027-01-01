"""Compare repeated catalog parsing with LabSimSubsystem's template on the Release DLL."""
import ctypes as ct
import json
import statistics
import time

from phase5_run import check, core, root, save, sha


def measure():
    check()
    dll = core / "build/msvc_win64/ChemSimCore.dll"
    lib = ct.CDLL(str(dll))
    sim, number = ct.c_void_p, ct.c_int32
    create = lib.chemsim_create_from_memory
    create.argtypes, create.restype = [ct.c_char_p, ct.c_char_p], sim
    clone = lib.chemsim_clone
    clone.argtypes, clone.restype = [sim], sim
    lib.chemsim_vessel_reset.argtypes = [sim, number, ct.c_double]
    lib.chemsim_vessel_configure.argtypes = [sim, number, ct.c_double, number]
    lib.chemsim_destroy.argtypes, lib.chemsim_destroy.restype = [sim], None
    files = [core / "data" / name for name in ("reagents.json", "contracts.json")]
    catalogs = tuple(path.read_bytes() for path in files)
    count = 19

    def batch(cached):
        handles = []
        try:
            start = time.perf_counter_ns()
            if cached:
                handles.append(create(*catalogs))
                if not handles[0]:
                    raise RuntimeError("Template failed to load")
            for _ in range(count):
                vessel = clone(handles[0]) if cached else create(*catalogs)
                if not vessel:
                    raise RuntimeError("Vessel creation failed")
                handles.append(vessel)
                if not (lib.chemsim_vessel_reset(vessel, 0, 22.0) and
                        lib.chemsim_vessel_configure(vessel, 0, 250.0, 1)):
                    raise RuntimeError("Vessel setup failed")
            return (time.perf_counter_ns() - start) / 1e6
        finally:
            for handle in reversed(handles):
                if handle:
                    lib.chemsim_destroy(handle)

    samples = {False: [], True: []}
    for run in range(64):
        for cached in ((False, True) if run % 2 == 0 else (True, False)):
            elapsed = batch(cached)
            if run >= 4:
                samples[cached].append(elapsed)
    result = dict(
        scope="In-memory catalog initialization, reset and configure only. Excludes UE, file reads and teardown.",
        library_sha256=sha(dll), data_sha256={p.name: sha(p) for p in files},
        vessels_per_batch=count, warmup_pairs=4, alternating_pairs=60,
        median_ms={name: round(statistics.median(samples[flag]), 3)
                   for flag, name in ((False, "parse_per_vessel"), (True, "parse_once_and_clone"))},
    )
    save(root / "Reports/Waves/Startup.json", result)
    print(result["median_ms"])


if __name__ == "__main__":
    measure()
