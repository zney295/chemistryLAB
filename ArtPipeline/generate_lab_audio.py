"""Deterministic procedural UE5 lab sounds. Run with stock Python 3."""
import random
import struct
import wave
from math import sin, cos, exp, tau
from pathlib import Path

RATE = 44100
OUT = Path(__file__).resolve().parent / 'Exports' / 'Audio'
rng = random.Random(713)


def band(count, low, high):
    """Difference of two one-pole low passes."""
    a, b = [1 - exp(-tau*f/RATE) for f in (low, high)]
    slow = fast = 0.
    samples = []
    for _ in range(count):
        white = rng.uniform(-1, 1)
        slow += a*(white-slow)
        fast += b*(white-fast)
        samples.append(fast-slow)
    return samples


def bubbles(samples, density, low, high, decay, gain):
    for _ in range(round(density*len(samples)/RATE)):
        start = rng.randrange(len(samples))
        freq = rng.uniform(low, high)
        amp = gain*rng.uniform(.2, 1)
        for j in range(min(len(samples)-start, round(7*decay*RATE))):
            t = j/RATE
            samples[start+j] += (amp*(1-exp(-2500*t))*exp(-t/decay)
                                 * sin(tau*freq*t*(1+.13*t/decay)))


def render(name, seconds, samples, peak, loop=False):
    size = round(seconds*RATE)
    if loop:
        # Blend the continuation after the last frame into the opening.
        overlap = len(samples)-size
        for i in range(overlap):
            w = .5-.5*cos(tau*.5*i/(overlap-1))
            samples[i] = samples[size+i]*(1-w)+samples[i]*w
        del samples[size:]
        weights = [1.]*size
    else:
        weights = [min(1, i/44, (size-1-i)/400) for i in range(size)]
    bias = sum(x*w for x,w in zip(samples, weights))/sum(weights)
    signal = [(x-bias)*w for x,w in zip(samples, weights)]
    scale = 32767*peak/max(map(abs, signal))
    pcm = [round(x*scale) for x in signal]
    # Distribute quantization residue over interior samples for exact zero DC.
    residue = sum(pcm)
    for i in rng.sample(range(1, size-1), abs(residue)):
        pcm[i] -= 1 if residue > 0 else -1
    if loop:
        # Rotate to a quiet, continuous junction without inserting silence.
        cut = min(range(size), key=lambda i: abs(pcm[i]-pcm[i-1])*8+abs(pcm[i]))
        pcm = pcm[cut:]+pcm[:cut]
    path = OUT / (name+'.wav')
    with wave.open(str(path), 'wb') as dst:
        dst.setparams((1, 2, RATE, size, 'NONE', 'not compressed'))
        dst.writeframes(struct.pack(f'<{size}h', *pcm))
    raw = path.read_bytes()
    assert raw[:4] == b'RIFF' and raw[8:12] == b'WAVE' and len(raw) == 44+2*size
    with wave.open(str(path), 'rb') as src:
        assert src.getparams()[:5] == (1, 2, RATE, size, 'NONE')
        data = struct.unpack(f'<{size}h', src.readframes(size))
    level = max(map(abs, data))/32767
    step = abs(data[0]-data[-1])
    print(path.name, len(raw), size, round(level, 5), 'edge step', step)
    assert sum(data) == 0 and 0 < level <= .85 and step <= 10


def continuous():
    n = round(2.62*RATE)
    pour = [x*(.75+.14*sin(tau*3*i/RATE)+.08*sin(tau*7.2*i/RATE))
            for i,x in enumerate(band(n, 410, 3700))]
    bubbles(pour, 65, 460, 1190, .011, .17)
    render('SFX_PourLiquid', 2.5, pour, .72, True)
    fizz = [.17*x for x in band(n, 3000, 10300)]
    bubbles(fizz, 196, 1500, 5200, .003, .28)
    render('SFX_FizzBubbles', 2.5, fizz, .68, True)
    boil = band(n, 65, 490)
    bubbles(boil, 39, 84, 330, .032, .17)
    render('SFX_Boiling', 2.5, boil, .7, True)
    flame = [(x+.14*y)*(1+.09*sin(tau*5*i/RATE))
             for i,(x,y) in enumerate(zip(band(n, 95, 710), band(n, 2100, 7800)))]
    render('SFX_BunsenFlame', 2.5, flame, .58, True)
    hum = [x+.043*sin(tau*100*t)+.013*sin(tau*200*t)+.008*sin(tau*50*t)
           for i,x in enumerate(band(round(4.12*RATE), 42, 530)) for t in [i/RATE]]
    render('AMB_LabHum', 4, hum, .21, True)
    alarm = []
    for i in range(round(1.62*RATE)):
        t = i/RATE % .75
        f = 880 if t < .375 else 660
        u = t % .375
        env = min(1, u/.012)*exp(-5*u)*max(0, min(1, (.33-u)/.045))
        alarm.append(env*(sin(tau*f*u)+.14*sin(tau*2*f*u)))
    render('SFX_HazardAlarm', 1.5, alarm, .62, True)


