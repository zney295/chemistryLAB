"""Export only the public edition into an isolated cook tree. Never edit the live catalogs."""
from pathlib import Path
import json
from phase5_run import project, root, reports, save, sha

# Includes the fixed bench, tutorial stocks and all single-ion dispatch standards.
PUBLIC=frozenset("""
water copper-sulfate sodium-hydroxide ammonia hydrochloric-acid acetic-acid silver-nitrate
nitric-acid sodium potassium lead-nitrate potassium-iodide hydrogen-peroxide ammonium-nitrate
strontium-chloride barium-chloride lithium-chloride calcium-chloride glucose copper
iodine sodium-hypochlorite iron-iii-chloride potassium-permanganate starch cobalt-chloride
nickel-sulfate potassium-dichromate potassium-thiocyanate sodium-chloride sodium-carbonate
calcium-carbonate sodium-sulfate lithium-nitrate potassium-nitrate sodium-nitrate
strontium-nitrate barium-nitrate calcium-nitrate manganese-dioxide sodium-bicarbonate
calcite quartz malachite baking-soda vinegar eggshell
""".split())

def export(dest):
    assert (root/'Builds').resolve() in dest.resolve().parents
    data=project/'Content/Data'
    read=lambda name:json.loads((data/(name+'.json')).read_text('utf-8-sig'))
    reagents,contracts,translations=map(read,['reagents','contracts','localization'])
    chosen=[x for x in reagents if x['id'] in PUBLIC]
    jobs=[x for x in contracts if x['chapter'] in (1,2)]
    assert len(chosen)==len(PUBLIC) and {x['id'] for x in chosen}==PUBLIC
    assert [x['chapter'] for x in jobs]==[1]*6+[2]*6
    hidden={x['id'] for x in contracts if x['chapter']>2}
    drop=hidden|{p+str(n) for n in range(3,6) for p in ('Chapter','Brief','Group')}
    drop.update(prefix+x['id'] for x in reagents if x['id'] not in PUBLIC for prefix in ('Supply.','Use.'))
    tables={lang:{k:v for k,v in table.items() if k not in drop} for lang,table in translations.items()}
    assert len(tables)==12 and all(set(t)==set(tables['en']) and all(v.strip() for v in t.values()) for t in tables.values())
    assert all(x['id'] in tables['en'] for x in jobs)
    dest.mkdir(parents=True,exist_ok=True)
    for name,rows in [('reagents',chosen),('contracts',jobs),('localization',tables)]:
        save(dest/(name+'.json'),rows)
    info=dict(reagents=len(chosen),contracts=len(jobs),minerals=sum(x.get('family')=='natural' for x in chosen),
              locales=len(tables),keys=len(tables['en']),chapters=[1,2],removed_contracts=len(hidden),
              sha256={p.name:sha(p) for p in dest.glob('*.json')})
    save(reports/'DemoData.json',info)
    print(info)
if __name__=='__main__': export(root/'Builds/P5D/Lab/Content/Data')
