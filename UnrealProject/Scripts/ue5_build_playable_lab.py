"""Run in Unreal Editor, or pass --check-sources to standalone Python."""
import hashlib
import json
import math
import random
import re
import sys
import time
import traceback
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
NEXT = PROJECT.parent
EXPORT = NEXT / "ArtPipeline/Exports"
KIT = NEXT / "ArtPipeline/External/ModernLab"
MAP = "/Game/Maps/L_ChemistryLab"
FBX = {
    "Alpine": EXPORT / "AlpineLab.fbx",
    "Arms": EXPORT / "SK_ChemistArms_UE5.fbx",
    "Glassware": EXPORT / "SM_LabGlasswareAndTools_UE5.fbx",
    "Bench": EXPORT / "SM_LabBenchInstruments_UE5.fbx",
    "RealismKit": EXPORT / "SM_LabRealismKit_UE5.fbx",
    "Environment": KIT / "ModernLabKit.fbx",
}
CATALOG = {r["id"]: r for r in json.loads((PROJECT / "ChemSimData/reagents.json").read_text("utf-8-sig"))}
# Dormant, typed slots. Only the cabinet can check out a physical container.
TRAY = ("clear", "powder", "amber", "powder", "alkali", "clear", "powder", "amber")
TRAY_X, TRAY_Y = 223, 55
PART_FILE = EXPORT / "SM_LabCapsAndParts_UE5.fbx"
ANIMS = sorted((EXPORT / "Anims").glob("*.fbx"))
POSES = {"Anim_Idle_Ready", "Anim_Grip_ReagentBottle", "Anim_Pinch_PipetteDropper",
         "Anim_Turn_BuretteStopcock"}
WAVS = sorted((EXPORT / "Audio").glob("*.wav"))
LOOPS = {"SFX_PourLiquid", "SFX_FizzBubbles", "SFX_Boiling", "SFX_BunsenFlame",
         "SFX_HazardAlarm", "AMB_LabHum", "BGM_Lobby", "BGM_LabCalm", "BGM_LabTension"}
FLASK = "SM_Flask_Erlenmeyer_250ml"
LIQUID = "SM_Flask250_LiquidVolume"
BODIES = ("SM_Bottle_ClearReagent_250ml", "SM_Bottle_AmberNarrow_250ml")
CAPS = ("SM_Cap_GL45_BlueScrew", "SM_Cap_AmberGroundStopper")
SLOT_MESHES = {
    "clear": ("ReagentBottle", BODIES[0], CAPS[0]),
    "amber": ("ReagentBottle", BODIES[1], CAPS[1]),
    "powder": ("PowderJar", "SM_Jar_WideMouthPowder_200g", "SM_Cap_WideRibbed"),
    "alkali": ("AlkaliJar", "SM_Jar_AlkaliOilImmersion_150ml", "SM_Cap_OilSeal"),
}
LAYER = "SM_Flask250_PrecipitateLayer"
BEAKER = "SM_Beaker_Griffin_250ml"
TUBE = "SM_TestTube20"
RACK = "SM_TestTubeRack"
BOAT = "SM_WeighingBoat"
SCALE = "SM_AnalyticalScale"
HOTPLATE = "SM_MagneticHotplate"
BENCH_HULLS = {TUBE, RACK, BOAT, SCALE, HOTPLATE}
# Dimensions and attachment points from build_ue5_gas_and_burner_kit.py, in cm.
LAMP, SNUFFER = "SM_Tool_AlcoholLamp", "SM_Cap_AlcoholSnuffer"
CLAMP, STOPPER = "SM_Tool_TestTubeClamp", "SM_Stopper_DeliveryTube"
TROUGH, WATER = "SM_Station_PneumaticTrough", "SM_Trough_WaterVolume"
GAS_JAR, PLATE, GAS_VOLUME = "SM_Vessel_GasJar", "SM_Cap_GlassPlate", "SM_GasJar_GasVolume"
REALISM_CM = {
    LAMP:(7.6,7.6,10.5), SNUFFER:(3.2,3.2,3.8), CLAMP:(16.5,3.2,1.6),
    STOPPER:(24.4,3.6,18.3), TROUGH:(26.,16.,11.), WATER:(24.7,14.7,10.2),
    GAS_JAR:(6.8,6.8,18.), PLATE:(8.,8.,.3), GAS_VOLUME:(5.9,5.9,17.2),
}
REALISM_SOCKETS = {(LAMP,"cap"):(0,8), (LAMP,"flame"):(0,10.5),
                   (CLAMP,"tube"):(7.05,.8), (STOPPER,"outlet"):(22.2,1.8)}
REALISM_HULLS = REALISM_CM.keys() - {WATER,GAS_VOLUME}
REALISM_POS = {"AlcoholLamp":(-21,-91,95), "TestTubeClamp":(-30,-111,95),
               "GasStopper":(-22,-14,95), "GasCollector":(0,105,95)}
TOOLS = [
    ("GraduatedPipette", "GRADUATED_PIPETTE", "SM_Tool_GraduatedPipette_10ml", {}),
    ("SampleTongs", "METAL_TONGS", "SM_Tool_SpatulaAndTongs", dict(grams=0.)),
    ("BuretteTool", "TITRATION_BURETTE", "SM_Burette_Titration_50ml_Stand", {}),
    ("Bunsen Burner", "BUNSEN_BURNER", "SM_Appliance_BunsenBurner", dict(watts=350)),
    ("Digital pH Probe", "DIGITAL_PH_PROBE", "SM_Fab_DigitalPhProbe", {}),
]
FAB_DIR = EXPORT / "Fab"
FAB_MANIFEST = json.loads((FAB_DIR / "fab_manifest.json").read_text("utf-8-sig")) if (FAB_DIR / "fab_manifest.json").is_file() else {"assets": {}, "textures": []}
REPORT = {"status": "failed", "warnings": [], "map": MAP}
MATS = {}
MESH = {}
TEX = {}


def require(ok, message):
    if not ok:
        raise RuntimeError(message)
    return ok


