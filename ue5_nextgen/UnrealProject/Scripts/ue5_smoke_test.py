"""Run with UnrealEditor-Cmd -ExecutePythonScript."""
import json
from pathlib import Path
import traceback
import unreal as ue

ROOT = Path(__file__).resolve().parents[1]
REPORT = ROOT.parent / "Reports" / "ue5_smoke_report.json"
result = {"status": "failed", "assets": {}}


def check(ok, detail):
    if not ok:
        raise RuntimeError(str(detail))


def asset(path, cls):
    obj = ue.load_asset(path)
    check(isinstance(obj, cls), path)
    result["assets"][path] = obj.get_class().get_name()
    return obj


def run():
    level = "/Game/Maps/L_ChemistryLab"
    check(ue.get_editor_subsystem(ue.LevelEditorSubsystem).load_level(level), level)
    result["map"] = level
    arms = "/Game/Art/Arms/"
    skeleton = asset(arms + "SK_ChemistArms_UE5_Skeleton", ue.Skeleton)
    rig = asset(arms + "SK_ChemistArms_UE5", ue.SkeletalMesh)
    lod = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem).get_lod_build_settings(rig, 0)
    check(not lod.recompute_normals and not lod.recompute_tangents, "Arm LOD must use FBX normals/tangents")
    result["arm_tangents"] = "FBX"
    outline=asset("/Game/Materials/M_LabFocusOutline",ue.Material)
    check(outline.get_editor_property("blendable_location")==ue.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF,
          "Outline must run before temporal resolve")
    stream=asset("/Game/Materials/M_LabPourStream",ue.Material)
    check(stream.get_editor_property("blend_mode")==ue.BlendMode.BLEND_TRANSLUCENT,"Pour stream")
    check(stream.get_editor_property("translucency_lighting_mode")==ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING,"Pour lighting")
    check(stream.get_editor_property("refraction_method")==ue.RefractionMode.RM_INDEX_OF_REFRACTION,"Pour IOR")
    for pin in ("NORMAL","REFRACTION","OPACITY","WORLD_POSITION_OFFSET"):
        check(ue.MaterialEditingLibrary.get_material_property_input_node(stream,getattr(ue.MaterialProperty,"MP_"+pin)),pin)
    fast_stream=asset("/Game/Materials/M_LabPourStream_Fast",ue.Material)
    check(fast_stream.get_editor_property("refraction_method")==ue.RefractionMode.RM_NONE,"Pour DX11")
    lit = result["lit_materials"] = []
    for name in ("Coat", "GloveNitrile", "Worktop", "BenchSlate", "Wall", "Floor", "BorosilicateGlass",
                 "AmberGlass", "Precipitate", "Larch", "Pine", "Bark", "Moss", "Fern", "WindowPane"):
        material = asset("/Game/Materials/M_Lab"+name, ue.Material)
        node = ue.MaterialEditingLibrary.get_material_property_input_node
        if name in ("BorosilicateGlass","AmberGlass"):
            check(material.get_editor_property("is_thin_surface"),name+" thin surface")
            check(isinstance(node(material,ue.MaterialProperty.MP_FRONT_MATERIAL),
                             ue.MaterialExpressionSubstrateSlabBSDF),name+" Slab")
            fast=asset("/Game/Materials/M_Lab"+name+"_Fast",ue.Material)
            check(isinstance(node(fast,ue.MaterialProperty.MP_FRONT_MATERIAL),ue.MaterialExpressionSubstrateUnlitBSDF),name+" cubemap")
            for glass in (material,fast):
                check(glass.get_editor_property("refraction_method")==ue.RefractionMode.RM_NONE and
                      glass.get_editor_property("allow_translucent_custom_depth_writes"),name+" depth")
            lit.append(name)
            continue
        check(material.get_editor_property("shading_model")==ue.MaterialShadingModel.MSM_DEFAULT_LIT
              and node(material,ue.MaterialProperty.MP_BASE_COLOR) is not None
              and node(material,ue.MaterialProperty.MP_EMISSIVE_COLOR) is None, name)
        lit.append(name)
    for name in ("Liquid_BeerLambert","Liquid_Fast","StockLiquid"):
        mat=asset("/Game/Materials/M_Lab"+name,ue.Material)
        check(isinstance(node(mat,ue.MaterialProperty.MP_FRONT_MATERIAL),ue.MaterialExpressionSubstrateUnlitBSDF)
              and mat.get_editor_property("refraction_method")==ue.RefractionMode.RM_NONE,name)
    for name,mode in (("SilverDeposit",ue.BlendMode.BLEND_MASKED),("Caustic_Projected",ue.BlendMode.BLEND_ADDITIVE)):
        check(asset("/Game/Materials/M_Lab"+name,ue.Material).get_editor_property("blend_mode")==mode,name)
    for pose in ("Idle_Ready", "Grip_ReagentBottle", "Pinch_PipetteDropper", "Turn_BuretteStopcock"):
        anim = asset(arms + "Anim_" + pose, ue.AnimSequence)
        check(anim.get_editor_property("skeleton") == skeleton, pose)
    sounds = list((ROOT / "Content/Audio").rglob("*.uasset"))
    for sound in sorted(sounds):
        asset("/Game/" + sound.relative_to(ROOT / "Content").with_suffix("").as_posix(), ue.SoundWave)
    check(len(sounds) == 20 and {p.stem for p in sounds} ==
          {p.stem for p in (ROOT.parent / "ArtPipeline/Exports/Audio").glob("*.wav")}, sounds)
    for name in ("LabGasPlume", "LabBubbles", "LabPourDroplets", "BunsenFlame", "LabPrecipitateFall"):
        system=asset("/Game/VFX/NS_" + name, ue.NiagaraSystem)
        emitter=system.get_editor_property("emitter_handles")[0].get_editor_property("stateless_emitter")
        check("User.EmissionHz" in emitter.get_editor_property("spawn_infos")[0].export_text(),name)
        renderer=emitter.get_editor_property("renderer_properties")[0]
        check(renderer.get_editor_property("material").get_name().startswith("M_LabParticle"),name)
        check("User." in renderer.get_editor_property("material_parameters").export_text(),name)

    for folder, cls, expected in (("Materials", ue.Material, 193), ("Art/Labels", ue.Texture2D, 102), ("Art/Catalog", ue.Texture2D, 107), ("Art/RealismKit", ue.StaticMesh, 9)):
        files = sorted((ROOT / "Content" / folder).rglob("*.uasset"))
        result[folder] = len(files)
        check(len(files) == expected, folder)
        for path in files:
            asset("/Game/" + path.relative_to(ROOT / "Content").with_suffix("").as_posix(), cls)

    expected_ui = {p.stem for p in (ROOT.parent / "ArtPipeline/Exports/Catalog").glob("*.png")}
    actual_ui = {p.stem for p in (ROOT / "Content/Art/Catalog").glob("*.uasset")}
    check(expected_ui == actual_ui, sorted(expected_ui ^ actual_ui))
    check(all("Product_"+key in actual_ui for key in ("Rack","PhProbe","Thermometer","Burner","Colorimeter")), "Measurement illustrations")
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    counts = result["actors"] = {}
    for cls in (ue.LabVesselActor, ue.LabDirectToolActor, ue.LabStationActor, ue.LabGasCollectorActor,
                ue.PlayerStart, ue.Light, ue.BoxReflectionCapture):
        counts[cls.__name__] = sum(isinstance(a, cls) for a in actors)
        check(counts[cls.__name__], counts)
    # Inspect the serialized lighting rig as well as the actor totals.
    for cls in (ue.DirectionalLight, ue.SkyAtmosphere, ue.SkyLight, ue.ExponentialHeightFog, ue.PostProcessVolume):
        counts[cls.__name__] = sum(isinstance(a, cls) for a in actors)
        check(counts[cls.__name__] == 1, counts)
    lights = [a for a in actors if isinstance(a, ue.RectLight)]
    shadow_keys = [a.get_actor_label() for a in lights
                   if a.get_component_by_class(ue.RectLightComponent).get_editor_property("cast_shadows")]
    check(len(lights)==8 and {"Sink fill","Rear aisle"} <= {a.get_actor_label() for a in lights} and sum(a.get_actor_label().startswith("Glass strip") for a in lights)==2 and shadow_keys==["Bench key"], (lights, shadow_keys))
    for strip in (a for a in lights if a.get_actor_label().startswith("Glass strip")):
        check("LabStrip" in map(str,strip.get_editor_property("tags")),strip.get_actor_label())
    check(any(a.get_actor_label()=="Hood task light" for a in lights), "Hood practical")
    pp, = [a.get_editor_property("settings") for a in actors if isinstance(a,ue.PostProcessVolume)]
    result["lighting"] = {"rectangles":len(lights), "shadow_keys":shadow_keys,
                          **{k:pp.get_editor_property(k) for k in ("auto_exposure_min_brightness",
                             "auto_exposure_max_brightness","bloom_threshold","ambient_occlusion_intensity")}}
    check(0 <= result["lighting"]["auto_exposure_min_brightness"] <
          result["lighting"]["auto_exposure_max_brightness"] < 6, result["lighting"])
    bottles = counts["bottles"] = sum(
        a.get_editor_property("kind") in (ue.LabToolKind.REAGENT_BOTTLE, ue.LabToolKind.POWDER_JAR, ue.LabToolKind.ALKALI_JAR)
        for a in actors if isinstance(a, ue.LabDirectToolActor))
    check(bottles == 24 and counts["LabDirectToolActor"] == 40, counts)
    check(counts["LabGasCollectorActor"] == 1, counts)
    receiver, = [a for a in actors if isinstance(a,ue.LabGasCollectorActor)]
    check(80 < receiver.get_actor_location().y < 130,"dedicated collector bay")
    line=asset("/Game/Materials/M_LabDeliveryGlass",ue.Material)
    stopper, = [a.get_editor_property("body") for a in actors if isinstance(a,ue.LabDirectToolActor)
                and a.get_editor_property("kind")==ue.LabToolKind.GAS_STOPPER]
    check(node(line,ue.MaterialProperty.MP_WORLD_POSITION_OFFSET) is not None and
          line in [stopper.get_material(i) for i in range(stopper.get_num_materials())],"delivery line")
    frosted, = [a for a in actors if "FrostedPanes" in map(str,a.get_editor_property("tags"))]
    check(frosted.static_mesh_component.get_material(0).get_name()=="M_LabSkyWindow" and
          any("WashLight" in map(str,a.get_editor_property("tags")) for a in lights),"sink lighting")
    check(counts["LabVesselActor"] == 17 and counts["LabStationActor"] == 139, counts)
    door, = [a for a in actors if isinstance(a,ue.LabStationActor)
             and a.get_editor_property("station_kind")==ue.LabStationKind.TERRACE_DOOR]
    check(door.get_actor_location().x>700 and any(a.get_actor_label()=="Viewing terrace" for a in actors),"Terrace")
    stand, = [a for a in actors if isinstance(a,ue.LabStationActor)
               and a.get_editor_property("station_kind")==ue.LabStationKind.FILTER_STAND]
    distiller, = [a for a in actors if isinstance(a,ue.LabStationActor)
                  and a.get_editor_property("station_kind")==ue.LabStationKind.DISTILLER]
    boiler,condensate=(distiller.get_editor_property(key) for key in ("boiler","condensate"))
    check(boiler and condensate and all(v.get_editor_property("distiller")==distiller for v in (boiler,condensate)),
          "Condenser connections")
    receiver = stand.get_editor_property("filtrate")
    check(receiver and receiver.get_editor_property("filter_stand")==stand, "Filter stand linkage")
    check(sum(isinstance(a,ue.LabStationActor) and a.get_editor_property("station_kind")==ue.LabStationKind.MICROSCOPE
              for a in actors)==1,"Microscope")
    drawers = [a for a in actors if isinstance(a,ue.LabStationActor)
               and a.get_editor_property("station_kind") == ue.LabStationKind.DRAWER]
    origins = {tuple(round(v) for v in (p.x,p.y,p.z)) for p in (a.get_actor_location() for a in drawers)}
    check(len(drawers) == len(origins) == 126, "Independent drawer slots")
    counts["drawers"] = len(drawers)

    scale, = [a for a in actors if isinstance(a, ue.LabStationActor)
              and a.get_editor_property("station_kind") == ue.LabStationKind.ANALYTICAL_SCALE]
    plate, = [a for a in actors if isinstance(a, ue.LabStationActor)
              and a.get_editor_property("station_kind") == ue.LabStationKind.HOTPLATE]
    boat = scale.get_editor_property("weighing_boat")
    cup = plate.get_editor_property("heated_vessel")
    check(boat.get_editor_property("kind") == ue.LabToolKind.WEIGHING_BOAT and
          cup.get_editor_property("hotplate") == plate, "Instrument references")
    check(plate.get_editor_property("stir_bar").get_editor_property("static_mesh") and
          boat.get_editor_property("sample_mesh").get_editor_property("static_mesh"), "Instrument visual components")
    rack = {a.get_editor_property("rack_number"): a for a in actors if isinstance(a, ue.LabVesselActor)
            and a.get_editor_property("rack_number")}
    check(rack.keys() == {1, 2, 3, 4} and all(a.get_editor_property("capacity_ml") == 20 for a in rack.values()),
          "Tube rack capacity and slots")
    result["instruments"] = {"tube_capacity_ml": 20, "scale_pan_cm": 99.2, "hotplate_deck_cm": 100}
    screens={"Analytical scale":2,"Magnetic hotplate":2,"Benchtop pH meter base":4,"Digital lab timer":2}
    for label,n in screens.items():
        panel, = [a.root_component for a in actors if a.get_actor_label()==label]
        slots=[panel.get_material(i).get_name() for i in range(panel.get_num_materials())]
        check("M_LabFabScreen" in slots and slots.count("M_LabInactiveLCD")==n,(label,slots))
    result["instruments"]["masked_digit_slots"]=screens

    burette, = [a for a in actors if isinstance(a,ue.LabDirectToolActor) and
                a.get_editor_property("kind") == ue.LabToolKind.TITRATION_BURETTE]
    valve = burette.get_editor_property("stopcock")
    check(valve.get_editor_property("static_mesh").get_name().endswith("SM_Burette_StopcockValve"), valve)
    foot = burette.get_editor_property("burette_base")
    check(foot.get_editor_property("static_mesh").get_name().endswith("SM_Burette_Base"), foot)
    center, extent, _ = ue.SystemLibrary.get_component_bounds(foot)
    check(abs(center.z-extent.z-95.) < .1, "Burette foot off bench")
    pivot = valve.get_world_location()
    result["stopcock_height_cm"] = pivot.z
    check(abs(pivot.z - 103.7) < .1, pivot)
    jars = result["powder_jars"] = {}
    for actor in actors:
        if not isinstance(actor, ue.LabDirectToolActor) or actor.get_editor_property("kind") != ue.LabToolKind.POWDER_JAR:
            continue
        key = str(actor.get_editor_property("chemical"))
        body = actor.get_editor_property("body")
        cap = actor.get_editor_property("cap")
        check(cap.get_editor_property("static_mesh") is not None, key)
        label = body.get_material(body.get_material_index("PaperLabel_UV"))
        check(label and key in label.get_name(), (key, label))
        jars[key] = str(actor.get_editor_property("display_label"))
    check(len(jars) == 10 and {"lithium-chloride", "calcium-chloride", "glucose","starch","sodium-carbonate"} <= jars.keys(), jars)
    contact = result["bench_contact_cm"] = {}
    surfaces = result["support_traces_cm"] = {}
    loose = [a for a in actors if isinstance(a, (ue.LabDirectToolActor, ue.LabVesselActor))]
    counters = {"Filter counter", "Precision counter", "Recovery counter", "Work surface", "Reagent storage",
                "Reagent riser", "Salt tray", "SupplyCabinet"}
    tier_supports = {"Reagent riser": 0, "Salt tray": 0, "SupplyCabinet": 0}
    slots = [a for a in actors if isinstance(a,ue.LabDirectToolActor) and a.get_editor_property("slot_type")]
    labels = {key:mat for a in slots for key,mat in a.get_editor_property("cabinet_labels").items()}
    check(sorted(str(a.get_editor_property("slot_type")) for a in slots)==["amber","clear","clear","powder","powder"]
          and bottles-len(slots)==19 and len(labels)==83 and all(key in mat.get_name() for key,mat in labels.items()),
          "Cabinet label mapping")
    result["cabinet_labels"] = len(labels)
    physical = [a for a in actors if isinstance(a,ue.LabVesselActor)]
    dish, = [a for a in physical if a.get_editor_property("wide_dish")]
    shield, = [a for a in actors if a.get_actor_label()=="Safety shield"]
    check(not dish.get_editor_property("narrow_neck") and dish.get_editor_property("capacity_ml")==650 and
          shield.static_mesh_component.get_editor_property("static_mesh").get_name().endswith("SM_SafetyShield"),
          "Dish and protective screen")
    for v in physical:
        for comp in ("metal_bead","water_line","fragments","surface_flame"):
            mesh=v.get_editor_property(comp)
            check(mesh.get_editor_property("static_mesh") and mesh.get_material(0) and not mesh.is_visible(),comp)
    bulb=asset("/Game/Materials/M_LabPipetteBulb",ue.Material)
    check(node(bulb,ue.MaterialProperty.MP_WORLD_POSITION_OFFSET) is not None, "pipette pressure")
    pipettes=[a for a in actors if isinstance(a,ue.LabDirectToolActor) and
              a.get_editor_property("kind") in (ue.LabToolKind.GRADUATED_PIPETTE,ue.LabToolKind.TRANSFER_PIPETTE)]
    check(len(pipettes)==2,"pipette pair")
    for tool in pipettes:
        body=tool.get_editor_property("body")
        check(sum(body.get_material(i)==bulb for i in range(body.get_num_materials()))==1,tool.get_actor_label())
    stocks=[a for a in actors if isinstance(a,ue.LabDirectToolActor) and a.get_editor_property("kind")==ue.LabToolKind.REAGENT_BOTTLE]
    colors={r["id"]:r.get("stock_rgb","FFFFFF") for r in json.loads((ROOT/"Content/Data/reagents.json").read_text("utf-8-sig"))}
    for a in stocks:
        spray=a.get_editor_property("pour_spray_template")
        check(spray and spray.get_name()=="NS_LabPourDroplets",a.get_actor_label())
        mesh=a.get_editor_property("stock_liquid")
        tint=a.get_editor_property("stock_tint")
        key=str(a.get_editor_property("chemical"))
        check(mesh.get_editor_property("static_mesh") and mesh.get_material(0).get_name()=="M_LabStockLiquid",key)
        linear=lambda v: v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
        check(all(abs(v-linear(int(colors[key][i:i+2],16)/255))<1e-5 for i,v in zip((0,2,4),(tint.r,tint.g,tint.b))),key)
    result["surface_checks"]={"stocks":len(stocks),"glass":len(physical),"wide":1,"shield":1,
                              "narrow":sum(v.get_editor_property("narrow_neck") for v in physical)}
    salt_keys = {"lithium-chloride", "calcium-chloride", "glucose"}
    upper_keys = {"sodium-hydroxide","ammonia","hydrochloric-acid","acetic-acid",
                  "hydrogen-peroxide","ammonium-nitrate","strontium-chloride","barium-chloride"}
    # Synchronously flush UE 5.9 async StaticMesh physics/collision compilation before tracing.
    sm = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
    lods=result["glass_lods"]={}
    prefix="SM_LabGlasswareAndTools_UE5_"
    usage=result["glass_lod_components"]={}
    for source in sorted((ROOT.parent/"ArtPipeline/Exports/GlassLOD1").glob("*.fbx")):
        name=prefix+source.stem
        mesh=asset("/Game/Art/Glassware/"+name,ue.StaticMesh)
        check(sm.get_lod_count(mesh)==2 and .29<sm.get_lod_screen_sizes(mesh)[1]<.31,name)
        if not name.endswith("LiquidVolume"):
            for i in (0,1):
                check(not sm.get_lod_build_settings(mesh,i).recompute_normals,
                      f"{name} LOD{i} must preserve authored glass normals")
        sections=[[sm.get_lod_material_slot(mesh,i,j) for j in range(mesh.get_num_sections(i))] for i in range(2)]
        check(sections[0]==sections[1] and -1 not in sections[1],(name,sections))
        triangles=[mesh.get_num_triangles(i) for i in range(2)]
        check(0<triangles[1]<.56*triangles[0],triangles)
        lods[name]=triangles
        usage[name]=0
    check(len(lods)==10,lods)
    # The level prefers fitted Fab glass and liquid pairs for the reaction
    # vessels. Check the three fallback assets too, without counting them as live.
    alternatives={"SM_Beaker_Griffin_250ml":"SM_Fab_Beaker250",
                  "SM_Flask_Erlenmeyer_250ml":"SM_Fab_Flask250",
                  "SM_Flask250_LiquidVolume":"SM_Fab_Flask250_Liquid"}
    live=set()
    for actor in actors:
        if not isinstance(actor,(ue.LabDirectToolActor,ue.LabVesselActor)): continue
        for comp in actor.get_components_by_class(ue.StaticMeshComponent):
            mesh=comp.get_editor_property("static_mesh")
            if not mesh: continue
            name=mesh.get_name()
            live.add(name)
            if name not in usage: continue
            check(comp.get_editor_property("forced_lod_model")==0, actor.get_actor_label()+" forced LOD")
            usage[name]+=1
    for name, count in usage.items():
        check(count or alternatives.get(name.removeprefix(prefix)) in live, "Unused glass LOD "+name)
    flushed = set()
    for actor in actors:
        for comp in actor.get_components_by_class(ue.StaticMeshComponent):
            mesh = comp.get_editor_property("static_mesh")
            if mesh and mesh not in flushed and comp.get_collision_enabled() != ue.CollisionEnabled.NO_COLLISION:
                sm.get_convex_collision_count(mesh)
                flushed.add(mesh)
    # Record the support mesh and collision state before tracing actual triangles.
    debug=result["support_meshes"]={}
    for actor in actors:
        if actor.get_actor_label() in ("Analytical scale","Magnetic hotplate","Test tube rack"):
            part=actor.root_component
            mesh=part.get_editor_property("static_mesh")
            center,extent,_=ue.SystemLibrary.get_component_bounds(part)
            debug[actor.get_actor_label()]=dict(visible=part.is_visible(),position=[center.x,center.y,center.z],extent=[extent.x,extent.y,extent.z],
                profile=str(part.get_collision_profile_name()),enabled=str(part.get_collision_enabled()),
                body=mesh.get_name(),hulls=ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem).get_convex_collision_count(mesh))
        if isinstance(actor,(ue.LabDirectToolActor,ue.LabVesselActor)):
            body = foot if actor == burette else actor.get_editor_property(
                "glass" if isinstance(actor,ue.LabVesselActor) else "body")
            center, extent, _ = ue.SystemLibrary.get_component_bounds(body)
            bottom = center.z - extent.z
            shade = actor.get_editor_property("footprint")
            check(abs(shade.get_world_location().z-bottom-.035)<.025 and
                  shade.get_material(0).get_name()=="M_LabContact", actor.get_actor_label())
            contact[actor.get_name()] = bottom
            heights = {receiver:96.9,boat:99.2,cup:100,boiler:102.5,condensate:97}
            expected = heights.get(actor,96.1 if actor in rack.values() else 95)
            tier = None
            if isinstance(actor,ue.LabDirectToolActor) and actor.get_editor_property("kind") in (
                    ue.LabToolKind.REAGENT_BOTTLE, ue.LabToolKind.POWDER_JAR, ue.LabToolKind.ALKALI_JAR):
                chem = str(actor.get_editor_property("chemical"))
                if actor in slots:
                    expected, tier = 100, "SupplyCabinet"
                elif chem in salt_keys:
                    expected, tier = 100, "Salt tray"
                elif chem in upper_keys:
                    expected, tier = 109, "Reagent riser"
                elif chem == "water":
                    check(abs(center.x-18)<.2 and abs(center.y+59.5)<.2, center)
            check(abs(bottom - expected) < .1, (actor.get_actor_label(), bottom, expected))
            # Check the real mesh under each foot, even if its nominal Z is correct.
            # Ring feet / lathed plates can have a small opening on their axis.
            rx,ry = min(.6,.3*extent.x), min(.6,.3*extent.y)
            gaps = []
            hit_names = set()
            for dx,dy in ((0,0),(-rx,0),(rx,0),(0,-ry),(0,ry)):
                at = ue.Vector(center.x+dx,center.y+dy,bottom)
                hit = ue.SystemLibrary.line_trace_single(actor, at+ue.Vector(0,0,.6), at-ue.Vector(0,0,3),
                    ue.TraceTypeQuery.TRACE_TYPE_QUERY1, True, loose, ue.DrawDebugTrace.NONE, True)
                data = hit.to_tuple() if hit else ()
                if data and data[0] and data[7].z>.98 and data[9] and data[10] and data[10].is_visible():
                    gaps.append(round(bottom-data[5].z,5))
                    hit_names.add(data[9].get_actor_label())
                else:
                    gaps.append(None)
            if tier:
                check(hit_names == {tier}, (actor.get_actor_label(), tier, hit_names))
                tier_supports[tier] += 1
            surfaces[actor.get_name()] = dict(label=actor.get_actor_label(),supports=sorted(hit_names),gaps=gaps)
    result["reagent_shelf"] = tier_supports
    check(tier_supports == {"Reagent riser":8, "Salt tray":3,"SupplyCabinet":5}, tier_supports)
    check(len(contact)==57 and len(contact)-len(slots)==52, contact)
    for detail in surfaces.values():
        gaps=detail["gaps"]
        check(all(g is not None and abs(g) < .05 for g in gaps[1:]),detail)
        if counters.intersection(detail["supports"]):
            check(gaps[0] is not None and abs(gaps[0]) < .05,detail)
    resting = result["flat_tools"] = {}
    for actor in actors:
        if isinstance(actor, ue.LabDirectToolActor) and actor.get_editor_property("kind") in (
                ue.LabToolKind.GRADUATED_PIPETTE, ue.LabToolKind.METAL_TONGS):
            center, extent, _ = ue.SystemLibrary.get_component_bounds(actor.get_editor_property("body"))
            resting[actor.get_actor_label()] = [center.x, center.y, center.z, extent.x, extent.y, extent.z]
            check(abs(center.z - extent.z - 95) < .1 and 95.5 <= center.z <= 96.5 and extent.x > extent.z, resting)
    check(len(resting) == 2, resting)
    handheld = {a.get_editor_property("display_label"): a for a in actors if isinstance(a, ue.LabDirectToolActor)}
    for tool in ("TransferPipette","Thermometer","GlassRod","Scoopula","TubeBrush"):
        body=handheld[tool].get_editor_property("body")
        center,extent,_=ue.SystemLibrary.get_component_bounds(body)
        check(extent.x > 8 and extent.z < 2 and abs(center.z-extent.z-95)<.1,tool)

    for name, expected in (("reagents", 102), ("contracts", 30)):
        data = json.loads((ROOT / f"ChemSimData/{name}.json").read_text("utf-8-sig"))
        result[name] = len(data)
        check(len(data) == expected, name)
    loc = json.loads((ROOT / "Content/Data/localization.json").read_text("utf-8-sig"))
    result["language_keys"] = {k: len(v) for k, v in loc.items()}
    check(len(loc) == 12 and len(loc["en"]) >= 269 and
          {"Search","NoResults","Affordable","NotOwned","Remaining","Buyable","PackUse"} <= loc["en"].keys() and
          all(text.strip() and not any(bad in text for bad in ("�","□","?"))
              for row in loc.values() for text in row.values()) and
          {"Access","FrameLimit","VSync","Mute","FieldView","Defaults","Invert","MoveGroup"} <= loc["en"].keys() and
          all(row.keys() == loc["en"].keys() for row in loc.values()), result["language_keys"])
    for actor in actors:
        if isinstance(actor, ue.LabVesselActor):
            fx=actor.get_components_by_class(ue.NiagaraComponent)
            check(len(fx)==3 and all(not c.get_editor_property("auto_activate") and not c.get_editor_property("hidden_in_game") for c in fx),"vessel particle components")
            label = str(actor.get_editor_property("vessel_name"))
            check(label in loc["en"], label)
            check(actor.get_editor_property("fast_liquid_material").get_name() == "M_LabLiquid_Fast", label)
    hood = [a for a in actors if isinstance(a,ue.LabVesselActor) and a.get_editor_property("under_hood")]
    check(len(hood) == 1 and abs(hood[0].get_actor_location().y + 420) < 1, "Hood placement")
    result["hood_vessels"] = len(hood)
    result["status"] = "passed"


try:
    run()
except Exception:
    result["error"] = traceback.format_exc()
    raise
finally:
    REPORT.parent.mkdir(exist_ok=True)
    REPORT.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
