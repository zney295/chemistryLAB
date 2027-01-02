"""UE commandlet for the isolated demo project only."""
import json
from pathlib import Path
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
if project.parent.name!='P5D' or project.name!='Lab' or project.parent.parent.name!='Builds':
    raise RuntimeError('Refusing to change the authoring level')
data=json.loads((project/'Content/Data/reagents.json').read_text('utf8'))
allowed={r['id'] for r in data}
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
if not levels.load_level('/Game/Maps/L_ChemistryLab'):
    raise RuntimeError('Missing lab')
slots=[]
seen=set()
for actor in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors():
    if not isinstance(actor,u.LabDirectToolActor): continue
    labels=actor.get_editor_property('cabinet_labels')
    if not len(labels): continue
    filtered={str(k):v for k,v in labels.items() if str(k) in allowed}
    if not filtered or any(not v for v in filtered.values()): raise RuntimeError('Missing demo label')
    actor.modify()
    actor.set_editor_property('cabinet_labels',filtered)
    seen.update(filtered)
    if actor.get_editor_property('chemical'): raise RuntimeError('Loose stock in demo')
    if any(r['id'] in filtered and r['container']!=actor.get_editor_property('slot_type') for r in data):
        raise RuntimeError('Mismatched demo container')
    slots.append(str(actor.get_editor_property('slot_type')))
if sorted(slots)!=['alkali','amber','amber','clear','clear','powder','powder','powder'] or seen!=allowed: raise RuntimeError((slots,seen))
if not levels.save_current_level(): raise RuntimeError('Demo map save failed')
u.log('DEMO_MAP_OK '+str(len(seen)))
