"""Import the selected unmodified UE frame as a dedicated demo end texture."""
from pathlib import Path
import sys
import unreal as u

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ue5_build_playable_lab as lab

lab.u = u
lab.AT = u.AssetToolsHelpers.get_asset_tools()
lab.E = u.EditorAssetLibrary
file = lab.EXPORT / "Catalog/Scene_DemoEnd.png"
assert file.read_bytes()[:8] == b"\x89PNG\r\n\x1a\n"
job = lab.task("Catalog",file)
lab.AT.import_asset_tasks([job])
tex, = lab.imported(job)
assert tex.get_name()=="Scene_DemoEnd"
tex.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_EDITOR_ICON)
tex.set_editor_property("srgb",True)
tex.set_editor_property("never_stream",True)
assert lab.E.save_loaded_asset(tex, False)
u.log("PHASE6_BANNER_PASS")
