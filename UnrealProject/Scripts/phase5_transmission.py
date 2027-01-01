"""Rebuild only liquid material assets after a shader revision, retaining the generated map."""
from pathlib import Path
import sys
import unreal
sys.path.insert(0,str(Path(__file__).resolve().parent))
import ue5_build_playable_lab as lab
lab.u=unreal
lab.AT=unreal.AssetToolsHelpers.get_asset_tools()
lab.E=unreal.EditorAssetLibrary
lab.MEL=unreal.MaterialEditingLibrary
lab.MESH[lab.LIQUID]=lab.require(lab.E.load_asset('/Game/Art/Glassware/SM_LabGlasswareAndTools_UE5_'+lab.LIQUID),'Find liquid volume')
lab.liquid_material(False)
lab.liquid_material(True)
unreal.log('PHASE5_TRANSMISSION_OK')
