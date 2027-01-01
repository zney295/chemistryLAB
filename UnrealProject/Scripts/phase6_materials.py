"""Rebuild only the optics graphs between GPU reviews, preserving the generated level."""
import sys
from pathlib import Path
import unreal as u

sys.path.insert(0,str(Path(__file__).resolve().parent))
import ue5_build_playable_lab as lab

lab.u=u
lab.AT=u.AssetToolsHelpers.get_asset_tools()
lab.E=u.EditorAssetLibrary
lab.MEL=u.MaterialEditingLibrary
lab.surface_materials()
lab.liquid_material()
lab.liquid_material(fast=True)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert levels.load_level(lab.MAP)
strips=[a for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
        if isinstance(a,u.RectLight) and a.get_actor_label().startswith("Glass strip")]
assert len(strips)==2
for a in strips:
    a.set_editor_property("tags",["LabStrip"])
    light=a.get_component_by_class(u.RectLightComponent)
    light.set_editor_property("intensity",3.6)
    light.set_editor_property("attenuation_radius",138.)
assert levels.save_current_level()
u.log("PHASE6_MATERIALS_PASS")
