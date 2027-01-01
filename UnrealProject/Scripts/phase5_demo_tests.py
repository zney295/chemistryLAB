"""Exercise just the public data via the Release DLL, before cooking."""
import sys, ctypes as ct, json
from phase5_run import core, reports, save, root
sys.path.insert(0,str(core/'tests'))
import phase4a_measurements as api

def test(data):
    api.DATA=data
    lab=api.Lab()
    try:
        lab.close()
        create=lab.lib.chemsim_create_from_memory
        create.restype=ct.c_void_p
        lab.sim=ct.c_void_p(create((data/'reagents.json').read_bytes(),(data/'contracts.json').read_bytes()))
        assert lab.sim
        for i in (1,2,3):
            lab.reset(i)
            assert lab.lib.chemsim_vessel_configure(lab.sim,i,ct.c_double(250),1)
        jobs=json.loads((data/'contracts.json').read_text('utf8'))
        scores=[lab.contract(row)['score'] for row in jobs]
        assert scores==[100]*12
        peaks=[]
        for stock,expected in [([('potassium-permanganate',.013)],525),
                               ([('iron-iii-chloride',.016),('potassium-thiocyanate',.004)],480),
                               ([('copper-sulfate',1.596)],750)]:
            lab.reset()
            lab.dose('water',100)
            for name,grams in stock: lab.powder(name,grams)
            peaks.append(lab.spectrum()['nm'])
            assert abs(peaks[-1]-expected)<3
        endpoints=[lab.titration(flag)['endpoint'] for flag in (True,False)]
        for seed in range(128):
            lab.reset()
            buf=ct.create_string_buffer(1024)
            assert not lab.lib.chemsim_endless_generate(lab.sim,ct.c_uint64(seed),1,1,buf,ct.c_size_t(len(buf))),seed
        save(reports/'DemoTests.json',dict(scores=scores,dispatch_seeds=128,peaks=peaks,endpoints=endpoints))
        print('Demo 12/12, 128 novice seeds, 3 spectra and 2 titrations')
    finally:
        lab.close()
if __name__=='__main__': test(root/'Builds/P5D/Lab/Content/Data')