def transients():
    def times(seconds):
        return (i/RATE for i in range(round(seconds*RATE)))

    render('SFX_DropDrip', .25,
           [exp(-33*t)*sin(tau*(620*t+32*(t+.03*exp(-t/.03))*30))
            +.25*exp(-100*t)*sin(tau*2450*t) for t in times(.25)], .75)
    modes = [(1850, 1, 13), (1861, .33, 17), (3700, .42, 21),
             (4970, .35, 28), (7240, .19, 54)]
    render('SFX_GlassClink', .35,
           [sum(a*exp(-d*t)*sin(tau*f*t) for f,a,d in modes) for t in times(.35)], .78)
    scrape = []
    for t,x in zip(times(.35), band(round(.35*RATE), 780, 4800)):
        u = max(0, t-.273)
        scrape.append(x*(.55+.4*sin(tau*(15*t+11*t*t)))*max(0, 1-(t/.28)**5)
                      +.35*exp(-61*u)*sin(tau*415*u))
    render('SFX_CapUnscrew', .35, scrape, .73)
    render('SFX_PhBeep', .2, [sin(tau*1250*t)*min(1, t/.006, (.2-t)/.018)
                              for t in times(.2)], .45)


def impacts():
    rng.seed(905)
    # Short pressure transient with two wall reflections and a decaying rumble.
    n = round(1.35*RATE)
    body, air = band(n,32,245), band(n,650,8400)
    hit = []
    for i in range(n):
        t = i/RATE
        sample = (2.1*air[i]*exp(-48*t)+6*body[i]*exp(-5.8*t)
                  +.72*sin(tau*(47*t+2.8*(1-exp(-42*t))))*exp(-9*t))
        hit.append(sample)
    for i in range(n-1,0,-1):
        for delay, gain in ((.047,.26),(.108,.12)):
            if i>int(delay*RATE):
                hit[i]+=gain*hit[i-int(delay*RATE)]
    render('SFX_Blast',1.35,hit,.79)
    n = round(.36*RATE)
    rail = band(n,240,1750)
    slide = []
    for i,x in enumerate(rail):
        t=i/RATE
        u=max(0,t-.286)
        slide.append(x*.42*sin(min(1,t/.29)*tau/2)+.55*sin(155*tau*u)*exp(-70*u))
    render('SFX_Drawer',.36,slide,.36)


def interface():
    """Non-musical, short mechanical transients. UI gain is applied by Slate."""
    rng.seed(391)
    for name, seconds, body_hz, decay, noise, pitch_change, peak in [
        ("Click", .075, 1050, 86, .65, -.14, .29),
        ("Back", .115, 530, 45, .38, -.35, .28),
        ("Toggle", .090, 760, 66, .58, .25, .29),
        ("Purchase", .18, 1370, 24, .19, .05, .32),
        ("Error", .14, 245, 30, .44, -.19, .31),
        ("Discovery", .19, 960, 21, .15, .28, .28),
        ("Achievement", .32, 1180, 13, .12, .08, .31),
    ]:
        count = round(seconds * RATE)
        air = band(count, 400, 5800)
        samples = []
        for i, x in enumerate(air):
            t = i / RATE
            phase = tau * body_hz * t * (1 + pitch_change * t / seconds)
            click = noise * x * 4 * exp(-200*t)
            ring = sin(phase) + .26*sin(2.31*phase) + .13*sin(3.79*phase)
            samples.append((click + ring*exp(-decay*t)) * (1-exp(-1500*t)))
        render("UI_"+name, seconds, samples, peak)


def shatter():
    # Short brittle snap followed by damped, inharmonic glass fragments.
    # Independent seed keeps all existing waves and future rerenders identical.
    rng.seed(50821)
    seconds=.78
    count=round(seconds*RATE)
    samples=[.88*x*exp(-i/(RATE*.025)) for i,x in enumerate(band(count,720,9850))]
    for piece in range(34):
        delay=0. if piece==0 else rng.triangular(.006,.48,.045)
        start=int(delay*RATE)
        freq=rng.uniform(950,4950)
        decay=rng.uniform(.019,.081)
        gain=(.26 if not piece else rng.uniform(.034,.106))*exp(-delay*5)
        for i in range(start,min(count,start+int(6*decay*RATE))):
            t=(i-start)/RATE
            samples[i]+=gain*(1-exp(-4200*t))*exp(-t/decay)*(sin(tau*freq*t)+.29*sin(tau*freq*2.174*t))
    render("SFX_GlassBreak",seconds,samples,.79)


if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True)
    continuous()
    transients()
    impacts()
    interface()
    shatter()