def sources():
    ids = {r["id"] for r in json.loads((PROJECT / "ChemSimData/reagents.json").read_text("utf-8-sig"))}
    require(len(ids)==len(CATALOG)==102 and {"copper","water","sodium","potassium"}<=ids, "Incomplete cabinet")
    require({r["container"] for r in CATALOG.values()} == set(SLOT_MESHES) == set(TRAY), "Missing storage type")
    require({p.stem for p in ANIMS} == POSES, "Animation source mismatch")
    require({p.stem for p in WAVS} == LOOPS | {"SFX_DropDrip", "SFX_GlassClink",
            "SFX_CapUnscrew", "SFX_PhBeep", "SFX_GlassBreak", "SFX_Blast", "SFX_Drawer",
            "UI_Click", "UI_Back", "UI_Toggle", "UI_Purchase", "UI_Error", "UI_Discovery", "UI_Achievement"}, "Audio source mismatch")
    require(PART_FILE.is_file(), str(PART_FILE))
    models = {}
    for folder, path in FBX.items():
        data = path.read_bytes()
        require(data.startswith(b"Kaydara FBX Binary"), str(path))
        models[folder] = {x.decode() for x in re.findall(rb"([ -~]+)\x00\x01Model", data)}
    require(FBX["Arms"].stem in models["Arms"], "Missing arms")
    glass = models["Glassware"]
    names = {FLASK, LIQUID, "SM_WideReactionDish", "SM_WideDish_LiquidVolume", "SM_SafetyShield", "SM_GlassShards",
             "SM_StockClear_LiquidVolume", "SM_StockAmber_LiquidVolume", *BODIES, *CAPS,
             *(row[2] for row in TOOLS if not row[2].startswith("SM_Fab_"))}
    require(names <= glass, f"Missing meshes {names - glass}")
    hulls = sorted(x[4:-3] for x in glass if x.startswith("UCX_"))
    require(len(hulls) == 22 and set(hulls) <= glass, "Invalid UCX pairs")
    pngs = {f"Plate{i}": ("Prints", EXPORT / f"Plate{i}.png") for i in range(2)}
    for folder, root in (("Textures", EXPORT / "Textures"), ("Environment/Textures", KIT)):
        paths = sorted(root.rglob("*.png"))
        require(paths, str(root))
        for p in paths:
            require(p.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"), str(p))
            require(p.stem not in pngs, f"Duplicate texture {p}")
            pngs[p.stem] = (folder, p)
    require({"T_Nitrile_Normal_DX", "Floor_Albedo", "Floor_Normal"} <= pngs.keys(), "Missing textures")
    REPORT.update(fbx=[str(p) for p in [*FBX.values(), PART_FILE, *ANIMS]], textures=sorted(pngs),
                  reagents=sorted(ids), hulls=hulls)
    audit = json.loads((NEXT / "ArtPipeline/ue5_art_audit_report.json").read_text("utf-8-sig"))
    require(not audit["errors"], str(audit["errors"]))
    dims = audit["LabGlasswareTools_UE5.blend"]["dimensions_m"]
    require(glass.issuperset(dims) and names <= dims.keys(), "FBX and audit disagree")
    bench = audit["LabBenchInstruments_UE5.blend"]["dimensions_m"]
    require(bench.keys() <= models["Bench"] and
            all(f"UCX_{name}_00" in models["Bench"] for name in BENCH_HULLS), "Bench FBX and audit disagree")
    REPORT["bench_meshes"] = sorted(bench)
    required = set(REALISM_CM) | {f"UCX_{name}_00" for name in REALISM_HULLS}
    required.update(f"SOCKET_{name}_{key}" for name,key in REALISM_SOCKETS)
    require(required <= models["RealismKit"], f"Missing RealismKit nodes: {required-models['RealismKit']}")
    REPORT["realism_meshes"] = sorted(REALISM_CM)
    realism = {name:tuple(cm/100 for cm in dims) for name,dims in REALISM_CM.items()}
    for name in ("T_Cotton_Normal_DX", "Worktop_Normal", "T_StainlessBrushed_Normal_DX", "Paint_Normal"):
        require(name in pngs, name)
    REPORT["source_check"] = "passed"
    require(len(pngs) == 24, "Expected 22 PBR and screen maps and 2 prints")
    for key in CATALOG:
        path = EXPORT / "Labels" / f"T_Label_{key}.png"
        require(path.read_bytes()[16:24] == (1024).to_bytes(4,"big")*2, str(path))
        pngs[path.stem] = ("Labels", path)
    REPORT["labels"] = sorted(CATALOG)
    catalog = sorted((EXPORT / "Catalog").glob("*.png"))
    require(len(catalog) == 107 and (EXPORT/"Catalog/Scene_DemoEnd.png").is_file(),
            "Expected the product and icon catalog plus Figma Lucide icons and the Phase 6 demo banner")
    for item in catalog:
        require(item.stem.startswith(("Product_", "Icon_", "Scene_")), item.name)
        pngs[item.stem] = ("Catalog", item)
    REPORT["catalog"] = [item.stem for item in catalog]
    fab_dims = {}
    for name, info in FAB_MANIFEST.get("assets", {}).items():
        path = FAB_DIR / info["fbx"]
        require(path.is_file(), str(path))
        fab_dims[name] = info["dimensions_m"]
    for tname in FAB_MANIFEST.get("textures", []):
        tpath = FAB_DIR / "Textures" / tname
        require(tpath.is_file(), str(tpath))
        pngs[tpath.stem] = ("FabProps/Textures", tpath)
    REPORT["fab_assets"] = sorted(fab_dims)
    return pngs, dims | bench | fab_dims | realism


def warn(message):
    REPORT["warnings"].append(str(message))
    u.log_warning(str(message))


def opt(obj, key, value):
    try:
        obj.set_editor_property(key, value)
        return True
    except Exception as exc:
        warn(f"{key}: {exc}")
        return False


def read(obj, key, default=None):
    try:
        return obj.get_editor_property(key)
    except Exception:
        return default


def enum(cls, *names):
    typ = getattr(u, cls, None)
    for name in names:
        if hasattr(typ, name):
            return getattr(typ, name)
    raise RuntimeError(f"Missing {cls} member {names}")


def task(folder, path):
    t = u.AssetImportTask()
    t.filename, t.destination_path = str(path), "/Game/Art/" + folder
    t.replace_existing_settings = t.automated = t.replace_existing = t.save = True
    if path.suffix.lower() == ".fbx":
        sk = folder == "Arms"
        ui = u.FbxImportUI()
        opt(ui, "automated_import_should_detect_type", False)
        ui.import_mesh = True
        ui.import_as_skeletal = ui.import_animations = sk
        ui.import_materials = ui.import_textures = False
        kind = "FBXIT_SKELETAL_MESH" if sk else "FBXIT_STATIC_MESH"
        if hasattr(getattr(u, "FBXImportType", None), kind):
            ui.mesh_type_to_import = getattr(u.FBXImportType, kind)
        cfg = ui.skeletal_mesh_import_data if sk else ui.static_mesh_import_data
        opt(cfg, "convert_scene_unit", True)
        if sk and path==FBX["Arms"]:
            cfg.normal_import_method=enum("FBXNormalImportMethod","FBXNIM_IMPORT_NORMALS_AND_TANGENTS")
        if not sk:
            if folder == "Glassware":
                # Preserve smooth rolled lips and hard seams at the flat caps.
                cfg.normal_import_method=enum("FBXNormalImportMethod","FBXNIM_IMPORT_NORMALS")
            cfg.combine_meshes = False
            authored = folder in ("Glassware", "Bench", "FabProps", "RealismKit")
            cfg.auto_generate_collision = not authored
            cfg.one_convex_hull_per_ucx = True
            # Standalone parts carry the FBX unit scale on their nodes.
            opt(cfg, "transform_vertex_to_absolute", folder not in ("Glassware","RealismKit") or path == PART_FILE)
            if authored:
                cfg.remove_degenerates = False
        t.options = ui
        if hasattr(u, "FbxFactory"):
            t.factory = u.FbxFactory()
    return t


def imported(t):
    paths = list(t.get_editor_property("imported_object_paths"))
    assets = list(t.get_objects()) if hasattr(t, "get_objects") else []
    if not assets:
        assets = [E.load_asset(p) for p in paths]
    return require([a for a in assets if a], f"No results for {t.filename}")


def cached(path, cls):
    asset = E.load_asset(path) if E.does_asset_exist(path) else None
    return asset if isinstance(asset, cls) else None


def current_source(target, source, cls):
    """Reuse only an editor import whose recorded source digest matches this file."""
    if not E.does_asset_exist(target):
        return None
    tags = {str(k):v for k,v in E.get_tag_values(target).items()}
    records = json.loads(tags.get("AssetImportData") or "[]")
    digest = hashlib.md5(source.read_bytes(),usedforsecurity=False).hexdigest()
    if any(row.get("FileMD5","").lower()==digest for row in records):
        return cached(target,cls)
    return None


def animations(skeleton):
    dest = "/Game/Art/Arms/"
    found = []
    REPORT["cached_animations"]=[]
    for path in ANIMS:
        target = dest + path.stem
        seq=current_source(target,path,u.AnimSequence)
        if seq and read(seq,"skeleton")==skeleton:
            found.append(seq.get_name())
            REPORT["cached_animations"].append(seq.get_name())
            continue
        t = task("Arms", path)
        ui = t.options
        ui.import_mesh = False
        ui.import_as_skeletal = ui.import_animations = True
        ui.skeleton = skeleton
        ui.mesh_type_to_import = enum("FBXImportType", "FBXIT_ANIMATION")
        t.destination_name = path.stem
        AT.import_asset_tasks([t])
        seq = next((a for a in imported(t) if isinstance(a, u.AnimSequence)), None)
        require(seq and read(seq, "skeleton") == skeleton, target)
        if seq.get_name() != path.stem:
            require(E.rename_loaded_asset(seq, target), target)
        require(E.save_loaded_asset(seq, False), target)
        require(cached(target, u.AnimSequence) == seq, target)
        found.append(seq.get_name())
    REPORT["animations"] = found
    require(len(found) >= 4 and set(found) == POSES, str(found))


def audio(force=False):
    names = []
    for path in WAVS:
        target = "/Game/Audio/" + path.stem
        wave = None if force else current_source(target, path, u.SoundWave)
        if not wave:
            t = task("Audio", path)
            t.destination_path = "/Game/Audio"
            AT.import_asset_tasks([t])
            wave = require(cached(target, u.SoundWave), target)
        opt(wave, "looping", path.stem in LOOPS)
        require(E.save_loaded_asset(wave, False), target)
        names.append(wave.get_name())
    REPORT.update(audio=len(names), sounds=names)
    require(set(names) == {p.stem for p in WAVS} and len(names) == len(WAVS), str(names))


def particle_material(kind):
    # Stateless sprites supply normalized age and an independent random RGB
    # triplet. All displacements below are world-space centimetres.
    begin("Particle"+kind, True)
    current.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    current.set_editor_property("refraction_method", u.RefractionMode.RM_NONE)
    current.set_editor_property("used_with_niagara_sprites", True)
    age, seed, uv = node("ParticleRelativeTime"), node("ParticleColor"), node("TextureCoordinate")
    # Some lightweight paths omit NormalizedAge from the vertex factory.
    # Give each sprite its own phased cycle on those paths, on both RHIs.
    period={"Gas":1.24,"Bubbles":.74,"Flame":.32,"PourDroplets":.12,"PrecipitateFall":.65}[kind]
    age=custom(f"return Age>0.00001 ? Age : frac(Clock/{period}+dot(Rand.rgb,float3(13.71,7.27,5.93)));",
               Age=age,Clock=node("Time"),Rand=seed)
    if kind == "Gas":
        drift = custom("""
float a=A*A;
float angle=6.283*R.x+(2.6+R.z*3.)*A;
float dense=saturate(1.-4.*min(C.r,min(C.g,C.b)))*(1.-step(.4,C.b));
float spread=(.14+(3.1+4.8*dense*(1.-H))*A)*(.24+.76*R.y);
float rise=A*(16.5+6.5*R.z+5.*saturate(T*.01))-dense*(1.-H)*10.5*a+.36;
return float3(spread*cos(angle)+.63*sin(A*11.+R.y)*A,spread*sin(angle)-22.*a*H,rise);
""",3,A=age,R=seed,H=scalar("HoodSuction"),T=scalar("TemperatureC"),C=vector("GasPlumeRGB",(.42,.04,.005)))
        opacity=custom("""
float2 q=(UV*2.-1.)/(.24+.78*A);
float theta=6.283*R.y+1.8*A;
float2x2 turn=float2x2(cos(theta),-sin(theta),sin(theta),cos(theta));
float2 p=mul(turn,q);
float curl=sin(4.*p.y+6.*A+R.x*14.)*.20+sin(6.*p.x-3.*A)*.07;
p.x+=curl;
float cloud=1.-smoothstep(.02,.94,length(p*float2(1.05,.72)));
float smoke=.68+.19*sin(5.*p.x+4.*p.y+6.*A)+.13*cos(8.*p.y-5.*A);
return cloud*smoke*smoothstep(0.,.06,A)*(1.-smoothstep(.54,1.,A))*saturate(S)*.95;
""",UV=uv,A=age,S=scalar("GasPlumeOpacity"),R=seed)
        tint=custom("return C*(.30+.14*A);",3,C=vector("GasPlumeRGB",(.42,.04,.005)),A=age)
    elif kind == "PrecipitateFall":
        # The component sits at the liquid floor. One trip per sprite, with
        # enough time for even loose flocs to settle in the 0.65 s tail.
        grain, motion = scalar("Morphology"), scalar("Motion",1.)
        fill_height, radius = scalar("FillHeightCm"), scalar("RadiusCm")
        progress = custom("return saturate(A*lerp(1.,1.85,saturate(G))*(1.+.12*R.z));",
                          A=age,G=grain,R=seed)
        drift = custom("""
float theta=6.2831853*R.x;
float2 axis=float2(cos(theta),sin(theta));
float fall=P*(.28+.72*P);
float sway=M*(.09-.06*G)*sin(8.*P+theta)*sin(3.14159*P);
float2 xy=axis*(.85*sqrt(R.y))+float2(-axis.y,axis.x)*sway;
float inset=min(.48*H,lerp(.22,.075,G));
return float3(xy*max(0.,Radius-inset),lerp(H-inset,inset,fall));
""",3,P=progress,G=grain,R=seed,H=fill_height,Radius=radius,M=motion)
        opacity = custom("""
float size=min(lerp(.94,.52,G),min(H*2.2,Radius*4.2));
float2 q=(UV*2.-1.)/(max(.001,size)*(.7+.3*R.z));
float angle=6.2831853*R.y;
float2 p=mul(float2x2(cos(angle),-sin(angle),sin(angle),cos(angle)),q);
float floc=length(p)+.14*sin(9.*p.x)*cos(8.*p.y);
float facet=abs(p.x)*.85+abs(p.y)*1.18;
float shape=1.-smoothstep(lerp(.42,.78,G),1.,lerp(floc,facet,G));
return shape*(.82+.16*G)*smoothstep(0.,.06,P)*(1.-smoothstep(.87,1.,P));
""",UV=uv,P=progress,G=grain,R=seed,H=fill_height,Radius=radius)
        tint = custom("""
float glint=pow(saturate(1.-abs(UV.x+UV.y-.93)*4.),6.);
float shade=lerp(.30,1.08,saturate(.52+.48*(UV.y-UV.x)));
return C*shade*(.78+.22*R.x)+G*G*glint*(.35+.65*M*pow(saturate(sin(17.*P+6.28*R.z)),4.));
""",3,C=vector("PrecipitateRGB",(1,1,1)),G=grain,UV=uv,R=seed,M=motion,P=progress)
    elif kind == "PourDroplets":
        # Stateless emitter. Project the derivative of the same ballistic arc
        # into the sprite plane, so the long axis turns through the apex.
        drift=custom("""
float angle=6.2831853*R.x;
float3 dir=float3(cos(angle),sin(angle),0.);
float reach=Radius*(.58+.38*R.y);
float h=Height*(.48+.52*R.z);
float3 position=dir*reach*(.26+.74*A)+float3(0,0,.04+4.*h*A*(1.-A));
float3 velocity=.74*reach*dir+float3(0,0,4.*h*(1.-2.*A));
float3 along=velocity-V*dot(velocity,V);
along*=rsqrt(max(dot(along,along),.00001));
float3 across=cross(V,along);
float2 xy=UV*2.-1.;
return position+along*xy.y*.115+across*xy.x*.044;
""",3,A=age,R=seed,UV=uv,V=custom("return normalize(Eye-Pos);",3,Eye=node("CameraPositionWS"),Pos=node("WorldPosition")),Radius=scalar("RadiusCm",1.),Height=scalar("HeightCm",1.))
        opacity=custom("""
float2 q=UV*2.-1.;
return .92*(1.-smoothstep(.54,1.,dot(q,q)))*(1.-smoothstep(.85,1.,A));
""",UV=uv,A=age)
        tint=custom("return .43*C+float3(.71,.93,1.)*(1.12+.55*UV.x);",3,C=vector("StreamTint",(1,1,1)),UV=uv)
    elif kind == "Flame":
        current.set_editor_property("blend_mode",u.BlendMode.BLEND_ADDITIVE)
        drift=custom("""
float angle=6.283*R.x;
float w=(.5+.46*R.y)*(1.-A);
return float3(w*cos(angle)+.4*A*M*sin(7.*A+angle),w*sin(angle),A*(5.6+2.*M*R.z));
""",3,A=age,R=seed,M=scalar("Motion",1.))
        tint=custom("return C*2.4;",3,C=vector("FlameRGB",(.15,.55,1.)))
        opacity=custom("return M*.24*I*(1.-A)*(1.-smoothstep(.01,.96,length(2.*UV-1.)));",
                       I=scalar("FlameIntensity"),UV=uv,A=age,M=scalar("Motion",1.))
    else:
        burst, motion = scalar("SparkBurst"), scalar("Motion",1.)
        surface=scalar("SurfaceMode")
        drift=custom("""
float angle=R.x*6.283;
float2 dir=float2(cos(angle),sin(angle));
if (Top>.5) {
    float p=frac(A*2.+R.y);
    float radial=Radius*(.39+.56*R.y);
    if (Burst>.001 && R.z<.19) {
        float arc=4.*p*(1.-p);
        return float3(dir*radial*(.24+.76*M*p),M*(.44+1.05*R.y)*arc);
    }
    if (Burst>.001 && R.z<.29)
        return float3(dir*radial*.38,M*(.2+2.8*p));
    return float3(dir*radial*(.6+.4*p),-.17+.27*p);
}
float w=Radius*sqrt(R.y)*(.72+.16*sin(11.*A+angle))*(1.-.52*A);
return float3(dir*w,H*(.03+.97*A));
""",3,A=age,R=seed,H=scalar("FillHeightCm"),Radius=scalar("RadiusCm"),Burst=burst,M=motion,Top=surface)
        opacity=custom("""
float2 q=2.*UV-1.;
if (Top>.5 && Burst>.001 && R.z<.29) {
    float p=frac(A*2.+R.y);
    if (R.z>=.19) return .16*Burst*(1.-smoothstep(.05,.61,length(q)))*(1.-p);
    float2 vel=float2(cos(6.283*R.x),sin(6.283*R.x));
    float2 direction=normalize(float2(dot(vel,float2(V.y,-V.x)),3.*(2.*p-1.))+.001);
    float2 u=float2(dot(q,direction),dot(q,float2(-direction.y,direction.x)));
    return Burst*(1.-p)*(1.-smoothstep(.007,.041,length(u*float2(.36,1.))));
}
float life=Top>.5 ? frac(A*2.+R.y) : A;
float radius=(.037+.069*R.y)*(1.+.28*smoothstep(.9,1.,life));
float d=length(q)/radius;
float rim=1.-smoothstep(.09,.27,abs(d-.77));
float glint=1.-smoothstep(.04,.36,length(q/radius+float2(.26,.38)));
return step(.001,Rate)*(.41*rim+.85*glint)*(1.-smoothstep(.88,1.,life));
""",UV=uv,A=age,R=seed,Burst=burst,Rate=scalar("BubbleRateHz"),V=node("CameraVectorWS"),Top=surface)
        tint=custom("return Burst>.001 && Top>.5 && R.z<.19 ? C*4.6 : float3(.74,.88,1.);",
                    3,C=vector("SparkRGB",(1,.35,.03)),R=seed,Burst=burst,Top=surface)
    output("WORLD_POSITION_OFFSET",drift)
    output("EMISSIVE_COLOR",tint)
    output("OPACITY",opacity)
    finish()
    return current


def effects():
    systems = {}
    for name,kind,life,x,y,params,colors in (
        ("NS_LabGasPlume","Gas",1.24,9,10,["GasPlumeOpacity","TemperatureC","HoodSuction"],["GasPlumeRGB"]),
        ("NS_LabBubbles","Bubbles",.74,3,3,["BubbleRateHz","FillHeightCm","RadiusCm","SparkBurst","Motion","SurfaceMode"],["SparkRGB"]),
        # BindParticles adds User.FastPath (bool) and User.EmissionHz (spawn rate).
        ("NS_LabPrecipitateFall","PrecipitateFall",.65,.68,.68,
         ["Morphology","FillHeightCm","RadiusCm","Motion"],["PrecipitateRGB"]),
        ("NS_LabPourDroplets","PourDroplets",.12,.008,.008,["RadiusCm","HeightCm"],["StreamTint"]),
        ("NS_BunsenFlame","Flame",.32,1.35,3.1,["FlameIntensity","Motion"],["FlameRGB"])):
        target="/Game/VFX/"+name
        system=cached(target,u.NiagaraSystem) or E.duplicate_asset(
            "/Niagara/DefaultAssets/Templates/Systems/MinimalLightweight",target)
        emitter=system.get_editor_property("emitter_handles")[0].get_editor_property("stateless_emitter")
        get=emitter.get_editor_property
        renderer=get("renderer_properties")[0]
        renderer.set_editor_property("material",particle_material(kind))
        binding=u.LabLiquidOpticalComponent.bind_particles(system,renderer,params,colors)
        spawn=get("spawn_infos")[0]
        spawn.import_text("(Type=Rate,Rate=(Mode=Binding,ParameterBinding="+binding+"))")
        emitter.set_editor_property("spawn_infos",[spawn])
        for module in get("modules"):
            tag=module.get_class().get_name().split("_")[-1]
            if tag=="InitializeParticle":
                def distribution(key,values):
                    prop=module.get_editor_property(key)
                    prop.import_text("("+values+")")
                    module.set_editor_property(key,prop)
                distribution("lifetime_distribution",f"Min={life},Max={life},Mode=UniformConstant,ChannelConstantsAndRanges=({life})")
                size=f"(X={x},Y={y})"
                distribution("sprite_size_distribution",f"Min={size},Max={size},Mode=NonUniformConstant,ChannelConstantsAndRanges=({x},{y})")
                distribution("sprite_rotation_distribution","Min=0,Max=0,Mode=UniformConstant,ChannelConstantsAndRanges=(0)")
                distribution("color_distribution","Mode=NonUniformRange,Values=((R=0,G=0,B=0,A=1),(R=1,G=1,B=1,A=1)),ChannelConstantsAndRanges=(0,0,0,1,1,1,1,1)")
            elif tag!="SolveVelocitiesAndForces" and module.get_editor_property("module_enabled"):
                module.set_editor_property("module_enabled",False)
        require("User.EmissionHz" in get("spawn_infos")[0].export_text(),name+" rate binding")
        require(E.save_loaded_asset(system,False),target)
        systems[name]=system
    REPORT["vfx"]=sorted(systems)
    return systems


def attach_effect(actor,name,socket,height):
    comp=next(c for c in actor.get_components_by_class(u.NiagaraComponent)
              if c.get_name()==("FlameVfx" if socket=="flame" else "Mouth"))
    # Actor constructors disable automatic activation before registration.
    comp.set_hidden_in_game(False)
    comp.set_asset(VFX[name])
    if socket=="mouth":
        bubbles=next(c for c in actor.get_components_by_class(u.NiagaraComponent) if c.get_name()=="Bubbles")
        bubbles.set_asset(VFX["NS_LabBubbles"])
        fall=next(c for c in actor.get_components_by_class(u.NiagaraComponent)
                  if c.get_name().replace("_","").lower()=="precipitatefall")
        fall.set_editor_property("auto_activate",False)
        fall.set_asset(VFX["NS_LabPrecipitateFall"])
    if not actor.root_component.does_socket_exist(socket):
        comp.set_relative_location(u.Vector(0,0,height),False,True)


def keep_arm_tangents(arms):
    # Interchange can retain previous LOD build flags on a reimport, even
    # when FBXNormalImportMethod explicitly requests the authored tangents.
    editor=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
    settings=editor.get_lod_build_settings(arms,0)
    if settings.recompute_normals or settings.recompute_tangents:
        settings.recompute_normals=False
        settings.recompute_tangents=False
        editor.set_lod_build_settings(arms,0,settings)
    actual=editor.get_lod_build_settings(arms,0)
    require(not actual.recompute_normals and not actual.recompute_tangents,
            "Skeletal mesh is discarding the exported tangent frame")
    REPORT["arm_tangents"]="FBX"


def realism_axis():
    # The outlet extends 22.6 cm from the pivot and the plug only 1.8 cm.
    # Recover the authored +X direction after FBX axis conversion.
    box = MESH[STOPPER].get_bounding_box()
    mid = box.min + box.max
    if abs(mid.x) > abs(mid.y):
        return u.Vector(math.copysign(1,mid.x),0,0)
    return u.Vector(0,math.copysign(1,mid.y),0)


def realism_yaw():
    axis = realism_axis()
    return 90.-math.degrees(math.atan2(axis.y,axis.x))


def verify_realism_meshes(editor):
    for name, (x,y,z) in REALISM_CM.items():
        mesh = require(MESH.get(name), "Missing RealismKit mesh " + name)
        bounds = mesh.get_bounding_box()
        size = bounds.max - bounds.min
        require(size.z>0 and abs(bounds.min.z)<size.z*.001 and
                all(abs(actual*z/size.z-expected)<.05
                    for actual,expected in zip(sorted((size.x,size.y)),sorted((x,y)))),
                f"Unexpected RealismKit pivot or dimensions: {name} {bounds}")
        if name in REALISM_HULLS:
            require(editor.get_convex_collision_count(mesh)>=1,"Missing RealismKit UCX " + name)
    # Multi-mesh FBX imports may retain the owner prefix on socket names.
    # Preserve imported sockets and supply the short runtime names in mesh units.
    axis = realism_axis()
    for (name,key),(along,z) in REALISM_SOCKETS.items():
        mesh = MESH[name]
        box = mesh.get_bounding_box()
        units = (box.max.z-box.min.z)/REALISM_CM[name][2]
        socket = mesh.find_socket(key)
        if not socket:
            socket = u.StaticMeshSocket(outer=mesh)
            socket.set_editor_property("socket_name",key)
            mesh.add_socket(socket)
        socket.set_editor_property("relative_location",(axis*along+u.Vector(0,0,z))*units)
        socket.set_editor_property("relative_rotation",u.Rotator())
        socket.set_editor_property("relative_scale",u.Vector(1,1,1))
        require(mesh.find_socket(key),f"{name} missing socket {key}")
    REPORT["realism_sockets"] = [f"{name}.{key}" for name,key in REALISM_SOCKETS]


def import_textures(pngs):
    # Reimporting every catalog image for a map-only edit invalidates streaming
    # data and repeatedly scans unrelated Interchange importers.
    tasks = {}
    for name,(folder,path) in pngs.items():
        tex=current_source("/Game/Art/"+folder+"/"+path.stem,path,u.Texture2D)
        if tex:
            TEX[name]=tex
        else:
            tasks[name]=task(folder,path)
    REPORT["cached_textures"]=len(TEX)
    if tasks:
        AT.import_asset_tasks(list(tasks.values()))
    for name in pngs:
        tex = TEX[name] = imported(tasks[name])[0] if name in tasks else TEX[name]
        props={}
        if name.startswith(("Product_", "Icon_", "Scene_")):
            props.update(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,srgb=True,never_stream=True)
        if name.startswith("T_Label_"):
            # Retain close-up detail without pinning the entire cabinet.
            props.update(compression_settings=u.TextureCompressionSettings.TC_BC7,never_stream=False,srgb=True,
                         mip_gen_settings=enum("TextureMipGenSettings","TMGS_SHARPEN2","TMGS_SHARPEN_2"))
        if "normal" in name.lower():
            props["compression_settings"]=enum("TextureCompressionSettings","TC_NORMALMAP")
        if any(k in name.lower() for k in ("normal", "metallic", "roughness")):
            props["srgb"]=False
        if any(read(tex,k)!=v for k,v in props.items()):
            for k,v in props.items():
                tex.set_editor_property(k,v)
            require(E.save_loaded_asset(tex, False), name)


def preserve_glass_normals(sm, mesh):
    # import_lod defaults to recomputing normals, independently of the FBX
    # normal_import_method on LOD0. Preserve the authored splits at the rim.
    settings = sm.get_lod_build_settings(mesh, 1)
    if settings.recompute_normals:
        settings.recompute_normals = False
        sm.set_lod_build_settings(mesh, 1, settings)
    require(not sm.get_lod_build_settings(mesh, 1).recompute_normals, mesh.get_name())


def import_glass_lod(sm, mesh, source, reuse=False):
    if not reuse or sm.get_lod_count(mesh)<2:
        require(sm.import_lod(mesh,1,str(source))==1,"LOD import "+source.stem)
        require(sm.set_lod_screen_sizes(mesh,[1.,.30]),"LOD screen size "+source.stem)
    if not source.stem.endswith("LiquidVolume"):
        preserve_glass_normals(sm,mesh)
    levels=[mesh.get_num_triangles(i) for i in range(2)]
    require(0<levels[1]<.56*levels[0],"LOD triangles "+source.stem+" "+str(levels))
    REPORT.setdefault("glass_lods",{})[source.stem]=levels


def imports(pngs):
    import_textures(pngs)
    groups = {}
    for folder, path in FBX.items():
        dest = "/Game/Art/" + folder
        existing = [E.load_asset(p) for p in E.list_assets(dest)] if E.does_directory_exist(dest) else []
        if folder == "Environment" and len([a for a in existing if isinstance(a, u.StaticMesh)]) >= 10:
            assets = existing
        else:
            t = task(folder, path)
            AT.import_asset_tasks([t])
            assets = imported(t)
        if folder == "Arms":
            arms = require(cached(dest + "/" + path.stem, u.SkeletalMesh), "No arms")
            skeleton = require(cached(dest + "/" + path.stem + "_Skeleton", u.Skeleton), "No skeleton")
            require(read(arms, "skeleton") == skeleton, "Arms skeleton mismatch")
            keep_arm_tangents(arms)
            animations(skeleton)
            groups[folder] = [arms]
        else:
            groups[folder] = [a for a in assets if isinstance(a, u.StaticMesh)]
    parts = (*CAPS, "SM_Cap_WideRibbed", "SM_Burner_AirMixCollar")
    glass = groups["Glassware"]
    parts += ("SM_Cap_OilSeal", "SM_Burette_StopcockValve", "SM_Tool_ElectrodeWand", LAYER)
    t = task("Glassware", PART_FILE)
    AT.import_asset_tasks([t])
    glass.extend(a for a in imported(t) if isinstance(a, u.StaticMesh) and a not in glass)
    fab_meshes = []
    REPORT["cached_fab_meshes"] = []
    for name, info in FAB_MANIFEST.get("assets", {}).items():
        source = FAB_DIR / info["fbx"]
        target = "/Game/Art/FabProps/" + name
        # UE's legacy atomic reimport of an Interchange volume can weld
        # sub-millimetre rings before conversion to cm. Reuse only a verified
        # match to the FBX recorded by the editor, never a name-only hit.
        mesh=current_source(target,source,u.StaticMesh)
        if mesh:
            fab_meshes.append(mesh)
            REPORT["cached_fab_meshes"].append(name)
            continue
        ft = task("FabProps", source)
        AT.import_asset_tasks([ft])
        fab_meshes.extend(a for a in imported(ft) if isinstance(a, u.StaticMesh))
    groups["FabProps"] = fab_meshes
    for a in glass + groups["Bench"] + groups["RealismKit"] + groups["Alpine"] + fab_meshes:
        name = a.get_name()
        if "SM_" in name and "UCX_" not in name and "SOCKET_" not in name:
            MESH[name[name.rfind("SM_"):]] = a
    sm = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    # Keep the authored collision, sockets and 128-sided silhouette close up.
    # The screen-size threshold uses the enclosing sphere, so tall bottles
    # return to the full mesh before their rim reaches 250 px at 1080p.
    for source in sorted((EXPORT/"GlassLOD1").glob("*.fbx")):
        mesh=require(MESH.get(source.stem),"No LOD parent "+source.stem)
        import_glass_lod(sm,mesh,source)
    require(len(REPORT["glass_lods"])==10,"Ten glass LODs required")
    verify_realism_meshes(sm)
    REPORT["cap_meshes"] = {name: require(MESH.get(name), name).get_path_name() for name in parts}
    merged_children = []
    for name in REPORT["hulls"]:
        if name not in MESH:
            merged_children.append(name)
            continue
        if hasattr(sm, "get_convex_collision_count"):
            require(sm.get_convex_collision_count(MESH[name]) >= 1, "Missing convex collision " + name)
    for name in BENCH_HULLS:
        require(name in MESH and sm.get_convex_collision_count(MESH[name]) >= 1, "Missing bench collision " + name)
    for name, info in FAB_MANIFEST.get("assets", {}).items():
        mesh = require(MESH.get(name), "Missing Fab mesh " + name)
        bounds = mesh.get_bounding_box()
        size = bounds.max - bounds.min
        require(all(abs(cm-100*m)<.05 for cm,m in zip((size.x,size.y,size.z),info["dimensions_m"])),
                f"Fab mesh dimensions (cm) {name} {size}, expected {info['dimensions_m']} m")
        if not info.get("visual_only"):
            require(name in MESH and sm.get_convex_collision_count(MESH[name]) >= 1, "Missing Fab collision " + name)
    missing = set(REPORT["bench_meshes"]) - MESH.keys()
    require(not missing, f"Missing bench meshes: {sorted(missing)}")
    REPORT["merged_children"] = merged_children
    for required_mesh in (FLASK, LIQUID, BODIES[False], BODIES[True], "SM_Burette_Titration_50ml_Stand",
                          "SM_Appliance_BunsenBurner", "SM_Appliance_DigitalPhProbe", "SM_Tool_SpatulaAndTongs"):
        require(required_mesh in MESH, "Missing required glassware mesh: " + required_mesh)
    REPORT["mesh_counts"] = {k: len(v) for k, v in groups.items()}
    return groups


def color(hexcode):
    def linear(i):
        v = int(hexcode[i:i+2], 16) / 255
        return v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
    return u.LinearColor(*(linear(i) for i in (0, 2, 4)), 1)


def node(kind, **props):
    global row
    x = -480 if kind == "Custom" else -1050
    n = MEL.create_material_expression(current, getattr(u, "MaterialExpression" + kind), x, row)
    row += 210
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def scalar(name, value=0.0):
    return node("ScalarParameter", parameter_name=name, default_value=value)


def vector(name, rgb):
    return node("VectorParameter", parameter_name=name, default_value=u.LinearColor(*rgb, 1))


def custom(code, size=1, **pins):
    inputs = []
    for name in pins:
        pin = u.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    n = node("Custom", code=code, inputs=inputs,
             output_type=enum("CustomMaterialOutputType", "CMOT_FLOAT" + str(size)))
    for name, src in pins.items():
        require(MEL.connect_material_expressions(src, "", n, name), "Custom pin " + name)
    return n


def output(prop, src):
    if isinstance(src, (int, float)):
        src = node("Constant", r=float(src))
    elif isinstance(src, str):
        src = node("Constant3Vector", constant=color(src))
    require(MEL.connect_material_property(src, "", enum("MaterialProperty", "MP_" + prop)),
            current.get_name() + " " + prop)


def begin(name, translucent=False):
    global current, row
    row = 0
    folder, asset = "/Game/Materials", "M_Lab" + name
    if name.startswith("Label_"):
        folder, asset = folder + "/Labels", "M_" + name
    path = folder + "/" + asset
    current = (E.load_asset(path) if E.does_asset_exist(path) else
               AT.create_asset(asset, folder, u.Material, u.MaterialFactoryNew()))
    require(isinstance(current, u.Material), path)
    MATS[name] = current
    MEL.delete_all_material_expressions(current)
    current.set_editor_property("blend_mode", enum("BlendMode", "BLEND_TRANSLUCENT" if translucent else "BLEND_OPAQUE"))
    # Reimports reuse the asset. A sky must stay unlit through every editor update.
    current.set_editor_property("two_sided", translucent)
    current.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT if name=="AlpineSky"
                                else u.MaterialShadingModel.MSM_DEFAULT_LIT)
    if translucent:
        if name in ("AmberGlass","BorosilicateGlass"):
            current.set_editor_property("allow_translucent_custom_depth_writes",True)
            current.set_editor_property("opacity_mask_clip_value",.002)
        current.set_editor_property("translucency_lighting_mode", enum("TranslucencyLightingMode", "TLM_SURFACE"))
        ref = getattr(u, "RefractionMode", None)
        if hasattr(ref, "RM_INDEX_OF_REFRACTION"):
            opt(current, "refraction_method", ref.RM_INDEX_OF_REFRACTION)


