"""Re-seat the enlarged pipette in the artist-edited map, preserving all other actors."""
import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_ChemistryLab")
actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
pipette,=[a for a in actors if isinstance(a,u.LabDirectToolActor) and a.get_actor_label()=="HCl pipette"]
body=pipette.get_editor_property("body")
assert body.get_editor_property("static_mesh").get_name().endswith("Tool_GraduatedPipette_10ml")
shade=pipette.get_editor_property("footprint")
center,extent,_=u.SystemLibrary.get_component_bounds(body)
delta=95.0-center.z+extent.z
u.log("GLASS_PIPETTE_SEAT delta_cm=%.6f" % delta)
assert abs(delta)<.12
pipette.modify()
shade.modify()
pipette.set_actor_location(pipette.get_actor_location()+u.Vector(0,0,delta),False,True)
center,extent,_=u.SystemLibrary.get_component_bounds(body)
assert abs(center.z-extent.z-95)<.001
shade.set_world_location(u.Vector(center.x,center.y,95.035),False,True)
shade.set_world_scale3d(u.Vector(.031*extent.x,.031*extent.y,1.))
assert levels.save_current_level()
u.log("GLASS_PIPETTE_PASS")
