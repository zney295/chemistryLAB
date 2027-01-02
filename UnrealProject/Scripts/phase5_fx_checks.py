"""Verify logged sample measurements, emitter settings and grip poses for actual screenshots."""
from pathlib import Path
import argparse
import csv
import json

root=Path(__file__).resolve().parents[1]
folder=root.parent/'Reports/Overnight_Phase5'


def measurements(path):
    with path.open(encoding='utf-8-sig') as stream:
        rows=list(csv.reader(stream,delimiter='\t'))
    def group(tag):
        return [r[1:] for r in rows if r and r[0]==tag]
    checks={}
    def test(name,ok):
        checks[name]=bool(ok)
    catalog=group('catalog')[0]
    test('complete_capture',len(group('shot'))==35)
    results={}
    for n,samples,gap,z,center,moved,broken,narrow,metal,fire,na,k,light in group('surface'):
        n=int(n)
        results[n]=dict(steps_with_metal=int(samples),min_clearance_cm=float(gap),
                        z_error_cm=float(z),source_offset_cm=float(center),travel_cm=float(moved),
                        broken=bool(int(broken)),narrow_warning=bool(int(narrow)),
                        metal=bool(int(metal)),flame=bool(int(fire)),
                        sodium_mol=float(na),potassium_mol=float(k),light_intensity=float(light))
    test('eight_surface_scenes',set(results)=={30,31,32,33,34,35,44,48})
    test('surface_z_and_source',all(r['z_error_cm']<=.001 and r['source_offset_cm']<=.001 and
         r['steps_with_metal']>=20 for r in results.values()))
    test('radial_clearance',all(r['min_clearance_cm']>0 for r in results.values()))
    test('metal_flame_light',all(results[i]['metal'] and results[i]['flame'] and
         results[i]['light_intensity']>0 and results[i]['potassium_mol' if i==31 else 'sodium_mol']>0
         for i in [30,31,32,34,35]))
    test('consumed',not any(results[44][x] for x in ('metal','flame','light_intensity','sodium_mol','potassium_mol')))
    test('narrow_and_wide',results[32]['narrow_warning'] and not results[30]['narrow_warning'] and
         not results[30]['broken'] and results[33]['broken'])
    test('classroom',not results[34]['broken'] and results[34]['narrow_warning'])
    test('motion',results[35]['travel_cm']<.001 and all(results[i]['travel_cm']>.1 for i in [30,31]))
    fast=catalog[3]=='D3D11'
    emitter={(int(n),tag):dict(active=bool(int(on)),fast=bool(int(potato)),rate=float(rate),value=float(value),bound=bool(int(ok)))
             for n,tag,on,potato,rate,value,ok in group('emitter')}
    test('surface_emission',all(emitter[i,'surface']['active'] and emitter[i,'surface']['bound'] and
         emitter[i,'surface']['value']==1 and emitter[i,'surface']['fast']==fast for i in (30,31,32,34,35)))
    test('restrained_sparks',0<emitter[30,'spark']['value']<=1 and emitter[34,'spark']['value']<=.12 and
         emitter[35,'spark']['value']<=.12)
    hood={int(n):dict(opacity=float(opacity),active=bool(int(active))) for n,opacity,active in group('hood')}
    test('hood',emitter[1,'hood']['value']==0 and emitter[2,'hood']['value']>.5 and
         all(emitter[i,'hood']['active'] and emitter[i,'hood']['bound'] for i in (1,2)) and
         len(group('hood'))==2 and set(hood)=={1,2} and all(h['active'] for h in hood.values()) and
         0<hood[2]['opacity']<hood[1]['opacity']<=1)
    focus={int(n):dict(highlight=bool(int(aim)),seconds=float(t),blur=float(blur)) for n,aim,t,blur in group('focus')}
    # ReleaseFrame runs the effects sequence in ChaosSandbox. TrackRisks clears
    # the exposure timer there and in Classroom. Career tests live in LabProgress.
    test('sandbox_no_exposure',all(focus[i]['seconds']==0 and focus[i]['blur']==0 for i in (1,2)))
    test('aim',focus[43]['highlight'])
    test('thermal_shock', group('shock')==[['1','1']])
    test('classroom_no_blur',focus[46]['seconds']==0 and focus[46]['blur']==0)
    stocks={key:color for _,key,ok,color in group('stock') if int(ok)}
    data=json.loads((root/'Content/Data/reagents.json').read_text(encoding='utf-8-sig'))
    expected={item['id']:item.get('stock_rgb','FFFFFF') for item in data}
    test('cabinet_tint',len(stocks)==6 and all(color==expected[key]+'FF' for key,color in stocks.items()))
    poses=group('pose')
    test('grip_socket',len(poses)==11 and all(int(p[-1]) for p in poses))
    test('pose_coverage',len({p[1] for p in poses})==4)
    reach={int(n):float(x) for n,x,*_ in group('hand')}
    test('contact_lift_close',all(reach[i]>.9 for i in [14,15,17,23]) and reach[16]==reach[18]==0)
    fade=group('fade')
    test('instant_and_blended',any(float(t)==1 and int(q) for _,_,q,t,_ in fade) and
         any(.02<float(t)<.99 and not int(q) for _,_,q,t,_ in fade))
    failures=[k for k,v in checks.items() if not v]
    return dict(source=path.name,passed=not failures,failures=failures,checks=checks,measurements=results,
                focus=focus,hood=hood,emitter={str(i)+'_'+t:x for (i,t),x in emitter.items()},stock_tints=stocks,
                hand_reach=reach,poses=poses,transition_samples=fade)


if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('edition',choices=('Dev','Demo','Full'))
    args=cli.parse_args()
    name='Phase5B_' if args.edition=='Dev' else f'Phase5C_{args.edition}_effects_'
    outputs=[measurements(folder/(name+tag+'_vi.tsv')) for tag in ('dx12_1920x1080','dx11_1280x720')]
    for entry in outputs: print(entry['source'],entry['failures'])
    (folder/f'Effects_{args.edition}.json').write_text(json.dumps(outputs,indent=2),encoding='utf8')
    if not all(entry['passed'] for entry in outputs): raise SystemExit(1)