def finish():
    if hasattr(MEL, "layout_material_expressions"):
        MEL.layout_material_expressions(current)
    MEL.recompile_material(current)
    require(E.save_loaded_asset(current, False), current.get_name())


def refraction(index, fast):
    output("REFRACTION", custom("return lerp(RefractiveIndex, 1.0, step(0.5, FastPath));",
                                RefractiveIndex=index, FastPath=fast))


def optics_source(name):
    return (NEXT / "Reports/Optics59" / (name + ".hlsl")).read_text(encoding="utf8")


def optical_surface(name, colored=True):
    begin(name, True)
    current.set_editor_property("two_sided", False)
    current.set_editor_property("refraction_method", u.RefractionMode.RM_NONE)
    if colored:
        current.set_editor_property("blend_mode", enum("BlendMode", "BLEND_TRANSLUCENT_COLORED_TRANSMITTANCE"))


def transmit(t, light):
    bsdf = node("SubstrateUnlitBSDF")
    u.LabLiquidOpticalComponent.wire_optical_bsdf(bsdf, t, light, None, None)
    output("FRONT_MATERIAL", bsdf)


def glass_material(amber, fast, delivery=False):
    name = "AmberGlass" if amber else "BorosilicateGlass"
    optical_surface("DeliveryGlass" if delivery else name + ("_Fast" if fast else ""), not fast)
    if delivery:
        # Only extend straight sections of the authored line. Each elbow and
        # the open bore retain their radius, even as the end changes height.
        output("WORLD_POSITION_OFFSET", custom("""
float along=max(abs(P.x),abs(P.y))*LocalToCm;
float reach=saturate((along-1.8)/9.4);
float z=P.z*LocalToCm;
float up=saturate((z-14.4)/1.5);
float foot=reach*(1.-saturate((z-2.3)/13.6));
return float3(Shift.xy*reach,Shift.z*foot+Lift*up);
""",3,P=node("LocalPosition"),Shift=vector("TubeShift",(0,0,0)),
            LocalToCm=scalar("LocalToCm",1.),Lift=scalar("TubeLift")))
    current.set_editor_property("allow_translucent_custom_depth_writes", True)
    current.set_editor_property("opacity_mask_clip_value", .002)
    n, v = node("PixelNormalWS"), node("CameraVectorWS")
    incidence = custom("return max(abs(dot(normalize(N),V)),.35*(1.-smoothstep(.2,.8,P.z)));", N=n, V=v, P=node("LocalPosition"))
    # Two narrow reflected light cards in the room. Project the reflected ray
    # onto vertical planes, fading the ends and excluding base and top faces.
    # The inner mesh must not repeat the bright strip reflected by the outer wall.
    # A binary sign on a nearly flat bottom changes per triangle on the
    # moulded base. Fade the outer-wall lobe using the local glass axis.
    outer=custom("""
float3 axis=normalize(Axis);
float3 radial=(P-O)-axis*dot(P-O,axis);
float face=dot(normalize(N),radial/max(length(radial),.001));
float foot=abs(dot(normalize(N),axis));
return smoothstep(-.035,.14,face)*(1.-smoothstep(.63,.96,foot));
""",N=n,P=node("WorldPosition"),O=node("ObjectPositionWS"),Axis=node("ObjectOrientation"))
    cards=custom("""
float3 R=reflect(-V,normalize(N));
float2 xy=R.xy/max(length(R.xy),.001);
float distance=abs(xy.x+.16);
float aa=max(fwidth(distance),.002);
float stroke=1.-smoothstep(.008,.028+aa,distance);
float haze=exp(-17.*distance);
float mask=(1.-smoothstep(.51,.94,abs(R.z)))*(1.-smoothstep(.45,.91,abs(N.z)));
float grazing=pow(1.-saturate(abs(dot(N,V))),4.);
float thick=smoothstep(.31,.88,abs(N.z));
// Suppress facets on the thick bottom bevel; keep a legible hose silhouette.
float3 rim=ClearGlass*float3(.043,.124,.147)*grazing*(1.-.78*thick);
float3 strip=mask*(.31*stroke+.047*haze)*(R.y<0 ? float3(.68,.86,1.) : float3(1.,.96,.87));
// A bent delivery line has no common cylinder axis. Preserve its contour
// against bright labels and dark benches, including the horizontal span.
float3 hose=float3(.10,.27,.31)*(.36+.64*grazing)+float3(.29,.37,.40)*smoothstep(.62,.92,abs(N.z));
return Key*lerp(Outside*(rim+strip),hose,TubeRim);
""",3,V=v,N=n,Outside=outer,TubeRim=scalar("TubeRim",float(delivery)),Key=scalar("Incident",1.),ClearGlass=node("Constant",r=float(not amber)))
    # Slab integrates the oblique path itself, so feed normal incidence there.
    wall = custom(optics_source("Glass"), 4,
        Tint1mm=vector("Tint1mm", (.88,.51,.18) if amber else (.996,.9993,.9998)),
        SilverMirrorCoverage=scalar("SilverMirrorCoverage"),
        Noise01=custom("return frac(52.982*frac(dot(floor(P*110),float3(.067,.0058,.113))));",P=node("LocalPosition")),
        IOR=scalar("GlassIOR",1.47), NoV=incidence if fast else node("Constant",r=1.),
        WallMm=scalar("WallMm",2.), FastPath=scalar("FastPath",float(fast)))
    if fast:
        cube=node("TextureSample",texture=E.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap"),
                  sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        require(MEL.connect_material_expressions(node("ReflectionVectorWS"),"",cube,"UVs"),"glass cubemap")
        fres=(custom("return .22+.72*pow(1.-saturate(abs(dot(N,V))),3.);",N=n,V=v) if delivery else
              custom("return lerp(.0024,.036+.964*pow(1-saturate(C),5),Side);",C=incidence,Side=outer))
        current.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT_COLORED_TRANSMITTANCE)
        t=custom("return W.rgb*(1.-F);",3,W=wall,F=fres)
        light=custom("""
float3 dir=reflect(-V,normalize(N));
float side=1.-smoothstep(.58,.97,abs(N.z));
float strip=pow(saturate(1.-abs(abs(dir.y)-.89)),86.)*saturate(1.-abs(dir.z));
return (.06+.94*side)*(.14*min(Env.rgb,1.5)*F+.17*strip*sqrt(F))+.045*W.rgb*(1.-W.b)+Cards;
""",3,Env=cube,W=wall,F=fres,N=n,V=v,Cards=cards)
        transmit(t,light)
    else:
        current.set_editor_property("translucency_lighting_mode",
            enum("TranslucencyLightingMode","TLM_SURFACE_PER_PIXEL_LIGHTING"))
        current.set_editor_property("is_thin_surface",True)
        slab=node("SubstrateSlabBSDF")
        mfp=custom("return -.01/log(clamp(W.rgb,1e-5,.99999));",3,W=wall)
        u.LabLiquidOpticalComponent.wire_optical_bsdf(slab,mfp,vector("Diffuse",(0,0,0)),
            custom("return W.a;",W=wall),custom("return lerp(.0024,Base,Outside);",
                3,Base=vector("F0",(.036,.036,.036)),Outside=outer))
        require(any(MEL.connect_material_expressions(cards,"",slab,pin)
                    for pin in ("Emissive Color","EmissiveColor","Emissive")),"Slab light cards")
        output("FRONT_MATERIAL",slab)
    finish()


def liquid_material(fast=False,stock=False):
    optical_surface("StockLiquid" if stock else "Liquid_Fast" if fast else "Liquid_BeerLambert")
    profile=vector("ProfileCm",(8.115,4.1,2.05))
    shape=custom("return float4(0.,S.rgb);",4,S=profile)
    fill=scalar("FillFraction",1.)
    phase=scalar("PhaseFraction",1.)
    up=vector("PlaneUp",(0,0,1))
    levels=custom("return S.x*U.z*float2(F,H);",2,S=profile,U=up,F=fill,H=phase)
    override_lvl=vector("LevelOverride",(0,0,0))
    eff_levels=custom("return O.z>.5 ? O.xy : L;",2,O=override_lvl,L=levels)
    ray=custom("return -normalize(V);",3,V=node("CameraVectorWS"))
    # Front faces only. A ray entering above the fill can still exit through liquid.
    limit=custom("return clamp((Z-P)/max(abs(dot(D,ResolvedView.ViewForward)),.01),0.,80.);",
                 Z=node("SceneDepth"),P=node("PixelDepth"),D=custom("return -V;",3,V=node("CameraVectorWS")))
    if stock:
        point=custom("return (P-C)*K;",3,P=node("LocalPosition"),C=vector("LocalCenter",(0,0,0)),K=scalar("UnitCm",1.))
        local=node("Transform",transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                   transform_type=u.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
        require(MEL.connect_material_expressions(ray,"",local,""),"stock local ray")
        ray=custom("return normalize(D);",3,D=local)
        # Catalog tints are measured through a full central chord.
        a=custom("return -log(clamp(T,.0001,1.));",3,T=vector("StockRGB",(1,1,1)))
        ref=custom("return 2*S.y;",S=profile)
        # The stock MID supplies the same four axial slabs as the CPU fill solver.
        # Path clips each slab to depth and the free surface before summation.
        stops=vector("StockStopsCm",(7.3,7.9,10.8))
        radii=vector("StockRadiiCm",(3.31,3.11,1.89))
        lengths=[]
        for bounds in ("0.,Z.x,R.x,R.x","Z.x,Z.y,R.x,R.y","Z.y,Z.z,R.y,R.z","Z.z,H.x,R.z,R.z"):
            slab=custom("return float4("+bounds+");",4,Z=stops,R=radii,H=profile)
            lengths.append(custom(optics_source("Path"),2,P=point,D=ray,Shape=slab,LimitCm=limit,Up=up,Levels=eff_levels))
        path=custom("return A+B+C+D;",2,A=lengths[0],B=lengths[1],C=lengths[2],D=lengths[3])
    else:
        point=custom("return P-C;",3,P=node("WorldPosition"),C=vector("AxisBase",(0,0,95.32)))
        a_base=vector("AbsorbanceRGB",(0,0,0))
        ref=scalar("RefCm",1.)
        cyl_axis=vector("CylAxis",(0,0,1))
        p_cyl=custom("""
float3 A=normalize(Axis);
float3 Ref=abs(A.y)>.9 ? float3(1.,0.,0.) : float3(0.,1.,0.);
float3 E1=normalize(cross(Ref,A));
float3 E2=cross(A,E1);
return float3(dot(P,E1),dot(P,E2),dot(P,A));
""",3,P=point,Axis=cyl_axis)
        d_cyl=custom("""
float3 A=normalize(Axis);
float3 Ref=abs(A.y)>.9 ? float3(1.,0.,0.) : float3(0.,1.,0.);
float3 E1=normalize(cross(Ref,A));
float3 E2=cross(A,E1);
return float3(dot(D,E1),dot(D,E2),dot(D,A));
""",3,D=ray,Axis=cyl_axis)
        up_cyl=custom("""
float3 A=normalize(Axis);
float3 Ref=abs(A.y)>.9 ? float3(1.,0.,0.) : float3(0.,1.,0.);
float3 E1=normalize(cross(Ref,A));
float3 E2=cross(A,E1);
return float3(dot(U,E1),dot(U,E2),dot(U,A));
""",3,U=up,Axis=cyl_axis)
        diff_rgb=vector("DiffusionRGB",(1,1,1))
        diff_str=scalar("DiffusionStrength",0.)
        swirl=scalar("StirSwirl",0.)
        t_sec=scalar("TimeSec",0.)
        plume_field=custom("""
if (Strength<=.001) return 0.;
float tClosest=clamp(-dot(P.xy,D.xy)/max(dot(D.xy,D.xy),1.e-4),0.,Lim);
float3 Q=P+D*tClosest;
float dSurf=max(0.,Levels.x-dot(Up,Q));
float rWall=max(.25,lerp(S.y,S.z,saturate(Q.z/max(S.x,.1))));
float rNorm=length(Q.xy)/rWall;
// The nearest point on a camera ray changes azimuth by pi as it crosses
// the axis. Fade angular detail to its mean before that singularity.
float ang=atan2(Q.y,Q.x+1.e-5)+T*(1.8+5.5*Swirl)-dSurf*(.9+1.8*Swirl);
float tendril=.68+.32*smoothstep(.025,.32,rNorm)*sin(2.*ang+sin(3.*ang-dSurf*1.4));
float radialFall=1.65+1.45*saturate(Strength)-1.15*saturate(Swirl);
return saturate(Strength*tendril*exp(-dSurf*.38)*exp(-rNorm*rNorm*max(.35,radialFall)));
""",P=p_cyl,D=d_cyl,Lim=limit,Up=up_cyl,Levels=eff_levels,S=profile,Strength=diff_str,Swirl=swirl,T=t_sec)
        a=custom("return Base-log(clamp(Diff,.02,1.))*Plume*.85;",3,Base=a_base,Diff=diff_rgb,Plume=plume_field)
        path=custom(optics_source("Path"),2,P=p_cyl,D=d_cyl,Shape=shape,LimitCm=limit,Up=up_cyl,Levels=eff_levels)
    beer=custom(optics_source("Liquid"),4,PathCm=path,A=a,B=vector("OrganicAbsorbanceRGB",(0,0,0)),
                Turbidity=scalar("Turbidity"),RefCm=ref)
    t=custom("return B.rgb;",3,B=beer)
    # Forward scatter, volumetric meniscus / two-phase interface sheen, and diffusion bloom.
    # Clear channels contribute neither diffuse tint nor a constant opacity.
    if stock:
        radiance=custom("""
float3 direct=B.rgb;
float amount=1.-min(direct.r,min(direct.g,direct.b));
float3 scattered=B.a*Scatter*sqrt(saturate(direct/max(.001,1.-B.a)));
float dPlane=dot(Up,P)-Levels.x;
float wet=step(.001,PathCm.x);
float topHit=wet*smoothstep(-.04,.06,dPlane)*step(dot(Up,D),-.01);
float fresTop=.04+.96*pow(1.-saturate(-dot(D,Up)),4.);
float rimBand=wet*(1.-smoothstep(.02,.16,abs(dPlane)));
float3 sheen=lerp(float3(.86,.94,1.),direct,.85*amount);
float3 surface=Key*sheen*(topHit*(.003*amount+.045*fresTop)+rimBand*.026);
return Key*(.33*scattered+Gain*amount*direct)+surface;
""",3,B=beer,Scatter=vector("ScatterTintRGB",(1,1,1)),Key=scalar("Incident",1.),
            Gain=scalar("Backlight",.10),Up=up,P=point,D=ray,Levels=eff_levels,PathCm=path)
    else:
        radiance=custom("""
float3 direct=B.rgb;
float amount=1.-min(direct.r,min(direct.g,direct.b));
float3 scattered=B.a*Scatter*sqrt(saturate(direct/max(.001,1.-B.a)));
float wet=step(.001,PathCm.x+PathCm.y);
float dTop=dot(Up,P)-Levels.x;
float topHit=wet*smoothstep(-.04,.06,dTop)*step(dot(Up,D),-.01);
float fresTop=.025+.975*pow(1.-saturate(-dot(D,Up)),5.);
float rimBand=wet*(1.-smoothstep(.018,.14,abs(dTop)))*amount;
float hasOrg=step(.04,Levels.x-Levels.y)*step(.02,Levels.y);
float dPhase=abs(dot(Up,P)-Levels.y);
float phaseBand=wet*hasOrg*(1.-smoothstep(.012,.095,dPhase));
float3 plumeGlow=Plume*saturate(1.-Diff)*Key*.15*direct;
float3 surface=Key*(topHit*(.012*amount+.075*fresTop*amount)*(.40+.60*direct)
    +rimBand*.045*(.35+.65*direct)
    +phaseBand*.065*(.45+.55*direct));
return Key*(.50*scattered+Gain*amount*direct)+surface+plumeGlow;
""",3,B=beer,Scatter=vector("ScatterTintRGB",(1,1,1)),Key=scalar("Incident",1.),
            Gain=scalar("Backlight",.10),Up=up_cyl,P=p_cyl,D=d_cyl,Levels=eff_levels,
            PathCm=path,Plume=plume_field,Diff=diff_rgb)
    transmit(t,radiance)
    finish()


def surface_materials():
    for fast in (False,True):
        for amber in (False,True):
            glass_material(amber,fast)
    glass_material(False,True,delivery=True)
    liquid_material(stock=True)

    begin("SilverDeposit")
    current.set_editor_property("blend_mode",u.BlendMode.BLEND_MASKED)
    output("BASE_COLOR",vector("SilverRGB",(.95,.94,.91)))
    output("ROUGHNESS",.105)
    output("METALLIC",1.)
    output("OPACITY_MASK",custom("""
float3 q=floor(P*110);
float noise=frac(52.982*frac(dot(q,float3(.067,.0058,.113))));
return 1.-step(saturate(Coverage),min(noise,.99999));
""",P=node("LocalPosition"),Coverage=scalar("SilverMirrorCoverage")))
    finish()

    optical_surface("WaterLine",False)
    current.set_editor_property("two_sided",True)
    current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    xy=custom("return UV*2-1;",2,UV=node("TextureCoordinate"))
    normal=custom(optics_source("Meniscus"),3,XY=xy,WidthCm=node("Constant",r=.016),
                  RadiusCm=node("Constant",r=1.),RiseCm=node("Constant",r=.016))
    spec=custom("""
float3 n=normalize(lerp(Bent,N,Curve));
float rLen=length(XY);
float phase=T*Motion;
float2 flow=XY+float2(.024*sin(5.1*XY.y+phase*2.1),.019*cos(XY.x*6.7-phase*1.7));
float d=length(flow);
float wave=Ripple*Motion*(sin(d*24.-phase*14.)+.28*cos(dot(flow,float2(9.,-13.))+phase*9.))
    *exp(-d*1.96)*smoothstep(.015,.13,d)*(1.-smoothstep(.73,.98,rLen));
n=normalize(n+float3(flow/max(d,.001)*wave*.16,0.));
float3 r=reflect(-V,n);
n=n.z<0 ? -n : n;
float edge=smoothstep(.955,.992,rLen);
float f=.02+.98*pow(1-saturate(dot(n,V)),5.);
float stripe=pow(saturate(1.-abs(abs(r.y)-.7)),18.);
return float3(f,edge*(.34+.66*stripe),saturate(.32*abs(wave)+.18*wave*wave));
""",3,XY=xy,N=node("PixelNormalWS"),V=node("CameraVectorWS"),Curve=scalar("Curved"),Bent=normal,
        Ripple=scalar("RippleStrength"),T=node("Time"),Motion=scalar("Motion",1.))
    foam=custom("""
float a=atan2(XY.y,XY.x+.00001)-T*Motion*.81;
float radial=length(XY)/max(.001,Radius);
float w=radial-1.-.061*sin(7.*a)-.04*sin(13.*a);
float aa=min(.23,fwidth(radial));
float lip=1.-smoothstep(.04,.12+aa,abs(w));
float beads=length(float2(frac(a*2.864789)-.5,3.5*w+.28*sin(9.*a)));
float bubbles=1.-smoothstep(.045,.16+aa,abs(beads-.31));
// Interrupt the rim where the stream entrains less air. At low resolution
// the averaged beads should still read as scattered foam, not a solid halo.
float coverage=.55+.45*smoothstep(-.6,.7,sin(3.*a+.52)+.6*cos(5.*a));
return Foam*coverage*(.18*lip+.53*bubbles);
""",XY=xy,T=node("Time"),Motion=scalar("Motion",1.),Foam=scalar("Foam"),Radius=scalar("FoamRadius",.18))
    diff=custom("""
float d=length(XY);
float t=T*Motion;
float drift=sin(dot(XY,float2(6.,-4.))+t*1.7)*sin(dot(XY,float2(3.,7.))-t);
return DiffStrength*exp(-d*2.25)*(1.-smoothstep(.78,.99,d))*(.79+.12*drift);
""",XY=xy,DiffStrength=scalar("DiffusionStrength"),T=node("Time"),Motion=scalar("Motion",1.))
    output("EMISSIVE_COLOR",custom(
        "return float3(.56,.66,.77)*(.49+1.25*S.y+1.13*S.z)*(.74+.26*C)+DiffRGB*(.85*D)+float3(.98,1.,1.)*Foam;",
        3,S=spec,C=vector("Transmission",(1,1,1)),DiffRGB=vector("DiffusionRGB",(1,1,1)),D=diff,Foam=foam))
    output("OPACITY",custom(
        "return (1.-smoothstep(.99,1.003,length(XY)))*saturate(.02+.06*S.x+.30*S.y+.26*S.z+.33*D+.69*Foam);",
        S=spec,XY=xy,D=diff,Foam=foam))
    finish()

    optical_surface("Caustic_Projected",False)
    current.set_editor_property("blend_mode",u.BlendMode.BLEND_ADDITIVE)
    current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    current.set_editor_property("used_with_instanced_static_meshes",True)
    def data(index):
        value=node("PerInstanceCustomData",data_index=index)
        interp=node("VertexInterpolator")
        require(MEL.connect_material_expressions(value,"",interp,""),"caustic instance data")
        return interp
    tint=custom("return float3(R,G,B);",3,R=data(0),G=data(1),B=data(2))
    uv=node("TextureCoordinate")
    # Break the ideal annulus into a lit crescent and softer secondary lobe.
    projected=optics_source("Caustic").replace("float r=length(p);", """
float angle=atan2(p.y,p.x+1.e-6);
float r=length(p)+.041*cos(3.*angle)+.016*sin(5.*angle);
""").replace("0.018,fwidth(r)","0.043,fwidth(r)").replace(
        "saturate(0.54+0.46*p.x)", "smoothstep(-.33,.44,p.x)*(.32+.68*saturate(.66+sin(4.*angle)))")
    key,amount=vector("KeyRGB",(1,1,1)),data(3)
    beam=custom(projected,3,UV=uv,
        TransmissionRGB=tint,KeyRGB=key,Motion=scalar("Motion"),
        PhaseRad=custom("return fmod(T,6.283185);",T=node("Time")),Contact=node("Constant",r=1.),
        FillFraction=amount,Gain=scalar("Gain",.39))
    output("EMISSIVE_COLOR",custom("""
float2 p=UV*2.-1.;
float2 q=float2(p.x-.08,p.y+.055);
float broad=exp(-38.*pow(abs(length(q)-.64),2.));
float facet=saturate(.5+.55*sin(6.*p.y+1.6*p.x));
float fade=.18+.65*smoothstep(.0,.64,-p.y)+.21*facet;
return fade*Beam*.65 + .013*Key*Tint*broad*facet*smoothstep(-.2,.6,p.x)*smoothstep(0.,.1,F);
""",3,UV=uv,Beam=beam,Key=key,Tint=tint,F=amount))
    output("OPACITY",1.)
    finish()


def pour_material(fast):
    begin("PourStream_Fast" if fast else "PourStream", True)
    current.set_editor_property("two_sided",False)
    tint=vector("StreamTint",(1.,1.,1.))
    powder=scalar("Powder")
    motion=scalar("Motion",1.)
    uv=node("TextureCoordinate")
    time=node("Time")
    if fast:
        # Separate permutation removes the forward lighting and distortion passes.
        current.set_editor_property("refraction_method",u.RefractionMode.RM_NONE)
        current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    else:
        current.set_editor_property("refraction_method",u.RefractionMode.RM_INDEX_OF_REFRACTION)
        current.set_editor_property("translucency_lighting_mode",
            u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
        # U wraps exactly once. V is arc length in cm, never normalized to the jet.
        output("NORMAL",custom("""
float a=UV.x*6.2831853;
float y=UV.y*.14;
float t=T*Motion;
float u=(y-2.6*t)*6.2831853;
float v=(y-4.1*t)*6.2831853;
float2 slow=float2(sin(3.*a+u+.5*sin(2.*u)),cos(2.*a-u));
float2 quick=float2(sin(5.*a-v),cos(4.*a+v+.7*cos(a-u)));
return normalize(float3((.18*slow+.10*quick)*(1.-P),1.));
""",3,UV=uv,T=time,Motion=motion,P=powder))
        output("ROUGHNESS",custom("return lerp(.045,.75,P);",P=powder))
        output("SPECULAR",custom("return .55*(1.-P);",P=powder))
        output("BASE_COLOR",custom("return Tint*lerp(.22,.72,P);",3,Tint=tint,P=powder))
        output("WORLD_POSITION_OFFSET",custom("""
float a=UV.y*1.9-T*22.;
return float3(sin(a),cos(a*.83),0.)*.018*Motion*(1.-P)*smoothstep(0.,2.8,UV.y);
""",3,UV=uv,T=time,Motion=motion,P=powder))
    rim=node("Fresnel",exponent=3.,base_reflect_fraction=0.)
    if not fast:
        output("REFRACTION",custom("return lerp(1.,1.33,saturate(.25+.75*F)*(1.-P));",F=rim,P=powder))
    # A pair of narrow room reflections along the convex wall.
    stripe=custom("""
float3 r=reflect(-V,normalize(N));
float d=abs(abs(r.y)-.73);
return (1.-smoothstep(.006,.034+fwidth(d)*.42,d))*(1.-.55*abs(r.z));
""",V=node("CameraVectorWS"),N=node("PixelNormalWS"))
    output("EMISSIVE_COLOR",custom("""
float clear=saturate(min(Tint.r,min(Tint.g,Tint.b)));
float3 colored=Tint*(.42+.24*F);
float3 pure=float3(.38,.64,.78)*(.08+.26*F);
float3 body=lerp(colored,pure,clear);
float3 glint=lerp(Tint*.55+float3(.18,.22,.26),float3(.85,.95,1.),clear)*(.14*pow(F,2.4)+.30*S);
return lerp(body+glint,Tint*.72,P);
""",3,Tint=tint,F=rim,S=stripe,P=powder))
    depth=node("DepthFade",fade_distance_default=.26)
    # The water line itself is translucent and absent from scene depth.
    # Blend against its world height as well as the opaque depth buffer.
    output("OPACITY",custom("""
float clear=saturate(min(Tint.r,min(Tint.g,Tint.b)));
float wet=smoothstep(-.03,.24,Pos.z-Surface);
float baseOp=lerp(.62,.11,clear);
float rimOp=lerp(.24,.36,clear)*F;
float specOp=lerp(.14,.34,clear)*S;
return Fade*lerp(wet*saturate(baseOp+rimOp+specOp),.95,P);
""",Tint=tint,F=rim,S=stripe,P=powder,Fade=depth,Pos=node("WorldPosition"),Surface=scalar("SurfaceZ")))
    finish()


def realism_materials():
    for name,tint,metal,rough in (
        ("BrassCollar","CCA259",.91,.28), ("CottonWick","EADDC0",0,.89),
        ("RubberStopper","29292C",0,.72), ("WoodClamp","C18D5C",0,.54),
    ):
        begin(name)
        if name=="WoodClamp":
            output("BASE_COLOR",custom("""
float grain=sin(23.*P.y+3.*sin(.85*P.x)+5.*P.z);
return C*(.94+.055*grain+.034*sin(43.*P.y+grain));
""",3,P=node("LocalPosition"),C=node("Constant3Vector",constant=color(tint))))
        else:
            output("BASE_COLOR",tint)
        output("METALLIC",metal)
        output("ROUGHNESS",rough)
        finish()

    for name,rgb,base_a,fres_a,exp_f,base_k in (
        ("AlcoholFuel","float3(.45,.70,.80)",.05,.14,3.2,.20),
        ("TroughWater","float3(.18,.48,.66)",.06,.14,3.0,.26),
    ):
        begin(name,True)
        current.set_editor_property("refraction_method",u.RefractionMode.RM_NONE)
        current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
        fres=node("Fresnel",exponent=exp_f)
        output("EMISSIVE_COLOR",custom(f"return {rgb}*({base_k}+{1.-base_k:.2f}*R);",3,R=fres))
        output("OPACITY",custom(f"return saturate({base_a}+{fres_a}*R);",R=fres))
        finish()

    optical_surface("GasJarVolume",True)
    current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    # Beer-Lambert colored transmittance for trapped gas and displaced water.
    # Water always drains downwards with a crisp meniscus; gas in air has a
    # softer diffused top boundary and cylindrical chord optical depth.
    layer=custom("""
float z=saturate(.5+.5*(Pos.z-Center.z)/max(Extent.z,.001));
float fromTop=max(step(.5,Water),1.-step(0.,Up.z));
float depth=lerp(z,1.-z,fromTop);
float d=saturate(Fill)-depth;
float cloud=sin(Pos.z*.9+T*.8)*.045+cos(Pos.x*1.3-Pos.y*1.1+T*.5)*.035;
float hardGas=Fill<=0. ? 0. : Fill>=1. ? 1. : smoothstep(-.006,.006,d);
float softGas=Fill<=0. ? 0. : Fill>=1. ? 1. : smoothstep(-.09,.08,d+cloud*.85);
float gas=lerp(softGas,hardGas,step(.5,Water));
float rim=Water*(1.-smoothstep(.001,.014,abs(d)))*step(.005,Fill)*step(Fill,.995);
// Project the rising gas train onto the view ray inside the inverted jar.
if (Flow>0. && Water>.5 && Fill<.97) {
    float3 ray=normalize(V);
    [unroll] for(int i=0;i<9;++i) {
        float h=frac(T*.86+i*.111111);
        float a=i*12.97+h*5.4;
        float3 p=Center+float3(.33*sin(a),.26*cos(a),Extent.z*(2.*h*(1.-Fill)-1.));
        float3 delta=Pos-p;
        float r=length(delta-ray*dot(ray,delta))/(.135+.068*sin(i*7.8)+.04*h);
        rim+=smoothstep(.28,.72,r)*(1.-smoothstep(.77,1.22,r))*1.8;
    }
}
float strat=lerp(1.,lerp(1.22,.56,saturate(depth/max(Fill,.05))),Dense*(1.-step(.5,Water)));
return float4(gas,Water*(1.-hardGas),rim,strat*(.92+cloud*1.2));
""",4,Pos=node("WorldPosition"),Center=node("ObjectPositionWS"),Extent=node("ObjectBounds"),
                 Up=node("ObjectOrientation"),Water=scalar("WaterDisplacement",1.),
                 Fill=scalar("FillFraction"),Dense=scalar("DenseGas",0.),T=node("Time"),
                 Flow=scalar("BubbleFlow",0.),V=node("CameraVectorWS"))
    chord=custom("""
float capMask=smoothstep(.65,.92,abs(N.z));
float sideChord=saturate(abs(dot(N.xy,-V.xy))*rsqrt(max(dot(N.xy,N.xy)*dot(V.xy,V.xy),1e-5)));
return lerp(lerp(.22,1.18,pow(sideChord,.78)),.90,capMask);
""",N=node("PixelNormalWS"),V=node("CameraVectorWS"))
    gas=vector("GasRGB",(.342,.040,.005))
    scale=scalar("OpacityScale",.12)
    tau=custom("""
float3 ag=-log(clamp(C,.002,1.));
float3 tauGas=ag*Scale*Chord*L.w*L.x;
float3 tauWater=float3(.82,.27,.09)*.48*Chord*L.y;
return float4(exp(-min(tauGas+tauWater,16.)),1.-min(exp(-min(tauGas.r,16.)),min(exp(-min(tauGas.g,16.)),exp(-min(tauGas.b,16.)))));
""",4,C=gas,Scale=scale,Chord=chord,L=layer)
    t=custom("return B.rgb;",3,B=tau)
    rad=custom("""
float strength=B.a;
float3 gasRad=B.rgb*strength*.24*smoothstep(.15,.65,strength)*L.x;
float3 waterRad=L.y*float3(.02,.06,.10);
float3 rimRad=L.z*float3(.72,.90,1.)*.52;
return gasRad+waterRad+rimRad;
""",3,B=tau,L=layer)
    transmit(t,rad)
    finish()


def plume_material(flame=False):
    begin("BunsenFlame" if flame else "GasPlume", True)
    # A refracting surface makes the transparent envelope read as a solid
    # object against the window, especially at grazing angles.
    current.set_editor_property("shading_model", enum("MaterialShadingModel", "MSM_UNLIT"))
    current.set_editor_property("two_sided", False)
    if hasattr(getattr(u, "RefractionMode", None), "RM_NONE"):
        opt(current, "refraction_method", u.RefractionMode.RM_NONE)
    if flame:
        current.set_editor_property("blend_mode", u.BlendMode.BLEND_ADDITIVE)
    tint = vector("FlameRGB" if flame else "GasPlumeRGB", (.1,.55,1) if flame else (.42,.04,.005))
    power = scalar("FlameIntensity" if flame else "GasPlumeOpacity")
    if not flame:
        output("WORLD_POSITION_OFFSET",custom("return float3(0,-22.*H*pow(saturate(P.z*.01+.5),2.),0);",3,
               H=scalar("HoodSuction"),P=node("LocalPosition")))
    burst = scalar("BurstLife")
    shape = custom("""
float h=saturate(P.z*.01+.5);
struct VaporNoise {
    float value(float2 p) {
        float2 i=floor(p), f=frac(p);
        f=f*f*(3-2*f);
        float4 q=dot(i,float2(1,57))+float4(0,1,57,58);
        float4 a=frac(sin(q)*43758.5453);
        return lerp(lerp(a.x,a.y,f.x),lerp(a.z,a.w,f.x),f.y);
    }
};
VaporNoise vapor;
float2 uv=float2(P.y*.038+P.x*.017+sin(t+h*7)*.37,h*6-t*1.1);
float n=vapor.value(uv)*1.35+vapor.value(uv*2.3)*.65-1;
if (Life>0.) {
    float phase=1.-Life;
    float2 q=float2(P.y*.031+P.x*.021,h*4.-phase*4.);
    float turbulence=(vapor.value(q)*.72+vapor.value(q*2.3)*.28)-.5;
    float facing=1.-pow(saturate(Rim),.625);
    float vertical=(h-.38-.18*phase)*2.3;
    float radial=1.-facing*facing+vertical*vertical;
    float envelope=1.-smoothstep(.18,.92,radial-.65*turbulence);
    return saturate(envelope*(.68+.4*n+.45*turbulence)*smoothstep(0.,.12,h)*(1.-smoothstep(.9,1.,h)));
}
// Signed distance across the silhouette. Project before applying the
// density profile so a narrow source is visible from either side.
float side=dot(N.xy,float2(-V.y,V.x))*rsqrt(max(dot(V.xy,V.xy),.001));
if (Burn>.5) {
    // Shape the flame inside a cylindrical envelope. A narrow blue foot opens
    // into a rounded body. Only the upper plume bends away from the wick.
    float sway=h*h*(.23*sin(8.*t-6.*h)+.19*sin(14.*t-11.*h)+.18*n);
    float width=(.31+.48*smoothstep(0.,.27,h))*(1.-.83*smoothstep(.24,.94,h));
    float x=abs(side-sway)/max(.08,width*(1.+.11*n));
    float body=exp2(-3.8*x*x)*(1.-smoothstep(.74,1.15,x));
    float edge=1.-smoothstep(.81,.98,abs(side));
    float rise=smoothstep(0.,.085,h)*(1.-smoothstep(.46,.97+.03*sin(17.*t),h));
    return saturate(body*edge*rise*(.75+.17*n+.05*sin(17.*t)));
}
float drift=h*(.36*sin(10.*h-1.7*t)+.26*n);
float width=.26+.68*smoothstep(0.,.48,h)+.22*n;
float x=abs(side-drift)/max(.20,width);
float density=(1.-smoothstep(.08,1.,x))*(1.-smoothstep(.76,1.,abs(side)));
float rise=smoothstep(.014,.046,h)*(1.-smoothstep(.34,.97,h));
return saturate(density*rise*(.82+.54*n));
""", P=node("LocalPosition"), t=custom("return T*M;",T=node("Time"),M=scalar("Motion",1.)), Rim=node("Fresnel", exponent=1.6),
        N=node("PixelNormalWS"), V=node("CameraVectorWS"), Burn=node("Constant", r=float(flame)), Life=burst)
    output("OPACITY", custom("return saturate(S*A);" if flame else "return saturate(S*A*1.15);",S=shape,A=power))
    if flame:
        output("EMISSIVE_COLOR", custom("return lerp(C*3.2,float3(.11,.64,3.8),smoothstep(.33,.63,S));",3,C=tint,S=shape))
    else:
        output("EMISSIVE_COLOR", custom("return lerp(C*(.30+S*.20),C,step(.001,Life));",3,C=tint,S=shape,Life=burst))
    finish()


def materials():
    # Keep the exterior optically stable at normal incidence, with a grazing reflection.
    begin("WindowPane",True)
    opt(current, "refraction_method",u.RefractionMode.RM_NONE)
    output("BASE_COLOR","92B8C5")
    output("ROUGHNESS",.33)
    output("SPECULAR",.48)
    output("OPACITY",custom("""
float band=abs(P.z-151.);
float mask=(1.-smoothstep(12.,12.6,band))+.56*(1.-smoothstep(.32,.59,abs(band-15.6)));
return saturate(.11+.24*R+mask*.38+.10*(1.-smoothstep(90.,177.,P.z)));
""",R=node("Fresnel",exponent=3.5,base_reflect_fraction=.03),P=node("WorldPosition")))
    finish()

    pour_material(False)
    pour_material(True)
    realism_materials()

    begin("Contact",True)
    current.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    opt(current,"refraction_method",u.RefractionMode.RM_NONE)
    output("EMISSIVE_COLOR","000000")
    output("OPACITY",custom("""
float r = length(2*UV-1);
return .20*(1.-smoothstep(.28,1.,r));
""",UV=node("TextureCoordinate")))
    finish()
    surface_materials()

    begin("Fragment",True)
    opt(current,"refraction_method",u.RefractionMode.RM_NONE)
    current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    chip=node("Fresnel",exponent=2.4)
    output("EMISSIVE_COLOR",custom("""
float3 n=normalize(N);
float glint=pow(saturate(dot(n,normalize(float3(-.15,.13,.98)))),20.);
return float3(.08,.12,.145)+float3(.66,.81,.92)*(.41*glint+.92*R);
""",3,N=node("PixelNormalWS"),R=chip))
    output("OPACITY",custom("return .10+.63*R;",R=chip))
    finish()

    begin("MetalDrop")
    output("BASE_COLOR","D9E2EA")
    output("EMISSIVE_COLOR",custom("return float3(.116,.145,.174)+float3(.12,.15,.19)*R;",3,R=node("Fresnel",exponent=1.8)))
    output("METALLIC",.91)
    output("SPECULAR",.72)
    output("ROUGHNESS",.19)
    finish()
    begin("SurfaceFire",True)
    current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    current.set_editor_property("two_sided",False)
    current.set_editor_property("blend_mode",u.BlendMode.BLEND_ADDITIVE)
    opt(current,"refraction_method",u.RefractionMode.RM_NONE)
    drift=scalar("Motion",1.)
    height01=custom("return saturate(P.z*.01+.5);",P=node("LocalPosition"))
    bend=custom("""
float2 radial=L.xy*.01*W;
float jitter=.16*sin(14.*T+H*9.)+.109*cos(23.*T-8.*H);
float2 lean=float2(.08+.21*sin(11.*T-H*4.),.18*cos(9.*T+H*6.));
float taper=1.09-.95*H+.10*sin(6.*H)+M*jitter*H;
return float3(radial*(taper-1.)+H*H*lerp(float2(.04,0.),lean,M),.13*M*sin(13.*T-H*9.)*H);
""",3,L=node("LocalPosition"),H=height01,T=node("Time"),M=drift,W=scalar("WidthCm",1.))
    output("WORLD_POSITION_OFFSET",bend)
    output("EMISSIVE_COLOR",custom("""
float core=smoothstep(.02,.23,H)*(1.-smoothstep(.20,.49,H));
float3 color=C*(2.8-1.1*H)+float3(.6,.31,.12)*core;
return lerp(float3(.22,.32,.75),color,smoothstep(.02,.21,H));
""",3,C=vector("FlameRGB",(1,.31,.03)),H=height01))
    output("OPACITY",custom("""
float life=sin(17.*T-H*11.)*.10+.64;
float edge=1.-smoothstep(.13,.74,F);
return lerp(.57,life,M)*edge*smoothstep(.0,.13,H)*(1.-smoothstep(.51,1.,H));
""",H=height01,M=drift,T=node("Time"),F=node("Fresnel",exponent=1.3)))
    finish()
    # Active targets alone write CustomDepth. Compare depth neighbours at one
    # softened outer edge, before the temporal antialiasing pass.
    begin("FocusOutline")
    current.set_editor_property("material_domain",u.MaterialDomain.MD_POST_PROCESS)
    current.set_editor_property("blendable_location",u.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)
    def scene(value):
        return node("SceneTexture",scene_texture_id=enum("SceneTextureId",*value))
    output("EMISSIVE_COLOR",custom("""
float2 uv=GetDefaultSceneTextureUV(Parameters,13);
float2 dx=float2(GetSceneTextureBufferSize(13).z,0.);
float2 dy=float2(0.,GetSceneTextureBufferSize(13).w);
float coverage=0.;
[unroll] for(int x=-1;x<=1;x++) {
    [unroll] for(int y=-1;y<=1;y++) {
        if(x!=0 || y!=0) {
            float n=SceneTextureLookup(uv+1.72*float2(x*dx.x,y*dy.y),13,false).r;
            coverage+=(x*y==0 ? 1. : .707)*(1.-smoothstep(895.,900.,n))*(1.-smoothstep(Z.r+4.,Z.r+12.,n));
        }
    }
}
float outline=smoothstep(895.,900.,D.r)*smoothstep(0.,.46,coverage/6.828);

float3 sceneColor=S.rgb;
if (Exposure>.001) {
    float2 coord=GetDefaultSceneTextureUV(Parameters,14);
    float2 screen=GetViewportUV(Parameters)-.5;
    float edge=Exposure*smoothstep(.28,.56,length(screen));
    float2 spread=GetSceneTextureBufferSize(14).zw*float2(4.,3.);
    float3 blur=SceneTextureLookup(coord+spread,14,false).rgb+SceneTextureLookup(coord-spread,14,false).rgb;
    spread.x=-spread.x;
    blur+=SceneTextureLookup(coord+spread,14,false).rgb+SceneTextureLookup(coord-spread,14,false).rgb;
    sceneColor=lerp(sceneColor,blur*.19+float3(.08,.028,.014),edge);
}
if (Flash>.001) {
    float2 screen=GetViewportUV(Parameters)-.5;
    float vignette=smoothstep(.16,.62,length(screen));
    sceneColor+=float3(1.,.58,.24)*(Flash*vignette*.28);
}
return lerp(sceneColor,float3(.014,.87,1.36),.82*outline);
""",3,Exposure=scalar("ExposureEdge"),Flash=scalar("ImpactFlash",0.),S=scene(("PPI_POST_PROCESS_INPUT0","PPI_POST_PROCESS_INPUT_0")),D=scene(("PPI_CUSTOM_DEPTH",)),Z=scene(("PPI_SCENE_DEPTH",))))
    finish()
    liquid_material()
    liquid_material(fast=True)

    begin("Precipitate")
    morph = scalar("PrecipitateMorphology")
    grain = custom("""
float2 cell=floor(P.xy*lerp(7.,24.,M));
float fine=frac(52.982*frac(dot(cell,float2(.06711,.00584))));
float clump=frac(52.982*frac(dot(floor(P.xy*3.6),float2(.0813,.0179))));
float curd=smoothstep(.35,.65,M)*(1.-smoothstep(.65,.88,M));
return lerp(fine,lerp(fine,clump,.62),curd);
""", P=node("LocalPosition"),M=morph)
    solid = vector("PrecipitateRGB",(1,1,1))
    facet_normal = custom("""
float cryst=smoothstep(.78,.98,M);
float curd=smoothstep(.32,.68,M)*(1.-cryst);
float amp=.06+.28*cryst*step(.78,G)+.14*curd;
float ang=G*62.83185;
return normalize(float3(cos(ang)*amp,sin(ang)*amp,1.));
""",3,M=morph,G=grain)
    glint = custom("""
float cryst=smoothstep(.80,.98,M);
float gel=1.-smoothstep(.20,.42,M);
float3 n=normalize(N);
float3 facet=normalize(n+float3(cos(G*62.83),sin(G*62.83),0.)*.38);
float spark=cryst*step(.84,G)*pow(saturate(dot(facet,normalize(V+float3(.25,-.35,.90)))),16.);
float rim=gel*pow(1.-saturate(abs(dot(n,V))),3.)*.22;
return spark+rim;
""",M=morph,G=grain,N=node("PixelNormalWS"),V=node("CameraVectorWS"))
    output("BASE_COLOR", custom("return saturate(C*(.78+.34*G)+C*Glint*.55);",3,C=solid,G=grain,Glint=glint))
    output("NORMAL", facet_normal)
    output("ROUGHNESS", custom("return clamp(lerp(.20,.82,smoothstep(.18,.76,M))-.64*smoothstep(.80,1.,M)*step(.80,G)+.08*G,.08,.92);",M=morph,G=grain))
    output("SPECULAR",custom("return .26+.62*smoothstep(.78,1.,M)*smoothstep(.80,1.,G)+.18*(1.-smoothstep(.2,.4,M));",M=morph,G=grain))
    finish()

    for flame in (False, True):
        plume_material(flame)

    def sample(key, tile=(1,1)):
        mode = "NORMAL" if "Normal" in key else "LINEAR_COLOR" if key.endswith(("Metallic","Roughness")) else "COLOR"
        tex = node("TextureSample", texture=TEX[key], sampler_type=enum("MaterialSamplerType","SAMPLERTYPE_"+mode))
        uv = node("TextureCoordinate", u_tiling=float(tile[0]), v_tiling=float(tile[1]))
        require(MEL.connect_material_expressions(uv,"",tex,"UVs"),key)
        return tex

    def swatch(code):
        return node("Constant3Vector",constant=color(code))

    begin("BenchSlate")
    grit = custom("""
float2 cell=floor(P.xy*11.5);
return frac(52.982*frac(dot(cell,float2(.06711,.00584))));
""",P=node("WorldPosition"))
    output("BASE_COLOR",custom("return C*(.98+.04*G);",3,C=swatch("161B22"),G=grit))
    output("ROUGHNESS",custom("return .47+.014*G;",G=grit))
    output("SPECULAR",.26)
    finish()
    for plate in ("Plate0","Plate1"):
        begin(plate)
        output("BASE_COLOR",sample(plate))
        output("ROUGHNESS",.72)
        finish()
    begin("Larch")
    output("ROUGHNESS",.76)
    output("BASE_COLOR",custom("""
float2 q=P.xy+float2(0,P.z*.75);
float growth=q.x*.66+1.35*sin(.015*q.y+.03*q.x)+.43*sin(.12*q.y+.43*q.x);
float board=frac(sin(floor(q.x/15.0)*16.18)*2243.8);
float wood=.81+.26*board+.12*sin(growth)+.055*sin(growth*6.)+.04*sin(growth*10.);
return C*wood;
""",3,P=node("WorldPosition"),C=swatch("A57048")))
    finish()

    begin("AlpineSky")
    current.set_editor_property("two_sided", True)
    current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    current.set_editor_property("is_sky",True)
    # Low material quality only. The sky feeds the real-time skylight capture.
    tint = node("QualitySwitch")
    for pin, rgb in (("Default",(1.,1.,1.)), ("Low",(1.40,1.07,.76))):
        require(MEL.connect_material_expressions(node("Constant3Vector",constant=u.LinearColor(*rgb,1)), "", tint, pin), pin)
    sky_code = (PROJECT/"Scripts/alpine_sky.ush").read_text().replace("return sky;", "return sky * SkyTint;")
    output("EMISSIVE_COLOR",custom(sky_code,3,SkyTint=tint,
                                   V=node("CameraVectorWS"),A=scalar("SolarAngle",.7854),
                                   Atmosphere=node("SkyAtmosphereViewLuminance"),
                                   SunDirection=node("SkyAtmosphereLightDirection")))
    finish()

    # Terrain patches, branch tips and bark only modulate albedo. The light,
    # shadow and distance extinction are shared with the lab and terrace.
    for name,base,roughness in (("Pine","28503B",.84),("Bark","65503F",.90),
                                ("Fern","56834B",.81),("Moss","7C9449",.92)):
        begin(name)
        current.set_editor_property("two_sided",True)
        output("BASE_COLOR",custom("""
float2 p = P.xy + P.z*float2(.52,.79);
float broad = sin(dot(p,float2(.008,.014)) + .78*sin(.028*p.y));
float small = sin(dot(p,float2(-.064,.087)) + .65*sin(.12*p.x));
float tone = .96 + .19*broad + .13*small;
return C*tone*lerp(float3(1.08,1,.78),float3(.88,1.,1.07),saturate(.5+.5*small));
""",3,P=node("WorldPosition"),C=swatch(base)))
        output("ROUGHNESS",roughness)
        output("SPECULAR",.12 if name=="Moss" else .23)
        finish()
    brushed = "T_StainlessBrushed"
    for name,base,metal,normal,rough,tile in [
        ("Floor","Floor_Albedo","Floor_Metallic","Floor_Normal",.38,(8,8)),
        ("Wall","Paint_Albedo",0,"Paint_Normal",.8,(6,2)),
        ("Worktop","Worktop_Albedo","Worktop_Metallic","Worktop_Normal",.50,(3,2)),
        ("Steel","Steel_Albedo","Steel_Metallic",brushed+"_Normal_DX",brushed+"_Roughness",(1,1)),
        ("DarkSteel","35434B",.8,"Steel_Normal",brushed+"_Roughness",(1,1)),
        ("Copper","B86B43",.92,brushed+"_Normal_DX",brushed+"_Roughness",(1,1)),
        ("GloveNitrile","1A7A7A",0,"T_Nitrile_Normal_DX","T_Nitrile_Roughness",(1,1)),
        ("Coat","BFC7CB",0,"T_Cotton_Normal_DX","T_Cotton_Roughness",(2.8,2.8)),
    ]:
        begin(name)
        if name in ("GloveNitrile","Coat"):
            everyday = "BF8465" if name=="GloveNitrile" else "465770"
            cloth = custom("return lerp(Casual,Lab,saturate(Worn));",3,
                           Casual=node("Constant3Vector",constant=color(everyday)),
                           Lab=node("Constant3Vector",constant=color(base)),
                           Worn=scalar("GlovesOn" if name=="GloveNitrile" else "CoatOn",1.))
        albedo = sample(base,tile) if base in TEX else base
        normals = sample(normal,tile)
        surface = sample(rough,tile) if rough in TEX else rough
        if name in ("GloveNitrile","Coat"):
            current.set_editor_property("used_with_skeletal_mesh",True)
            albedo = cloth
            strength = .22 if name=="GloveNitrile" else .3
            normals = custom("return normalize(float3(N.xy*Strength,N.z));",3,
                             N=normals,Strength=node("Constant",r=strength))
            surface = custom("return clamp(.45+.6*(R.r-.41),.38,.52);" if name=="GloveNitrile"
                             else "return clamp(.86+.5*(R.r-.73),.82,.90);",R=surface)
            output("SPECULAR",.32 if name=="GloveNitrile" else .16)
        elif name == "Worktop":
            surface = custom("return lerp(.48,.58,saturate(.50+1.5*(A.g-.767)));",A=albedo)
            normals = custom("return normalize(float3(.32*N.xy,N.z));",3,N=normals)
            output("SPECULAR",.24)
            albedo = custom("return C*(.68+.42*A.g);",3,C=swatch("161B22"),A=albedo)
        elif name == "Floor":
            surface = custom("return lerp(.45,.30,saturate(.50+2.4*(A.g-.745)));",A=albedo)
            albedo = custom("return C*(.22+1.04*A.g);",3,C=swatch("C3CBD3"),A=albedo)
        elif name == "Wall":
            albedo = custom("return C*(.05+A.g);",3,C=swatch("D2D8E0"),A=albedo)
        output("BASE_COLOR",albedo)
        output("METALLIC",sample(metal,tile) if metal in TEX else metal)
        output("NORMAL",normals)
        output("ROUGHNESS",surface)
        finish()
    for name in ("AnalysisScreen","ExitSign","HoodPanel","HotplateScreen","SkyWindow"):
        begin(name)
        if name=="AnalysisScreen":
            output("EMISSIVE_COLOR",custom("""
float3 col=C*2.2;
float x=UV.x*3.;
float val=x<1?RGB.r:(x<2?RGB.g:RGB.b);
float3 tint=x<1?float3(1,.09,.04):(x<2?float3(.08,1,.36):float3(.06,.4,1));
if(UV.y>.91 && UV.y<.95 && frac(x)>.06 && frac(x)<.94)
    col=tint*(frac(x)<.06+.88*val/(1.+val)?4.:.16);
return col;
""",3,C=sample(name+"_Albedo"),UV=node("TextureCoordinate"),RGB=vector("Reading",(0,0,0))))
        elif name=="SkyWindow":
            # The rear glazing looks onto an opaque wall in the imported kit.
            # Give the frosted glass its own exposure, independent of terrace glass.
            current.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
            current.set_editor_property("two_sided",True)
            output("EMISSIVE_COLOR",custom("""
float3 dusk=float3(.007,.019,.043);
float3 tint=lerp(dusk,float3(.51,.64,.78),Daylight);
float strip=1.-smoothstep(11.6,12.,abs(P.z-151.));
return tint*(.37+.63*Sky)+strip*lerp(.006,.067,Daylight);
""",3,Sky=sample(name+"_Albedo"),Daylight=scalar("Daylight",1.),P=node("WorldPosition")))
        else:
            output("EMISSIVE_COLOR",custom("return C*3;",3,C=sample(name+"_Albedo")))
        finish()
    for name,tint in dict(Ceramic="D2D8E0",BlueCap="1557B0",SafetyRed="D03736",SafetyYellow="FFBD23",
                          SafetyGreen="299961",SafetyBlue="297BC6",Rubber="20252A",ScrubberLiquid="33ABB0",
                          Diffuser="E6F5FF",StatusGlow="0BDECE",HeatGlow="FFA030",Ivory="B3BABF",
                          Teal="197D81",Label="FBF8EF").items():
        begin(name)
        output("BASE_COLOR",tint)
        output("ROUGHNESS",.65 if name=="Ivory" else .34 if name=="Ceramic" else .48)
        if name=="Ivory": output("SPECULAR",.19)
        if name.endswith("Glow") or name=="Diffuser":
            output("EMISSIVE_COLOR",custom("return C*1.9;" if name=="Diffuser" else "return C*3;",3,C=swatch(tint)))
        finish()
    # The four displays have separate, baked digit submeshes. Keep their LCD
    # panels and physical controls while live readings come from the simulation.
    begin("InactiveLCD")
    current.set_editor_property("blend_mode",u.BlendMode.BLEND_MASKED)
    output("OPACITY_MASK",0.)
    finish()
    # Semantic PBR & glowing OLED materials for Fab benchtop laboratory instruments.
    for name,tint,rough,emit in [
        ("FabWhite","D8DEE4",.34,0.), ("FabGrey","7D8792",.42,0.), ("FabDark","242A32",.44,0.),
        ("FabScreen","06090D",.08,0.), ("FabPrint","4A5562",.50,0.),
        ("FabUiWhite","E8F4FF",.25,1.8), ("FabUiCyan","22D3EE",.25,2.6),
        ("FabUiGreen","22C55E",.25,2.4), ("FabUiRed","F97316",.25,2.6), ("FabUiAmber","F59E0B",.25,2.2),
    ]:
        begin(name)
        output("BASE_COLOR",tint)
        output("ROUGHNESS",rough)
        if name=="FabScreen":
            output("SPECULAR",.65)
        if emit > 0:
            output("EMISSIVE_COLOR",custom(f"return C*{emit};",3,C=swatch(tint)))
        finish()
    for name,info in FAB_MANIFEST.get("assets",{}).items():
        maps = info.get("pbr_maps")
        if not maps:
            continue
        short = "FabPBR_" + name.removeprefix("SM_Fab_")
        begin(short)
        output("BASE_COLOR",sample(Path(maps["BaseColor"]).stem))
        if "Metallic" in maps:
            output("METALLIC",sample(Path(maps["Metallic"]).stem))
        if "Normal" in maps:
            output("NORMAL",sample(Path(maps["Normal"]).stem))
        if "Roughness" in maps:
            output("ROUGHNESS",sample(Path(maps["Roughness"]).stem))
        finish()
    # Use only the existing elastomer slot. The glass shaft stays rigid and
    # the collar is pinned even on the transfer pipette's shared colour band.
    begin("PipetteBulb")
    output("BASE_COLOR",vector("BulbColor",(.63,.038,.025)))
    output("ROUGHNESS",.56)
    squeeze=custom("""
float z=(L.z-Shape.x)/max(.0001,Shape.y);
float k=Pressure*smoothstep(Shape.z,Shape.z+.035,z);
float3 delta=P-C;
float3 radial=delta-N*dot(delta,N);
return -.23*k*radial;
""",3,L=node("LocalPosition"),P=node("WorldPosition"),C=node("ObjectPositionWS"),
        N=node("ObjectOrientation"),Pressure=scalar("BulbPressure"),Shape=vector("BulbShape",(0,1,.84)))
    output("WORLD_POSITION_OFFSET",squeeze)
    finish()
    for key in CATALOG:
        begin("Label_"+key)
        # Preserve fine black strokes after linear mip filtering on the shelf.
        # Base ink density on the brightest channel to retain the hazard colours.
        output("BASE_COLOR",custom("""
float peak=max(C.r,max(C.g,C.b));
return .68*C*smoothstep(.16,.94,peak)*smoothstep(.05,.85,peak);
""",3,C=sample("T_Label_"+key)))
        output("SPECULAR",.055)
        output("ROUGHNESS",.82)
        finish()
    REPORT["materials"] = sorted(MATS)


def assign(groups):
    mapping = {
        "nitrile": "GloveNitrile", "bead": "GloveNitrile", "cotton": "Coat",
        "amber": "AmberGlass", "borosilicate": "BorosilicateGlass", "glass": "BorosilicateGlass",
        "liquid": "Liquid_BeerLambert", "bluepolymer": "BlueCap", "safetyblue": "BlueCap",
        "stainless": "Steel", "steel": "Steel", "chrome": "Steel", "worktop": "Worktop",
        "graphite": "Worktop", "rubber": "Worktop", "teal": "GloveNitrile",
    }
    mapping.update(hdpe="Ivory",rubber="Rubber",graphite="DarkSteel",lcd="StatusGlow",silicone="SafetyRed",
                   paperlabel="Label",ceramic="Ceramic",statusglow="StatusGlow")
    kit = {k:k for k in MATS}
    kit.update(Amber="AmberGlass",Chrome="Steel",Glass="BorosilicateGlass",Glove="GloveNitrile",Window="SkyWindow")
    REPORT["bounds"] = {}
    REPORT["kit_slots"] = {}
    for folder, meshes in groups.items():
        sk = folder == "Arms"
        for mesh in meshes:
            if not sk:
                b = mesh.get_bounding_box()
                REPORT["bounds"][mesh.get_name()] = [round(v,5) for pt in (b.min,b.max) for v in (pt.x,pt.y,pt.z)]
            prop = "materials" if sk else "static_materials"
            slots = list(mesh.get_editor_property(prop))
            for i, slot in enumerate(slots):
                label = str(read(slot, "material_slot_name", "")).lower()
                if label == "mi_paperlabel_uv":
                    slot.set_editor_property("material_slot_name","PaperLabel_UV")
                    slots[i] = slot

                key = next((v for k, v in mapping.items() if k in label), "Coat" if sk else "Wall")
                if folder == "RealismKit":
                    slot_name = label.replace("_","")
                    if mesh.get_name().endswith(GAS_VOLUME):
                        key = "GasJarVolume"
                    elif mesh.get_name().endswith(WATER):
                        key = "TroughWater"
                    elif mesh.get_name().endswith(STOPPER) and "borosilicate" in slot_name:
                        key = "DeliveryGlass"
                    elif "porcelain" in slot_name:
                        key = "Ceramic"
                    elif "brass" in slot_name:
                        key = "BrassCollar"
                    else:
                        key = next((mat for mat in ("CottonWick","AlcoholFuel","RubberStopper","WoodClamp")
                                    if mat.lower() in slot_name),key)
                if folder == "FabProps":
                    mname = mesh.get_name()
                    info = FAB_MANIFEST.get("assets", {}).get(mname, {})
                    if info.get("pbr_maps"):
                        key = "BorosilicateGlass" if "blend" in label else ("FabPBR_" + mname.removeprefix("SM_Fab_"))
                    else:
                        fab_map = [
                            ("housing_white", "FabWhite"), ("housing_grey", "FabGrey"), ("polymer_grey", "FabGrey"),
                            ("housing_dark", "FabDark"), ("rubber_black", "Rubber"), ("stainless_steel", "Steel"),
                            ("ceramic_top", "Ceramic"), ("screen", "FabScreen"), ("gauge_face", "FabUiWhite"),
                            ("ui_white", "FabUiWhite"), ("ui_cyan", "FabUiCyan"), ("ui_green", "FabUiGreen"),
                            ("ui_red", "FabUiRed"), ("ui_amber", "FabUiAmber"), ("ui_grey", "FabPrint"),
                            ("print_grey", "FabPrint"), ("cap_red", "SafetyRed"), ("cap_yellow", "SafetyYellow"),
                            ("cap_blue", "BlueCap"), ("accent_blue", "BlueCap"),
                            ("glass_electrode", "BorosilicateGlass"), ("borosilicate", "BorosilicateGlass"),
                            ("vidrio", "BorosilicateGlass"), ("paperlabel", "Label"),
                            ("liquid", "Liquid_BeerLambert"), ("precipitate", "Precipitate"),
                            ("soporte", "FabGrey"), ("metal", "DarkSteel"), ("plastic", "FabDark"),
                            ("water", "ScrubberLiquid"),
                        ]
                        key = next((v for k, v in fab_map if k in label), "FabWhite")
                        if (mname in ("SM_Fab_AnalyticalScale","SM_Fab_MagneticHotplate",
                                      "SM_Fab_PhMeterStation","SM_Fab_LabTimer") and
                                "_ui_" in label and "ui_amber" not in label):
                            key = "InactiveLCD"
                if folder == "Alpine":
                    key = next((k for k in ("Pine","Fern","Moss","Bark","Teal","Larch") if k.lower() in label),key)
                    if "steel" in label and mesh.get_name().endswith("Pullout"):
                        # Smooth enamel avoids subpixel brushed-metal bands on the open drawer floor.
                        key="FabGrey"
                    if "borosilicate" in label and mesh.get_name().endswith("TerraceDoor"):
                        key="WindowPane"
                    if "graphite" in label and mesh.get_name().endswith(("Casework","ReagentRiser","SaltTray")):
                        key="BenchSlate"
                if (mesh.get_name().endswith("Tool_GraduatedPipette_10ml") and "silicone" in label) or (
                    mesh.get_name().endswith("TransferPipette") and "teal" in label):
                    key="PipetteBulb"
                if folder == "Environment":
                    suffix = mesh.get_name().split("_")[-1]
                    key = REPORT["kit_slots"][suffix] = kit[suffix]
                    if mesh.get_name().endswith("Hood_Glass"):
                        key="WindowPane"
                for suffix, material in zip((*CAPS, "SM_Cap_WideRibbed", "SM_Burner_AirMixCollar"),
                                            ("BlueCap", "AmberGlass", "BlueCap", "Steel")):
                    if mesh.get_name().endswith(suffix):
                        key = material
                slot.set_editor_property("material_interface", MATS[key])
                slots[i] = slot
            mesh.set_editor_property(prop, slots)
            require(E.save_loaded_asset(mesh, False), mesh.get_name())


def spawn(cls, label, pos, pitch=0, yaw=0):
    actor = require(A.spawn_actor_from_class(cls, u.Vector(*pos), u.Rotator(pitch=pitch, yaw=yaw)),
                    "Cannot spawn " + label)
    actor.set_actor_label(label)
    return actor


def static(mesh, name, pos, scale=(1, 1, 1), mat=None, solid=False):
    actor = spawn(u.StaticMeshActor, name, pos)
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh)
    actor.set_actor_scale3d(u.Vector(*scale))
    if mat:
        comp.set_material(0, MATS[mat])
    comp.set_collision_profile_name("BlockAll" if solid else "NoCollision")
    return actor


def room(environment, alpine, vessel):
    cube = require(E.load_asset("/Engine/BasicShapes/Cube"), "Engine cube")
    def box(name, pos, dims, mat):
        static(cube, name, pos, tuple(d / 100 for d in dims), mat, True)
    box("Ceiling", (-150, 0, 365), (1700, 1200, 10), "Wall")
    box("Floor", (-150, 0, -10), (1700, 1200, 20), "Floor")
    for sign in (-1, 1):
        if sign < 0:
            box("Wall X", (-1005, 0, 180), (10, 1200, 360), "Wall")
        box("Wall Y", (-150, sign*605, 180), (1720, 10, 360), "Wall")
    def barrier(label,pos,size):
        actor=static(cube,label,pos,tuple(v/100. for v in size),None,True)
        actor.set_actor_hidden_in_game(True)
        actor.static_mesh_component.set_visibility(False)
        actor.static_mesh_component.set_cast_shadow(False)
    pane_mesh=E.load_asset("/Engine/BasicShapes/Plane")
    for mid,width in ((-200,800),(500,200)):
        pane=static(pane_mesh,"Low iron glazing",(705,mid,203),(2.30,width/100,1),"WindowPane")
        pane.set_actor_rotation(u.Rotator(pitch=-90),False)
        pane.static_mesh_component.set_cast_shadow(False)
        box("Window base", (705,mid,43), (10,width,86), "Wall")
        box("Window sill", (696,mid,86), (28,width,5), "Steel")
        barrier("Window collision",(705,mid,200),(5,width,230))
    box("Window header", (705,0,339), (10,1200,42), "Wall")
    for y in range(-600,601,200):
        if y in (200,400):
            box("Slider jamb",(703,y,159),(15,8,318),"DarkSteel")
        else:
            box("Window mullion",(703,y,202),(15,6,232),"DarkSteel")
    box("Slider track",(714,300,243),(30,200,6),"DarkSteel")
    box("Terrace soffit",(714,300,281),(20,196,70),"Wall")
    barrier("Terrace floor",(940,335,-11),(480,520,22))
    barrier("View railing",(1172,335,55),(6,516,110))
    for y in (78,592):
        barrier("Side railing",(940,y,55),(480,6,110))
    sky = static(cube,"Alpine sky",(0,0,0),(260,260,260),"AlpineSky")
    sky.set_editor_property("tags",["AlpineSky"])
    sky.static_mesh_component.set_cast_shadow(False)
    def model(suffix):
        return next(m for m in alpine if m.get_name().endswith(suffix))
    def exterior(actor, casts=True):
        actor.set_editor_property("tags",["Grove"])
        actor.static_mesh_component.set_cast_shadow(casts)
    exterior(static(cube,"Meadow floor",(4700,0,-74),(80,160,1),"Moss"))
    for y in range(-2100,2101,1400):
        for x in (1110,1910,2710):
            if y==700 and x==1110:
                exterior(static(model("Meadow"),"Low meadow",(1340,700,-24),(.4,1,1)),False)
                continue
            patch=static(model("Meadow"),"Tall grass",(x,y,-24))
            if (x+y)%3==0: patch.set_actor_rotation(u.Rotator(yaw=180),False)
            exterior(patch,False)
    # Stagger irregular clumps either side of the meadow. Keep the closest
    # stand clear of the terrace and leave a diagonal shaft of morning sun.
    rng=random.Random(2357)
    def spruces(x,y,height,width):
        tree=static(model("FirStand"),"Mountain spruce",(x,y,-26),
                    (width,width*rng.uniform(.77,1.13),height))
        tree.set_actor_rotation(u.Rotator(yaw=rng.uniform(-180,180)),False)
        exterior(tree,x<4200)
    for row in range(4):
        for slot in range(-4,5):
            if (row==0 and abs(slot)<2) or (row in (1,2) and (slot+row)%5==0):
                continue
            x=2310+1020*row+rng.uniform(-380,410)
            y=slot*1390+rng.uniform(-480,480)+row*83
            spruces(x,y,rng.uniform(.41,.84)+row*.068,rng.uniform(.71,1.31))
    for side in (-1,1):
        for depth in (1170,1840):
            spruces(depth,side*rng.uniform(1990,2470),rng.uniform(.62,1.12),rng.uniform(.72,1.03))
    exterior(static(model("Lookout"),"Viewing terrace",(700,335,0)))
    for y,angle in ((124,90),(546,-90)):
        seat=static(model("GardenSeat"),"Larch seat",(953,y,0),solid=True)
        seat.set_actor_rotation(u.Rotator(yaw=angle),False)
        exterior(seat)
    box("Exhibition wall",(400,-575,180),(348,14,360),"Wall")
    plane=E.load_asset("/Engine/BasicShapes/Plane")
    for i in range(2):
        x=318+i*165
        box("Print frame",(x,-565,206),(145,5,145),"DarkSteel")
        poster=static(plane,"Chemistry plate",(x,-561,206),(1.38,1.38,1),f"Plate{i}")
        poster.set_actor_rotation(u.Rotator(roll=90),False)
    cls=u.load_class(None,"/Script/ChemistryLabUE5.LabStationActor")
    def control(kind,mesh,pos,yaw=0):
        actor=spawn(cls,kind,pos,yaw=yaw)
        field(actor,"station_kind",station_kind(kind))
        field(actor,"display_label",kind)
        body=component(actor,"body")
        body.set_static_mesh(mesh)
        body.set_collision_profile_name("BlockAllDynamic")
        REPORT["stations"]=REPORT.get("stations",0)+1
        return actor
    slider=control("TerraceDoor",model("TerraceDoor"),(724,300,0))
    slider.root_component.set_collision_profile_name("BlockAllDynamic")
    control("Locker",model("InsetKey"),(-480,-396,153),90)
    # Same coordinates as the microscope objectives in the AnalysisStation kit.
    microscope=control("Microscope",cube,(-40,480,123),180)
    microscope.set_actor_scale3d(u.Vector(.26,.25,.50))
    microscope.root_component.set_visibility(False)
    microscope.root_component.set_cast_shadow(False)
    def drawers(x,y,yaw):
        for z in (9,36,63):
            control("Drawer",model("Pullout"),(x,y,z),yaw)
    # Bridge the beveled cabinet joints with one continuous 95 cm work surface.
    # Keep the old inserts slightly below the finish so they cannot z-fight it.
    for x,yaw in ((-417,0),(467,180)):
        middle=x+(-25 if yaw==0 else 25)
        box("Filter counter" if yaw==0 else "Precision counter",
            (middle,0,92.5),(60.8,241.5,5),"Worktop")
        for y in (-90,-30,30,90):
            unit=static(model("Casework"),"Laboratory casework",(x,y,-.3),solid=True)
            unit.set_actor_rotation(u.Rotator(yaw=yaw),False)
            drawers(x,y,yaw)
        for dy,name in ((-54,BEAKER),(54,FLASK)):
            vessel_at(vessel,name,(x+(-22 if yaw==0 else 22),dy,95),
                      "Cốc 250 mL" if dy<0 else "Bàn chính")
    stand=control("FilterStand",model("FilterStand"),(-440,91,95))
    fit(stand.root_component,"SM_FilterStand")
    seat_on_bench(stand,stand.root_component)
    # UE mirrors the FBX Y axis, the clamp is at +7 and the dish at -8.5 cm.
    receiver=vessel_at(vessel,BEAKER,(-440,98,96.9),"Receiver")
    field(stand,"filtrate",receiver)
    field(receiver,"filter_stand",stand)
    cake=component(stand,"pilot_light")
    fit(cake,"SM_FilterDeposit","Precipitate",2.13)
    cake.set_relative_location(u.Vector(0,-8.5,2.13)/stand.get_actor_scale3d().z,False,True)
    cake.set_visibility(False)
    # Working fronts on the analysis desk and wash station, clear of the legs.
    # Inset plinths carry the drawer banks down to the floor beneath the kit's desktops.
    box("Analysis front plinth", (0,374,4.5), (178,46,9), "DarkSteel")
    box("Analysis side plinth", (-81,460,4.5), (46,118,9), "DarkSteel")
    box("Wash plinth", (-420,345,4.5), (238,46,9), "DarkSteel")
    box("Wash top rail", (-420,329,91.5), (242,16,5.2), "DarkSteel")
    for x in (-540,-480,-420,-360,-300):
        box("Wash drawer stile",(x,330.5,49),(2.3,13,80),"DarkSteel")
    for x in (-60,0,60):
        drawers(x,347,-90)
    for y in (430,490):
        drawers(-108,y,180)
    for x in (-510,-450,-390,-330):
        drawers(x,324,-90)
    box("Work surface", (0, 0, 92.5), (144, 310, 5), "Worktop")
    # Keep the central aisle clear. Each front has its own 46 cm deep tray.
    def island(x,ys,yaw):
        for y in ys:
            drawers(x,y,yaw)
            case=static(model("Casework"),"Island base",(x,y,-.3),(1,1,1),solid=True)
            case.set_actor_rotation(u.Rotator(yaw=yaw),False)
    island(-65,(-120,-60,0,60,120),180)
    island(65,(-120,-60,0,60,120),0)
    box("Island spine",(0,0,45),(26,300,90),"DarkSteel")
    for x in (-150,-90,-30,30,90,150):
        drawers(x,-331,90)
    box("Hood collision", (0,-420,91), (400,161,8), "Worktop")
    box("Reagent storage", (255, 0, 92.5), (108, 250, 5), "Worktop")
    island(208,(-90,-30,30,90),180)
    cabinet=control("SupplyCabinet",model("SaltTray"),(TRAY_X,TRAY_Y,95))
    cabinet.set_actor_scale3d(u.Vector(1.,len(TRAY)/3.,1.))
    # Dedicated recovery / sample-preparation bench, clear of the sliding door.
    box("Recovery counter",(360,440,92.5),(301.5,60.8,5),"Worktop")
    for x in (240,300,360,420,480):
        case=static(model("Casework"),"Recovery bench",(x,415,-.3),solid=True)
        case.set_actor_rotation(u.Rotator(yaw=-90),False)
        drawers(x,415,-90)
    mortar=control("Mortar",model("Mortar"),(418,441,95))
    fit(mortar.root_component,"SM_Mortar")
    seat_on_bench(mortar,mortar.root_component)
    pestle=component(mortar,"stir_bar")
    fit(pestle,"SM_Pestle",offset=2.15)
    pestle.set_visibility(True)
    pestle.set_relative_rotation(u.Rotator(pitch=22),False,True)
    powder=component(mortar,"pilot_light")
    fit(powder,"SM_FilterDeposit","Ceramic",2.24)
    powder.set_visibility(False)
    system=control("Distiller",model("Distiller"),(312,440,95))
    fit(system.root_component,"SM_Distiller")
    seat_on_bench(system,system.root_component)
    boiling_flask=vessel_at(vessel,"SM_Florence",(288,440,102.5),"RoundFlask")
    water_cup=vessel_at(vessel,BEAKER,(336,440,97),"Receiver")
    field(system,"boiler",boiling_flask)
    field(system,"condensate",water_cup)
    for glassware in (boiling_flask,water_cup):
        field(glassware,"distiller",system)
    for part,shape,material,position in (("stir_bar","SM_WaterDrop","Teal",(24,0,16.96)),
                                          ("pilot_light","SM_BenchPilot","HeatGlow",(7.7,-10.7,7.12))):
        module=component(system,part)
        fit(module,shape,material)
        module.set_relative_location(u.Vector(*position)/system.get_actor_scale3d().z,False,True)
        module.set_visibility(False)
    box("Storage back",(281,0,45),(40,240,90),"Wall")
    # The kit is a collection of local-origin prefab parts. Keep room detail
    # at world zero and translate each furniture group as a unit.
    anchors = {"RoomDetail": (-150, 0, 0), "Hood": (0, -420, -5),
               "StorageLeft": (-300,0,0),
               "EmergencyShower": (-360,-430,0),
               "AnalysisStation": (0, 460, 0), "Sink": (-420, 430, 0),
               "PpeLocker": (-480, -420, 0)}
    placed = 0
    for mesh in environment:
        name = mesh.get_name()
        if name.endswith("AnalysisStation_AnalysisScreen"):
            # A planar screen has no simple collision. Attach an input surface just in front.
            panel=control("ContractDesk",model("InsetKey"),(42,452,159),180)
            panel.set_actor_scale3d(u.Vector(.35,3.55,3.9))
            panel.root_component.set_visibility(False)
        if "_CeilingFixture_" in name:
            for x,y in ((-490,40),(-124,-26),(230,32)):
                static(mesh,name,(x,y,344))
        for prefix, pos in anchors.items():
            if re.search(r"(^|_)" + prefix + r"(_|$)", name):
                piece=static(mesh, name, pos, (17/14,1,1) if prefix=="RoomDetail" else (1,1,1))
                if prefix=="Sink" and name.endswith(("_Chrome","_SafetyBlue","_SafetyRed")):
                    piece.set_editor_property("tags",["LabStationPart","LabFaucet"])
                    piece.static_mesh_component.set_collision_profile_name("BlockAll")
                if name.endswith("AnalysisStation_AnalysisScreen"):
                    piece.set_editor_property("tags",["Monitor","LabStationPart"])
                if name.endswith("RoomDetail_Window"):
                    piece.set_editor_property("tags",["FrostedPanes"])
                    piece.static_mesh_component.set_material(0,MATS["SkyWindow"])
                    piece.static_mesh_component.set_cast_shadow(False)
                placed += 1
                break
    REPORT["kit_parts"] = placed
    if not placed:
        warn("No matching kit parts, using solid architectural shell")


def lighting():
    def light(cls,label,pos,pitch=0,yaw=0):
        actor=spawn(cls,label,pos,pitch,yaw)
        comp=actor.get_component_by_class(u.LightComponentBase)
        comp.set_mobility(u.ComponentMobility.MOVABLE)
        return comp

    def configure(component, **props):
        for key,value in props.items():
            component.set_editor_property(key,value)

    # Match the saved editor view to the 09:00 opening pose in UpdateDaylight.
    sun=light(u.DirectionalLight,"Solar key",(0,0,500),-11.53,161.25)
    configure(sun, atmosphere_sun_light=True, intensity=3.95, use_temperature=True,
              temperature=5300., light_source_angle=6.2, cast_shadows=True, specular_scale=.095,
              dynamic_shadow_distance_movable_light=3900., dynamic_shadow_cascades=3,
              volumetric_scattering_intensity=.36, shadow_bias=.38)
    spawn(u.SkyAtmosphere,"Alpine atmosphere",(0,0,-25))
    sky=light(u.SkyLight,"Alpine skylight",(800,0,380))
    configure(sky, intensity=1.12, real_time_capture=True, cubemap_resolution=64,
              sky_distance_threshold=9200., lower_hemisphere_is_black=True,
              lower_hemisphere_color=u.LinearColor(.073,.081,.095,1))
    sky.set_light_color(u.LinearColor(.83,.91,1.,1.))
    mist=spawn(u.ExponentialHeightFog,"Valley atmosphere",(0,0,-20))
    fog=mist.get_component_by_class(u.ExponentialHeightFogComponent)
    fog.set_mobility(u.ComponentMobility.MOVABLE)
    configure(fog, fog_density=.123, fog_height_falloff=.23,
              fog_inscattering_luminance=u.LinearColor(.55,.83,1.24,1),
              start_distance=630., fog_max_opacity=.79, fog_cutoff_distance=11000.,
              enable_volumetric_fog=True, volumetric_fog_distance=1650.,
              volumetric_fog_extinction_scale=.24, volumetric_fog_scattering_distribution=.32)

    def task_light(label,pos,kelvin,lumens,radius,width,height,pitch,yaw,shadow=False):
        comp=light(u.RectLight,label,pos,pitch,yaw)
        configure(comp, intensity_units=u.LightUnits.LUMENS,intensity=lumens,
                  use_temperature=True,temperature=kelvin,source_width=width,source_height=height,
                  barn_door_angle=57.,barn_door_length=19.,attenuation_radius=radius,
                  # Narrow EV range for the outdoor plate. Calibrate diffuser transmission
                  # separately from source lumens to preserve label and fabric detail.
                  cast_shadows=shadow,diffuse_scale=.042,specular_scale=.018,
                  indirect_lighting_intensity=.048,volumetric_scattering_intensity=.004)
        return comp
    for side in (-1,1):
        strip=light(u.RectLight,"Glass strip "+str(side),(-15,side*94,129),-10,-side*81)
        strip.get_owner().set_editor_property("tags",["LabStrip"])
        configure(strip, intensity_units=u.LightUnits.LUMENS,intensity=3.6,
                  source_width=3.5,source_height=72.,attenuation_radius=138.,
                  cast_shadows=False,specular_scale=1.,diffuse_scale=0.,
                  indirect_lighting_intensity=0.,volumetric_scattering_intensity=0.)
    task_light("Bench key",(-124,-26,331),5300.,2350.,438.,80.,29.,-64,13,True)
    task_light("Preparation light",(230,32,331),5500.,2050.,382.,102.,31.,-83,-42)
    task_light("Analysis light",(-490,40,331),5400.,2250.,376.,102.,31.,-74,-20)
    task_light("Hood task light",(0,-429,256),5200.,310.,244.,200.,28.,-84,90)

    wash=task_light("Sink fill",(-547,328,321),5120.,2010.,808.,243.,110.,-74,125)
    wash.get_owner().set_editor_property("tags",["WashLight"])
    task_light("Rear aisle",(-135,310,325),5200.,2100.,640.,185.,72.,-82,50)
    pp=spawn(u.PostProcessVolume,"Lab exposure",(0,0,0))
    pp.set_editor_property("unbound",True)
    settings=pp.get_editor_property("settings")
    grading = dict(auto_exposure_method=u.AutoExposureMethod.AEM_HISTOGRAM,
                   auto_exposure_min_brightness=.35,auto_exposure_max_brightness=1.25,
                   auto_exposure_bias=.16,auto_exposure_speed_up=4.,auto_exposure_speed_down=3.,
                   motion_blur_amount=0.,bloom_intensity=.11,bloom_threshold=1.4,
                   ambient_occlusion_intensity=.65,ambient_occlusion_radius=53.,
                   ambient_occlusion_radius_in_ws=True,
                   color_contrast=u.Vector4(1.,1.,1.,1.055),
                   color_saturation=u.Vector4(1.,1.,1.,.98),
                   film_shoulder=.27, vignette_intensity=.21)
    for key,value in grading.items():
        settings.set_editor_property("override_"+key,True)
        settings.set_editor_property(key,value)
    pp.set_editor_property("settings",settings)
    capture=spawn(u.BoxReflectionCapture,"Room reflections",(-150,0,180))
    capture.set_actor_scale3d(u.Vector(8.7,6.2,2.0))


def field(actor, names, value):
    errors = []
    for name in names.split():
        try:
            actor.set_editor_property(name, value)
            return
        except Exception as exc:
            errors.append(str(exc))
    raise RuntimeError(f"{actor.get_name()} {names}: {errors}")


def component(actor, names, fallback=False):
    parts = actor.get_components_by_class(u.StaticMeshComponent)
    for key in names.split():
        obj = read(actor, key)
        if isinstance(obj, u.StaticMeshComponent):
            return obj
        for part in parts:
            if part.get_name().lower().replace("_", "") == key.replace("_", ""):
                return part
    if fallback and len(parts) == 1:
        return parts[0]
    raise RuntimeError(f"{names} unavailable on {actor.get_name()}: {[p.get_name() for p in parts]}")


def fit(comp, name, mat=None, offset=0., factor=1.):
    mesh = MESH[name]
    comp.set_static_mesh(mesh)
    require(read(comp, "static_mesh") == mesh, name)
    if mat:
        comp.set_material(0, MATS[mat])
    bounds = mesh.get_bounding_box()
    height = bounds.max.z - bounds.min.z
    require(height > 0, name)
    parent = comp.get_attach_parent()
    inherited = parent.get_world_scale().z if parent else 1.
    scale = factor * DIM[name][2] * 100 / height / inherited
    offset /= inherited
    comp.set_relative_scale3d(u.Vector(scale, scale, scale))
    if comp.get_attach_parent():
        comp.set_relative_location(u.Vector(-scale*(bounds.min.x+bounds.max.x)/2,
                                            -scale*(bounds.min.y+bounds.max.y)/2,
                                            offset-scale*bounds.min.z), False, True)
    return scale * height * inherited


def effect_mesh(actor, flame, height, small=False):
    comp = component(actor, "flame_mesh" if flame else "plume_mesh")
    mesh = E.load_asset("/Engine/BasicShapes/Cylinder")
    comp.set_static_mesh(mesh)
    comp.set_material(0,MATS["BunsenFlame" if flame else "GasPlume"])
    comp.set_visibility(False)
    comp.set_collision_profile_name("NoCollision")
    scale = actor.get_actor_scale3d().z
    width, length = (4,9) if flame else (3.5,15) if small else (6.5,26)
    if actor.root_component.does_socket_exist("flame" if flame else "mouth"):
        height = 0
    if not flame:
        height -= .35
    comp.set_relative_scale3d(u.Vector(width,width,length)/(100*scale))
    comp.set_relative_location(u.Vector(0,0,(height-length*mesh.get_bounding_box().min.z/100)/scale),False,True)


def seat_on_bench(actor, body, surface_z=95.0):
    # FBX root origins vary. Position the visible mesh, not its pivot.
    center, extent, _ = u.SystemLibrary.get_component_bounds(body)
    delta = surface_z - (center.z - extent.z)
    if abs(delta) > .001:
        actor.set_actor_location(actor.get_actor_location() + u.Vector(0,0,delta),False,True)


def contact(actor, body):
    # Store the offset in parent space so drawer and desk placements follow.
    shade = component(actor,"footprint")
    shade.set_static_mesh(E.load_asset("/Engine/BasicShapes/Plane"))
    shade.set_material(0,MATS["Contact"])
    center, extent, _ = u.SystemLibrary.get_component_bounds(body)
    shade.set_world_location(u.Vector(center.x,center.y,center.z-extent.z+.035),False,True)
    shade.set_world_rotation(u.Rotator(),False,True)
    shade.set_world_scale3d(u.Vector(.031*extent.x,.031*extent.y,1.))
    shade.set_collision_profile_name("NoCollision")
    shade.set_editor_property("translucency_sort_priority",-1)


def vessel_at(cls, name, pos, label, station=None, rack_number=0, under_hood=False):
    actor = spawn(cls, f"{label} {rack_number}" if rack_number else label, pos)
    field(actor, "vessel_name", label)
    field(actor, "under_hood", under_hood)
    field(actor, "rack_number", rack_number)
    dish=name=="SM_WideReactionDish"
    field(actor,"wide_dish",dish)
    field(actor,"narrow_neck",name in (FLASK,"SM_Florence"))
    field(actor, "capacity_ml", 650. if dish else 20. if rack_number else 100. if name=="SM_Cylinder100" else 250.)
    if station:
        field(actor, "hotplate", station)
    glass = component(actor, "glass")
    fab_vessels = {
        FLASK: ("SM_Fab_Flask250", "SM_Fab_Flask250_Liquid", "SM_Fab_Flask250_Precipitate", .45),
        BEAKER: ("SM_Fab_Beaker250", "SM_Fab_Beaker250_Liquid", "SM_Fab_Beaker250_Sediment", .40),
        "SM_Cylinder100": ("SM_Fab_Cylinder100", "SM_Fab_Cylinder100_Liquid", "SM_Fab_Cylinder100_Cake", 2.35),
        "SM_Florence": ("SM_Fab_Florence", "SM_Fab_Florence_Liquid", "SM_Cake", .42),
        TUBE: ("SM_Fab_TestTube20", "SM_Fab_TestTube20_Liquid", "SM_Fab_TestTube20_Sediment", .35),
    }
    if name in fab_vessels and all(m in MESH for m in fab_vessels[name][:3]):
        glass_mesh, liquid, layer, offset = fab_vessels[name]
    else:
        glass_mesh = name
        liquid, layer, offset = {
            "SM_WideReactionDish": ("SM_WideDish_LiquidVolume","SM_Beaker250_Sediment",.46),
            "SM_Cylinder100": ("SM_Column","SM_Cake",.8),
            "SM_Florence": ("SM_FlorenceFill","SM_Cake",.4),
            FLASK: (LIQUID, LAYER, .32),
            BEAKER: ("SM_Beaker250_LiquidVolume", "SM_Beaker250_Sediment", .32),
            TUBE: ("SM_TestTube20_LiquidVolume", "SM_TestTube20_Sediment", .18),
        }[name]
    height = fit(glass, glass_mesh)
    seat_on_bench(actor, glass, pos[2])
    contact(actor,glass)
    attach_effect(actor, "NS_LabGasPlume", "mouth", height/actor.get_actor_scale3d().z)
    effect_mesh(actor, False, height, bool(rack_number))
    fit(component(actor, "fluid"), liquid, "Liquid_BeerLambert", offset)
    field(actor, "fast_liquid_material", MATS["Liquid_Fast"])
    field(actor, "curved_cap", MESH["SM_Meniscus"])
    field(actor, "projection_material", MATS["Caustic_Projected"])
    field(actor, "glass_library", [MATS[n+s] for s in ("","_Fast") for n in ("BorosilicateGlass","AmberGlass")])
    silver=component(actor,"silver")
    fit(silver,liquid,"SilverDeposit",offset,.995)
    silver.set_collision_profile_name("NoCollision")
    silver.set_visibility(False)
    sediment = component(actor, "precipitate")
    fit(sediment, layer, "Precipitate", offset, 2.16 if dish else 1.)
    for prop,base,material in (("metal_bead","Sphere","MetalDrop"),("surface_flame","Sphere","SurfaceFire"),("water_line","Plane","WaterLine")):
        unit=component(actor,prop)
        unit.set_static_mesh(E.load_asset("/Engine/BasicShapes/"+base))
        unit.set_material(0,MATS[material])
        unit.set_collision_profile_name("NoCollision")
        unit.set_visibility(False)
        unit.set_relative_scale3d(u.Vector(.01,.01,.01))
    parts=component(actor,"fragments")
    fit(parts,"SM_GlassShards","Fragment",.05,1.65 if dish else .26 if rack_number else 1.)
    parts.set_visibility(False)
    sediment.set_visibility(False)
    sediment.set_collision_profile_name("NoCollision")
    REPORT["vessels"] = REPORT.get("vessels", 0) + 1
    return actor


def tool_kind(*names):
    typ = getattr(u, "LabToolKind", None) or getattr(u, "ELabToolKind", None)
    for name in names:
        for attr in dir(typ):
            if attr.replace("_", "").upper() == name.replace("_", "").upper():
                return getattr(typ, attr)
    raise RuntimeError(f"Missing tool kind {names} in {typ}")


def station_kind(name):
    kind = name.replace("_", "").lower()
    return next(getattr(u.LabStationKind, attr) for attr in dir(u.LabStationKind)
                if attr.replace("_", "").lower() == kind)


def bench_instruments(vessel_class, tool_class):
    station_class = require(u.load_class(None, "/Script/ChemistryLabUE5.LabStationActor"), "LabStationActor")
    bench_height = 95.
    scale_pos, hotplate_pos = (-51, 107, bench_height), (247, -41, bench_height)
    scale = spawn(station_class, "Analytical scale", scale_pos)
    field(scale, "station_kind", station_kind("AnalyticalScale"))
    field(scale, "display_label", "AnalyticalScale")
    fit(scale.root_component, "SM_Fab_AnalyticalScale" if "SM_Fab_AnalyticalScale" in MESH else SCALE)
    seat_on_bench(scale, scale.root_component)
    scale.root_component.set_collision_profile_name("BlockAll")
    boat_pos = (scale_pos[0], scale_pos[1], bench_height + 4.2)
    boat = spawn(tool_class, "Weighing boat", boat_pos)
    fit(component(boat, "body"), BOAT)
    contact(boat,component(boat,"body"))
    boat.root_component.set_collision_profile_name("BlockAllDynamic")
    fit(component(boat, "sample_mesh"), "SM_WeighingBoatPowder", "Ceramic", .23)
    field(boat, "kind", tool_kind("WeighingBoat"))
    field(boat, "grams", 0.)
    field(boat, "display_label", "WeighingBoat")
    field(scale, "weighing_boat", boat)

    plate = spawn(station_class, "Magnetic hotplate", hotplate_pos)
    field(plate, "station_kind", station_kind("Hotplate"))
    field(plate, "display_label", "Hotplate")
    fit(plate.root_component, "SM_Fab_MagneticHotplate" if "SM_Fab_MagneticHotplate" in MESH else HOTPLATE)
    seat_on_bench(plate, plate.root_component)
    plate.root_component.set_collision_profile_name("BlockAll")
    beaker_pos = (hotplate_pos[0]+1.1, hotplate_pos[1], bench_height + 5.)
    beaker = vessel_at(vessel_class, BEAKER, beaker_pos, "HotplateBeaker", station=plate)
    field(plate, "heated_vessel", beaker)
    inherited = plate.get_actor_scale3d().z
    bar = component(plate, "stir_bar")
    fit(bar, "SM_MagneticStirBar", "Ceramic")
    bar.set_relative_location(u.Vector(1.1, 0., 5.25) / inherited, False, True)
    lamp = component(plate, "pilot_light")
    fit(lamp, "SM_BenchPilot", "HeatGlow")
    lamp.set_relative_location(u.Vector(-10.5, 4.5, 2.3) / inherited, False, True)

    rack_pos = (-48, -111, bench_height)
    rack_mesh = "SM_Fab_TestTubeRack" if "SM_Fab_TestTubeRack" in MESH else RACK
    rack = static(MESH[rack_mesh], "Test tube rack", rack_pos, solid=True)
    fit(rack.static_mesh_component, rack_mesh)
    bounds = MESH[rack_mesh].get_bounding_box()
    if bounds.max.x - bounds.min.x > bounds.max.y - bounds.min.y:
        rack.set_actor_rotation(u.Rotator(yaw=90), False)
    seat_on_bench(rack, rack.static_mesh_component)
    for index, offset in enumerate((-4.8, -1.6, 1.6, 4.8), 1):
        vessel_at(vessel_class, TUBE, (rack_pos[0], rack_pos[1] + offset, bench_height + 1.1),
                  "TestTube", rack_number=index)
    REPORT["bench"] = {"scale": scale.get_name(), "hotplate": plate.get_name(), "rack_tubes": 4}
    REPORT["tools"] += 1


def gas_collector():
    cls = require(u.load_class(None,"/Script/ChemistryLabUE5.LabGasCollectorActor"),"LabGasCollectorActor")
    actor = spawn(cls,"Gas collector",REALISM_POS["GasCollector"],yaw=realism_yaw())
    trough = component(actor,"pneumatic_trough")
    fit(trough,TROUGH)
    seat_on_bench(actor,trough)
    trough.set_collision_profile_name("BlockAllDynamic")
    water = component(actor,"trough_water")
    fit(water,WATER,"TroughWater",.65)
    jar = component(actor,"gas_jar")
    # The porcelain seat is 4.2 cm high and 1.2 cm off centre along the trough.
    fit(jar,GAS_JAR,offset=4.2)
    jar.set_relative_location((realism_axis()*1.2+u.Vector(0,0,4.2))/trough.get_world_scale().z,False,True)
    jar.set_collision_profile_name("BlockAllDynamic")
    volume = component(actor,"gas_volume")
    plate = component(actor,"gas_plate")
    # Keep both parts aligned when UpdateGeometry flips the jar around its centre.
    rule = u.AttachmentRule.KEEP_WORLD
    for part in (volume,plate):
        if part.get_attach_parent()!=jar:
            require(part.attach_to_component(jar,"None",rule,rule,rule,False),part.get_name()+" attachment")
    fit(volume,GAS_VOLUME,"GasJarVolume",.65)
    fit(plate,PLATE,offset=REALISM_CM[GAS_JAR][2])
    plate.set_visibility(False)
    for part in (water,volume,plate):
        part.set_collision_profile_name("NoCollision")
    # The single bent delivery line is already part of SM_Stopper_DeliveryTube.
    field(actor,"collection_method",1)
    REPORT["stations"] += 1
    REPORT["realism_positions_cm"] = REALISM_POS


def tools(cls):
    rows = []
    for i,category in enumerate(TRAY):
        kind,shape,cap = SLOT_MESHES[category]
        props = dict(slot_type=category)
        if category in ("alkali","powder"):
            props["grams"] = .05 if category=="alkali" else .1
        y = TRAY_Y + 13*(i-(len(TRAY)-1)/2)
        rows.append((f"Cabinet {category} {i+1}",kind,shape,props,cap,(TRAY_X,y,100)))
    for entry,pos in zip(TOOLS,[(12,-94),(-15,85),(33,112),(0,-23),(-30,-56)]):
        rows.append((*entry,None,(*pos,95)))
    rows.extend([
        ("AlcoholLamp","AlcoholLamp",LAMP,dict(watts=180.),SNUFFER,REALISM_POS["AlcoholLamp"]),
        ("TestTubeClamp","TestTubeClamp",CLAMP,{},None,REALISM_POS["TestTubeClamp"]),
        ("GasStopperSealed","GasStopper",STOPPER,{},None,REALISM_POS["GasStopper"]),
        ("Scoopula","PowderSpatula","SM_Scoopula",dict(grams=0.,flow=.25),None,(391,434,95)),
        ("TubeBrush","TubeBrush","SM_TubeBrush",{},None,(453,435,95)),
        ("TransferPipette","TransferPipette","SM_TransferPipette",dict(flow=5.),None,(492,-20,95)),
        ("Thermometer","Thermometer","SM_Thermometer",{},None,(492,0,95)),
        ("GlassRod","GlassRod","SM_GlassRod",{},None,(492,20,95)),
        ("FilterFunnel","FilterFunnel","SM_FilterFunnel",dict(flow=5.),None,(-440,25,95)),
        ("Colorimeter","Colorimeter","SM_Colorimeter",{},None,(-440,-22,95))])
    for label,kind,name,props,cap,pos in rows:
        actor = spawn(cls,label,pos)
        field(actor,"kind",tool_kind(kind))
        field(actor,"display_label","" if "slot_type" in props else label)
        for key,value in props.items():
            field(actor,key,value)
        body = component(actor,"body")
        height = fit(body,name)
        if name in REALISM_CM:
            body.set_collision_profile_name("BlockAllDynamic")
        if name == CLAMP:
            actor.set_actor_rotation(u.Rotator(yaw=realism_yaw()),False)
        if kind in ("GRADUATED_PIPETTE", "METAL_TONGS","TransferPipette","Thermometer","GlassRod","PowderSpatula","TubeBrush","GasStopper"):
            # Center the rotated mesh at its bench slot, accounting for its pivot.
            rotation = u.Rotator(roll=90, yaw=90) if kind == "METAL_TONGS" else u.Rotator(pitch=-90 if kind=="Thermometer" else 90)
            if kind=="GasStopper":
                rotation = u.Rotator(roll=90) if realism_axis().x else u.Rotator(pitch=90,yaw=90)
            actor.set_actor_rotation(rotation, False)
            center, extent, _ = u.SystemLibrary.get_component_bounds(body)
            target = u.Vector(pos[0], pos[1], pos[2] + extent.z)
            actor.set_actor_location(actor.get_actor_location() + (target - center), False, True)
        if kind == "FilterFunnel":
            # Store on the broad rim so the stem cannot balance on its tip.
            actor.set_actor_rotation(u.Rotator(roll=180), False)
        seat_on_bench(actor,body,pos[2])
        contact(actor,body)
        if kind=="ReagentBottle":
            field(actor,"pour_spray_template",VFX["NS_LabPourDroplets"])
            inner=component(actor,"stock_liquid")
            fit(inner,"SM_StockAmber_LiquidVolume" if name==BODIES[1] else "SM_StockClear_LiquidVolume","StockLiquid",.41)
            inner.set_collision_profile_name("NoCollision")
        if kind=="PowderSpatula":
            portion=component(actor,"sample_mesh")
            fit(portion,"SM_ScoopLoad","Ceramic",.4)
            portion.set_relative_location(u.Vector(.29,0,2)/actor.get_actor_scale3d().z,False,True)
            portion.set_visibility(False)
        if kind == "TITRATION_BURETTE":
            stand = component(actor,"burette_base")
            fit(stand,"SM_Burette_Base")
            stand.set_collision_profile_name("NoCollision")
            actor.set_actor_location(u.Vector(*pos), False, True)
            contact(actor,stand)
            # Preserve the exported spindle pivot at 87 mm above the base.
            valve = component(actor,"stopcock")
            fit(valve,"SM_Burette_StopcockValve","BlueCap")
            valve.set_relative_location(u.Vector(0,0,8.7/actor.get_actor_scale3d().z),False,True)
            valve.set_collision_profile_name("NoCollision")
        if kind in ("BUNSEN_BURNER","AlcoholLamp"):
            attach_effect(actor,"NS_BunsenFlame","flame",height/actor.get_actor_scale3d().z)
            effect_mesh(actor,True,height)
        if kind == "BUNSEN_BURNER":
            fit(component(actor,"collar"),"SM_Burner_AirMixCollar","Steel",4.5)
        if kind == "AlcoholLamp":
            field(actor,"default_cap",MESH[SNUFFER])
            fit(component(actor,"cap"),SNUFFER)
        elif cap:
            category = props["slot_type"]
            amber = category=="amber"
            fit(component(actor,"cap"),cap,"AmberGlass" if amber else "BlueCap",height-(2.2 if amber else 1.4))
            require(body.get_material_index("PaperLabel_UV")>=0,str(body.get_material_slot_names()))
            labels = {k:MATS["Label_"+k] for k,r in CATALOG.items() if r["container"]==category}
            field(actor,"cabinet_labels",labels)
            REPORT.setdefault("cabinet",{})[category]=len(labels)
            actor.set_actor_hidden_in_game(True)
            actor.set_actor_enable_collision(False)
            body.set_visibility(False,True)
            b = MESH[name].get_bounding_box()
            front = math.atan2(b.max.y+b.min.y,b.max.x+b.min.x)
            yaw = math.degrees(math.atan2(-pos[1],-140-pos[0])-front)
            actor.set_actor_rotation(u.Rotator(yaw=yaw),False)
    REPORT["tools"] = len(rows)


def stations():
    cls = require(u.load_class(None, "/Script/ChemistryLabUE5.LabStationActor"), "LabStationActor")
    rows = [
        ("Sink wash", "SinkWash", (-310,345,103.75), 0),
        ("Hood switch", "FumeHoodSwitch", (210,-330,157), 90),

        ("Emergency shower", "EmergencyShower", (-480,-399.75,120), 90),
    ]
    cube = require(E.load_asset("/Engine/BasicShapes/Cube"), "Engine cube")
    for label, kind, pos, roll in rows:
        actor = spawn(cls, label, pos)
        field(actor, "station_kind", station_kind(kind))
        field(actor, "display_label", label)
        body = component(actor, "body")
        body.set_static_mesh(cube)
        body.set_material(0, MATS["StatusGlow"])
        size = (14,9,1.5)
        actor.set_actor_rotation(u.Rotator(roll=roll),False)
        base = (pos[0],pos[1]-.65,pos[2]) if roll else (pos[0],pos[1],pos[2]-.65)
        rim = static(cube,label+" trim",base,(.15,.1,.003),"Steel")
        rim.set_actor_rotation(u.Rotator(roll=roll),False)
        body.set_collision_profile_name("BlockAll")
        actor.set_actor_scale3d(u.Vector(*(d / 100 for d in size)))
    REPORT["stations"] += len(rows)


def refresh(scope):
    """Update referenced assets in place without resaving the level or unrelated imports."""
    global AT, E, MEL
    AT = u.AssetToolsHelpers.get_asset_tools()
    E, MEL = u.EditorAssetLibrary, u.MaterialEditingLibrary
    REPORT["refresh"] = scope
    require(u.get_editor_subsystem(u.LevelEditorSubsystem).load_level(MAP), MAP)
    if scope == "glasslod":
        sm = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        for source in sorted((EXPORT/"GlassLOD1").glob("*.fbx")):
            path = "/Game/Art/Glassware/"+FBX["Glassware"].stem+"_"+source.stem
            mesh = require(cached(path, u.StaticMesh), path)
            import_glass_lod(sm, mesh, source, reuse=True)
            require(E.save_loaded_asset(mesh, only_if_is_dirty=True), path)
        require(len(REPORT["glass_lods"])==10, "Ten glass LODs required")
    elif scope == "modecards":
        cards = ["Scene_"+name for name in ("Career", "Special", "Endless", "Training")]
        pngs = {k: ("Catalog", EXPORT/"Catalog"/(k+".png")) for k in cards}
        for _, path in pngs.values():
            header = path.read_bytes()[:26]
            require(header[16:24] == (1920).to_bytes(4,"big")+(1080).to_bytes(4,"big")
                    and header[25] == 6, str(path))
        import_textures(pngs)
        REPORT["textures"] = sorted(TEX)
    elif scope == "audio":
        audio(force=True)
    else:
        raise ValueError("Unknown refresh scope "+scope)
    REPORT["status"] = "passed"


def build():
    global AT, E, MEL, A, DIM, VFX
    pngs, DIM = sources()
    AT = u.AssetToolsHelpers.get_asset_tools()
    E, MEL = u.EditorAssetLibrary, u.MaterialEditingLibrary
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    A = u.get_editor_subsystem(u.EditorActorSubsystem)
    vessel = require(u.load_class(None, "/Script/ChemistryLabUE5.LabVesselActor"), "LabVesselActor")
    tool = require(u.load_class(None, "/Script/ChemistryLabUE5.LabDirectToolActor"), "LabDirectToolActor")
    DIM[LAYER] = (.074,.074,.025)
    for name,h in (("Cylinder100",.214),("Column",.1883),("Cake",.014),("FilterFunnel",.114),("Colorimeter",.0335),
                   ("TransferPipette",.235),("Thermometer",.22),("GlassRod",.186),
                   ("FilterStand",.368),("FilterDeposit",.006),("Florence",.154),
                   ("FlorenceFill",.0755),("Distiller",.365),("WaterDrop",.007728),
                   ("Mortar",.063),("Pestle",.155),("Scoopula",.198),
                   ("ScoopLoad",.032),("TubeBrush",.234)):
        DIM["SM_"+name]=(0,0,h)
    groups = imports(pngs)
    audio()
    VFX = effects()
    # Material graphs are independent of actor placement. An explicit layout
    # iteration can reuse them, including the texture references updated above.
    # A normal build still regenerates every graph from source.
    if "-LabReuseMaterials" in u.SystemLibrary.get_command_line().split():
        for entry in E.list_assets("/Game/Materials", recursive=True):
            asset = entry.rsplit("/",1)[-1].split(".",1)[0]
            if asset.startswith("M_Label_"):
                key = asset.removeprefix("M_")
            elif asset.startswith("M_Lab"):
                key = asset.removeprefix("M_Lab")
            else:
                continue
            MATS[key] = require(cached(entry.split(".",1)[0], u.Material), entry)
        require(len(MATS)==193 and all("Label_"+k in MATS for k in CATALOG),
                f"Found {len(MATS)} graphs. Run the full import before a layout-only iteration.")
        REPORT["materials"] = sorted(MATS)
        REPORT["reused_materials"] = len(MATS)
    else:
        materials()
    assign(groups)
    if (PROJECT / "Content/Maps/L_ChemistryLab.umap").exists() or E.does_asset_exist(MAP):
        require(levels.load_level(MAP), MAP)
        previous = [actor for actor in A.get_all_level_actors()
                    if not isinstance(actor, u.WorldSettings) and actor.get_class().get_name() != "Brush"]
        if previous:
            require(A.destroy_actors(previous), "Could not clear generated level")
    else:
        require(levels.new_level(MAP), MAP)
    room(groups["Environment"],groups["Alpine"],vessel)
    lighting()
    spawn(u.PlayerStart, "Player start", (-140, 0, 100), math.degrees(math.atan2(-5, 140)))
    vessel_at(vessel, FLASK, (0, 0, 95), "Bàn chính")
    vessel_at(vessel, FLASK, (0, -420, 95), "Tủ hút", under_hood=True)
    vessel_at(vessel, BEAKER, (-14, 34, 95), "Cốc 250 mL")
    vessel_at(vessel,"SM_Cylinder100",(-440,0,95),"Cylinder100")
    vessel_at(vessel,"SM_WideReactionDish",(-39,63,95),"WideDish")
    shield=static(MESH["SM_SafetyShield"],"Safety shield",(-56,63,95))
    shield_body=shield.static_mesh_component
    # Keep interaction traces through the transparent panel.
    fit(shield_body,"SM_SafetyShield")
    seat_on_bench(shield,shield_body)
    shield_body.set_collision_profile_name("NoCollision")
    tools(tool)
    stations()
    bench_instruments(vessel, tool)
    gas_collector()
    # Place authentic PBR research lab dressing props imported from Fab (Free / Personal Free).
    fab_dressing = [
        ("SM_Fab_PhMeterStation", "Benchtop pH meter base", (-46, -68, 95), 0, True),
        ("SM_Fab_LabTimer", "Digital lab timer", (-48, -36, 95), 0, True),
        ("SM_Fab_WaterBath", "Open water bath", (236, 442, 95), 90, True),
        ("SM_Fab_BottleCarrier", "Chemical bottle carrier", (268, 18, 95), 14, True),
        ("SM_Fab_VacuumPump", "Vacuum pressure pump", (-442, -94, 95), 0, True),
        ("SM_Fab_PipetteTipBoxes", "Pipette tip boxes", (-452, -68, 95), 12, True),
        ("SM_Fab_Desiccator", "Glass vacuum desiccator", (486, 442, 95), -15, True),
        ("SM_Fab_IceBucket", "Lab ice bucket", (262, -96, 95), 12, True),
        ("SM_Fab_RingStandFlask", "Retort ring stand flask", (255, 118, 95), -22, True),
        ("SM_Fab_MicrotubeRack", "Microtube rack", (368, 448, 95), -6, True),
        ("SM_Fab_LabNotebook", "Analysis lab notebook", (-52, 412, 95), 180, True),
        ("SM_Fab_WashBottles", "Sink wash bottles", (-528, 382, 95), 25, True),
        ("SM_Fab_WallEyewash", "Wall eyewash station", (-996, 160, 140), 90, False),
        ("SM_Fab_LabChair", "Lab stool hood", (-125, -250, 0), 25, True),
        ("SM_Fab_LabChair", "Lab stool analysis", (-150, 295, 0), -35, True),
        ("SM_Fab_LabChair", "Lab stool prep", (140, -185, 0), 155, True),
        ("SM_Fab_LabChair", "Lab stool recovery", (360, 340, 0), -12, True),
    ]
    placed_fab = 0
    for mesh_key, label, pos, yaw, seat in fab_dressing:
        if mesh_key not in MESH:
            continue
        prop = static(MESH[mesh_key], label, pos, solid=True)
        fit(prop.static_mesh_component, mesh_key)
        prop.set_actor_rotation(u.Rotator(yaw=yaw), False)
        if seat:
            seat_on_bench(prop, prop.static_mesh_component, pos[2])
        placed_fab += 1
    REPORT["fab_props_placed"] = placed_fab
    REPORT["stations"] += 2
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    require(u.LabSimSubsystem.build_lab_reflections(world, True), "Room reflection data missing")
    return world


def write_report():
    report_file.parent.mkdir(exist_ok=True)
    report_file.write_text(json.dumps(REPORT, indent=2, ensure_ascii=False), encoding="utf-8")


def check_bake_after_render(world):
    # -ExecutePythonScript runs during a tick. The counter used by the PIE
    # overlay still refers to the previous frame when BuildReflectionCaptures
    # returns. Require both a populated registry and the live renderer count.
    started = time.monotonic()
    frames = 0

    def finish(_delta):
        nonlocal frames
        frames += 1
        if frames < 4:
            return
        try:
            if not u.LabSimSubsystem.build_lab_reflections(world, False):
                if frames < 120 and time.monotonic() - started < 120:
                    return
                raise RuntimeError("Reflection capture still unbuilt after rendering")
        except Exception:
            REPORT["error"] = traceback.format_exc()
        u.unregister_slate_post_tick_callback(handle)
        try:
            if "error" not in REPORT:
                levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
                require(levels.save_current_level(), MAP)
                require(u.EditorLoadingAndSavingUtils.save_dirty_packages(True, True), "Save dirty packages")
                REPORT.update(status="passed", reflection_captures_built=1, reflection_captures_unbuilt=0)
        except Exception:
            REPORT["error"] = traceback.format_exc()
        finally:
            u.EditorPythonScripting.set_keep_python_script_alive(False)
            write_report()
            if "error" in REPORT:
                u.log_error(REPORT["error"])
            else:
                u.log("UE5_PLAYABLE_LAB_PASS")

    handle = u.register_slate_post_tick_callback(finish)
    u.EditorPythonScripting.set_keep_python_script_alive(True)


if __name__ == "__main__":
    if "--check-sources" in sys.argv:
        sources()
        REPORT["status"] = "sources_only"
        print(json.dumps(REPORT, indent=2))
    else:
        import unreal as u
        scope = re.search(r"(?:^|\s)-LabRefresh=(\w+)", u.SystemLibrary.get_command_line(), re.I)
        report_file = PROJECT / "Saved" / ("ue5_refresh_report.json" if scope else "ue5_import_report.json")
        try:
            if scope:
                refresh(scope.group(1).lower())
                write_report()
                u.log("UE5_PLAYABLE_LAB_PASS")
            else:
                check_bake_after_render(build())
        except Exception:
            REPORT["error"] = traceback.format_exc()
            write_report()
            u.log_error(REPORT["error"])
            raise
