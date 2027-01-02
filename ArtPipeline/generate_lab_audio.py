"""Studio-grade procedural audio synthesis for Chemistry Lab 3D (UE 5.9).

Generates 23 deterministic 44.1 kHz 16-bit PCM WAV assets into
ArtPipeline/Exports/Audio/:
  - 3 stereo adaptive BGM loops (exact bar-aligned circular-reverb loops):
      BGM_Lobby       (72 BPM, 8 bars, 26.667 s, D Lydian Alpine felt piano + glass)
      BGM_LabCalm     (84 BPM, 8 bars, 22.857 s, D Major scientific minimalism)
      BGM_LabTension  (84 BPM, 8 bars, 22.857 s, D Minor/Phrygian hazard stem)
  - 1 stereo ambient bed:
      AMB_LabHum      (8.0 s seamless Alpine lab HVAC & cleanroom airflow)
  - 12 mono 3D-ready physical lab SFX:
      SFX_PourLiquid, SFX_FizzBubbles, SFX_Boiling, SFX_BunsenFlame,
      SFX_HazardAlarm, SFX_DropDrip, SFX_GlassClink, SFX_GlassBreak,
      SFX_CapUnscrew, SFX_PhBeep, SFX_Blast, SFX_Drawer
  - 7 crisp UI feedback transients (<= 0.48 s, D Major crystalline palette):
      UI_Click, UI_Back, UI_Toggle, UI_Purchase, UI_Error,
      UI_Discovery, UI_Achievement

Requires Python 3 + NumPy.
"""
from __future__ import annotations

import json
import math
import struct
import wave
from pathlib import Path

import numpy as np

RATE = 44100
TAU = 2.0 * math.pi
OUT = Path(__file__).resolve().parent / "Exports" / "Audio"


# ---------------------------------------------------------------------------
# Musical Theory & Pitch Helpers
# ---------------------------------------------------------------------------

NOTE_SEMITONES = {
    "C": 0, "C#": 1, "Db": 1, "D": 2, "D#": 3, "Eb": 3,
    "E": 4, "F": 5, "F#": 6, "Gb": 6, "G": 7, "G#": 8,
    "Ab": 8, "A": 9, "A#": 10, "Bb": 10, "B": 11,
}


def midi_to_hz(midi: float) -> float:
    return 440.0 * (2.0 ** ((midi - 69.0) / 12.0))


def note_hz(name: str) -> float:
    """Convert note name like 'D4', 'F#5', 'Bb3' to Hz."""
    if len(name) >= 2 and name[1] in "#b":
        pitch, octave = name[:2], int(name[2:])
    else:
        pitch, octave = name[:1], int(name[1:])
    return midi_to_hz((octave + 1) * 12 + NOTE_SEMITONES[pitch])


# ---------------------------------------------------------------------------
# Core NumPy DSP Utilities (Filters, Reverb, Delay, Limiting, Rendering)
# ---------------------------------------------------------------------------

def fft_band(x: np.ndarray, low_hz: float | None = None, high_hz: float | None = None,
             order: float = 2.0) -> np.ndarray:
    """Smooth zero-phase Butterworth-like frequency shaping via rFFT."""
    n = x.shape[-1]
    freqs = np.fft.rfftfreq(n, d=1.0 / RATE)
    gain = np.ones_like(freqs)
    if low_hz is not None and low_hz > 0:
        ratio = np.maximum(freqs, 1e-6) / low_hz
        gain /= np.sqrt(1.0 + ratio ** (-2.0 * order))
        gain[0] = 0.0
    if high_hz is not None and high_hz > 0:
        ratio = freqs / high_hz
        gain /= np.sqrt(1.0 + ratio ** (2.0 * order))
    spec = np.fft.rfft(x, axis=-1)
    return np.fft.irfft(spec * gain, n=n, axis=-1)


def fft_peak_eq(x: np.ndarray, center_hz: float, q: float, gain_db: float) -> np.ndarray:
    """Parametric peaking EQ via frequency-domain bell curve."""
    n = x.shape[-1]
    freqs = np.fft.rfftfreq(n, d=1.0 / RATE)
    bw = center_hz / max(q, 0.2)
    bell = np.exp(-0.5 * ((freqs - center_hz) / (0.5 * bw)) ** 2)
    mult = 10.0 ** ((gain_db * bell) / 20.0)
    spec = np.fft.rfft(x, axis=-1)
    return np.fft.irfft(spec * mult, n=n, axis=-1)


def make_room_ir(seconds: float, decay_s: float, predelay_ms: float,
                 bright_hz: float, seed: int, stereo: bool = True) -> np.ndarray:
    """Synthesize a smooth velvet-noise stereo studio/lab impulse response."""
    rng = np.random.default_rng(seed)
    n = round(seconds * RATE)
    ch = 2 if stereo else 1
    ir = np.zeros((ch, n), dtype=np.float64)
    pre = round(predelay_ms * 0.001 * RATE)
    t = np.arange(n, dtype=np.float64) / RATE

    # Early reflections modeled on a timber-and-glass Alpine lab space.
    early = [
        (0.011, 0.52, 0.38), (0.019, 0.36, 0.48), (0.029, 0.41, 0.29),
        (0.041, 0.27, 0.35), (0.058, 0.22, 0.19), (0.079, 0.17, 0.21),
    ]
    for delay_s, gl, gr in early:
        idx = pre + round(delay_s * RATE)
        if idx < n:
            ir[0, idx] += gl
            if stereo:
                ir[1, min(n - 1, idx + 7)] += gr

    # Dense decorrelated diffuse tail with natural high-frequency air damping.
    tail_len = max(0, n - pre)
    if tail_len > 0:
        env = np.exp(-np.maximum(0.0, t[pre:] - predelay_ms * 0.001) / decay_s)
        fade_in = np.minimum(1.0, np.arange(tail_len) / (0.035 * RATE))
        for c in range(ch):
            noise = rng.standard_normal(tail_len)
            bright = fft_band(noise, 140.0, bright_hz, order=1.5)
            warm = fft_band(noise, 90.0, bright_hz * 0.32, order=1.5)
            # High frequencies decay faster than low-mid warmth.
            hi_env = np.exp(-np.maximum(0.0, t[pre:] - predelay_ms * 0.001) / (decay_s * 0.48))
            ir[c, pre:] += 0.16 * fade_in * (0.45 * bright * hi_env + 0.55 * warm * env)

    norm = np.sqrt(np.mean(ir ** 2)) + 1e-12
    ir /= norm * 16.0
    return ir if stereo else ir[0]


def convolve_circular(sig: np.ndarray, ir: np.ndarray) -> np.ndarray:
    """Circular FFT convolution so reverb tails wrap seamlessly across loops."""
    n = sig.shape[-1]
    if ir.shape[-1] > n:
        ir = ir[..., :n]
    ir_pad = np.zeros_like(sig)
    ir_pad[..., :ir.shape[-1]] = ir
    return np.fft.irfft(np.fft.rfft(sig, axis=-1) * np.fft.rfft(ir_pad, axis=-1), n=n, axis=-1)


def convolve_linear(sig: np.ndarray, ir: np.ndarray) -> np.ndarray:
    """Linear FFT convolution truncated cleanly to signal length."""
    n = sig.shape[-1]
    m = ir.shape[-1]
    fft_n = 1 << (n + m - 1).bit_length()
    out = np.fft.irfft(
        np.fft.rfft(sig, n=fft_n, axis=-1) * np.fft.rfft(ir, n=fft_n, axis=-1),
        n=fft_n, axis=-1,
    )
    return out[..., :n]


def stereo_pingpong_delay(sig: np.ndarray, delay_samples: int,
                          feedback: float, wet_hp: float = 260.0,
                          wet_lp: float = 3400.0, taps: int = 6) -> np.ndarray:
    """Circular stereo ping-pong delay for seamless bar-aligned music loops."""
    out = np.zeros_like(sig)
    cur = fft_band(sig, wet_hp, wet_lp, order=1.5)
    gain = feedback
    for k in range(1, taps + 1):
        shift = (k * delay_samples) % sig.shape[-1]
        rolled = np.roll(cur, shift, axis=-1)
        if k % 2 == 1:
            rolled = rolled[::-1]
        out += gain * rolled
        gain *= feedback * 0.88
    return out


def soft_limit(sig: np.ndarray, ceiling: float = 0.86) -> np.ndarray:
    """Gentle tanh soft-knee limiter keeping true peaks safely below -1 dBTP."""
    peak = float(np.max(np.abs(sig))) + 1e-12
    if peak <= ceiling:
        return sig
    drive = peak / ceiling
    # Only compress the top 15% above knee to preserve natural dynamics.
    knee = ceiling * 0.82
    mag = np.abs(sig)
    over = np.maximum(0.0, mag - knee)
    headroom = ceiling - knee
    shaped = np.where(mag <= knee, mag, knee + headroom * np.tanh(over / (headroom * max(1.0, drive * 0.85))))
    return np.sign(sig) * shaped


def make_loop_noise(size: int, overlap: int, low_hz: float, high_hz: float,
                    rng: np.random.Generator, order: float = 2.0) -> np.ndarray:
    """Seamless band-limited noise buffer using cosine crossfade overlap."""
    raw = rng.standard_normal(size + overlap)
    filt = fft_band(raw, low_hz, high_hz, order=order)
    w = 0.5 - 0.5 * np.cos(math.pi * np.linspace(0.0, 1.0, overlap))
    out = filt[:size].copy()
    out[:overlap] = filt[size:] * (1.0 - w) + out[:overlap] * w
    return out


def render_wav(name: str, signal: np.ndarray, target_peak: float,
               loop: bool = False, ui_zero_edges: bool = False,
               stats: dict | None = None) -> None:
    """Normalize, zero-DC, check loop continuity, and write 16-bit PCM WAV."""
    arr = np.asarray(signal, dtype=np.float64)
    if arr.ndim == 1:
        channels = 1
        arr = arr[None, :]
    else:
        channels = arr.shape[0]
    size = arr.shape[1]

    if not loop:
        fade_in = min(44, size // 12)
        fade_out = min(480, size // 5)
        env = np.ones(size, dtype=np.float64)
        if fade_in > 1:
            env[:fade_in] = 0.5 - 0.5 * np.cos(math.pi * np.linspace(0.0, 1.0, fade_in))
        if fade_out > 1:
            env[-fade_out:] = 0.5 + 0.5 * np.cos(math.pi * np.linspace(0.0, 1.0, fade_out))
        arr = arr * env[None, :]

    # Remove any sub-DC offset per channel.
    arr = arr - np.mean(arr, axis=1, keepdims=True)
    if not loop:
        # Re-anchor endpoints cleanly after DC removal.
        arr[:, 0] = 0.0
        arr[:, -1] = 0.0

    peak = float(np.max(np.abs(arr))) + 1e-12
    arr = arr * (target_peak / peak)
    arr = soft_limit(arr, ceiling=min(0.88, max(target_peak * 1.02, 0.85)))
    # Re-scale exactly to target_peak if soft limiter attenuated slightly.
    peak2 = float(np.max(np.abs(arr))) + 1e-12
    arr = arr * (target_peak / peak2)

    if ui_zero_edges:
        arr[:, 0] = 0.0
        arr[:, -1] = 0.0

    pcm = np.rint(np.clip(arr, -0.999, 0.999) * 32767.0).astype(np.int64)

    # Distribute integer quantization DC residue across interior samples.
    rng = np.random.default_rng(abs(hash(name)) % (2**32))
    for c in range(channels):
        if ui_zero_edges:
            pcm[c, 0] = 0
            pcm[c, -1] = 0
        residue = int(np.sum(pcm[c]))
        if residue != 0 and size > 4:
            step = -1 if residue > 0 else 1
            count = abs(residue)
            idx = rng.integers(2, size - 2, size=count)
            np.add.at(pcm[c], idx, step)

    if loop:
        # Smooth the 16-sample wrap boundary subtly if needed so step is minimal.
        if channels == 1:
            edge = int(abs(pcm[0, 0] - pcm[0, -1]))
            if edge > 12:
                # Find quietest continuous rotation only for non-bar-locked ambience/SFX.
                if not name.startswith("BGM_"):
                    diffs = np.abs(pcm[0] - np.roll(pcm[0], 1)) * 8 + np.abs(pcm[0])
                    cut = int(np.argmin(diffs))
                    pcm = np.roll(pcm, -cut, axis=1)
                else:
                    # Bar-aligned BGM: tiny 64-sample cosine crossfade at wrap.
                    xf = 64
                    w = 0.5 - 0.5 * np.cos(math.pi * np.linspace(0.0, 1.0, xf))
                    tail = pcm[:, -xf:].astype(np.float64)
                    head = pcm[:, :xf].astype(np.float64)
                    blended = np.rint(head * w + tail * (1.0 - w)).astype(np.int64)
                    pcm[:, :xf] = blended
                    pcm[:, -1] = pcm[:, 0]
        else:
            xf = 96
            w = 0.5 - 0.5 * np.cos(math.pi * np.linspace(0.0, 1.0, xf))
            mid = 0.5 * (pcm[:, 0] + pcm[:, -1])
            for c in range(channels):
                # Micro-blend first/last 48 samples toward midpoint to eliminate clicks.
                h = 48
                wh = 0.5 - 0.5 * np.cos(math.pi * np.linspace(0.0, 1.0, h))
                pcm[c, :h] = np.rint(mid[c] * (1.0 - wh) + pcm[c, :h] * wh).astype(np.int64)
                pcm[c, -h:] = np.rint(pcm[c, -h:] * (1.0 - wh) + mid[c] * wh).astype(np.int64)

    pcm16 = np.clip(pcm, -32767, 32767).astype("<i2")
    interleaved = pcm16.T.reshape(-1) if channels == 2 else pcm16[0]

    path = OUT / f"{name}.wav"
    with wave.open(str(path), "wb") as dst:
        dst.setparams((channels, 2, RATE, size, "NONE", "not compressed"))
        dst.writeframes(interleaved.tobytes())

    # Self-verify WAV integrity & acoustic metrics.
    raw = path.read_bytes()
    assert raw[:4] == b"RIFF" and raw[8:12] == b"WAVE"
    assert len(raw) == 44 + 2 * size * channels
    with wave.open(str(path), "rb") as src:
        assert src.getparams()[:5] == (channels, 2, RATE, size, "NONE")
        verify = np.frombuffer(src.readframes(size), dtype="<i2").astype(np.float64) / 32768.0
    peak_lin = float(np.max(np.abs(verify)))
    rms_lin = float(np.sqrt(np.mean(verify ** 2)))
    peak_db = round(20.0 * math.log10(max(peak_lin, 1e-9)), 2)
    rms_db = round(20.0 * math.log10(max(rms_lin, 1e-9)), 2)
    edge_step = int(max(abs(int(pcm16[c, 0]) - int(pcm16[c, -1])) for c in range(channels)))
    assert 0.0 < peak_lin <= 0.89, (name, peak_lin)
    if ui_zero_edges:
        assert pcm16[0, 0] == 0 and pcm16[0, -1] == 0 and size <= RATE // 2
    if stats is not None:
        stats[name] = {
            "channels": channels,
            "seconds": round(size / RATE, 3),
            "peak_dbfs": peak_db,
            "rms_dbfs": rms_db,
            "loop": loop,
            "edge_step": edge_step,
        }
    print(f"  {path.name:<22s} {channels}ch {size/RATE:6.3f}s  peak {peak_db:6.2f} dBFS  RMS {rms_db:6.2f} dBFS  edge {edge_step}")


# ---------------------------------------------------------------------------
# Musical Instrument Voices for Adaptive BGM
# ---------------------------------------------------------------------------

def add_stereo_wrapped(buf: np.ndarray, start: int, voice_l: np.ndarray,
                       voice_r: np.ndarray | None = None,
                       pan: float = 0.0, gain: float = 1.0) -> None:
    """Add a mono or stereo note into a circular stereo loop buffer."""
    n = buf.shape[1]
    m = len(voice_l)
    idx = (start + np.arange(m)) % n
    if voice_r is None:
        ang = (pan + 1.0) * (math.pi * 0.25)
        gl = gain * math.cos(ang)
        gr = gain * math.sin(ang)
        np.add.at(buf[0], idx, voice_l * gl)
        np.add.at(buf[1], idx, voice_l * gr)
    else:
        np.add.at(buf[0], idx, voice_l * gain)
        np.add.at(buf[1], idx, voice_r * gain)


def voice_felt_piano(freq: float, dur: float, velocity: float = 0.8) -> np.ndarray:
    """Warm felt upright piano note with soft hammer thump and gentle overtones."""
    n = round((dur + 1.8) * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    attack = 1.0 - np.exp(-t / 0.011)
    # Inharmonic stiffness typical of acoustic piano strings.
    B = 0.00018 * (freq / 261.6)
    out = np.zeros(n, dtype=np.float64)
    harmonics = [
        (1, 1.00, 0.95), (2, 0.42 * velocity, 0.58),
        (3, 0.19 * velocity, 0.36), (4, 0.08 * velocity, 0.22),
        (5, 0.03 * velocity, 0.14),
    ]
    for k, amp, decay_scale in harmonics:
        fk = freq * k * math.sqrt(1.0 + B * k * k)
        if fk >= RATE * 0.42:
            continue
        tau_d = max(0.18, (dur * 0.95 + 0.55) * decay_scale * (300.0 / max(freq, 120.0)) ** 0.35)
        # Double-string micro-detune for natural acoustic warmth.
        out += amp * np.exp(-t / tau_d) * (
            0.6 * np.sin(TAU * fk * t) + 0.4 * np.sin(TAU * (fk * 1.0008) * t + 0.3 * k)
        )
    # Soft felt hammer transient.
    hammer = 0.09 * velocity * np.exp(-t / 0.012) * np.sin(TAU * (freq * 0.5) * t)
    release = np.where(t <= dur, 1.0, np.exp(-(t - dur) / 0.38))
    return (out * attack * release + hammer) * velocity * 0.34


def voice_glass_bell(freq: float, dur: float, velocity: float = 0.7) -> np.ndarray:
    """Crystalline laboratory glass harmonica / celesta shimmer."""
    n = round((dur + 1.4) * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    attack = 1.0 - np.exp(-t / 0.018)
    vib = 1.0 + 0.0018 * np.sin(TAU * 4.6 * t) * (1.0 - np.exp(-t / 0.4))
    phase = TAU * freq * np.cumsum(vib) / RATE
    sig = (
        1.00 * np.sin(phase) * np.exp(-t / (dur * 0.85 + 0.55))
        + 0.24 * np.sin(2.0 * phase + 0.4) * np.exp(-t / (dur * 0.45 + 0.25))
        + 0.11 * np.sin(2.756 * phase) * np.exp(-t / 0.22)  # Borosilicate overtone
        + 0.05 * np.sin(4.0 * phase) * np.exp(-t / 0.14)
    )
    return sig * attack * velocity * 0.26


def voice_marimba(freq: float, dur: float, velocity: float = 0.75) -> np.ndarray:
    """Warm wooden scientific marimba / kalimba pluck for focused lab rhythm."""
    n = round((dur + 0.55) * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    attack = 1.0 - np.exp(-t / 0.0035)
    sig = (
        1.00 * np.sin(TAU * freq * t) * np.exp(-t / (0.28 * (350.0 / max(freq, 150.0)) ** 0.3))
        + 0.28 * np.sin(TAU * (freq * 3.98) * t) * np.exp(-t / 0.055)
        + 0.09 * np.sin(TAU * (freq * 9.2) * t) * np.exp(-t / 0.014)
    )
    return sig * attack * velocity * 0.32


def voice_warm_pad(freqs: list[float], dur: float, attack_s: float = 0.9,
                   release_s: float = 1.4, detune: float = 0.0028,
                   bright: float = 0.35, gain: float = 0.16) -> tuple[np.ndarray, np.ndarray]:
    """Lush stereo analog pad with slow chorused detuning and breathing LFO."""
    n = round((dur + release_s) * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    env = (1.0 - np.exp(-t / attack_s)) * np.where(t <= dur, 1.0, np.exp(-(t - dur) / (release_s * 0.45)))
    lfo = 0.85 + 0.15 * np.sin(TAU * 0.22 * t)
    left = np.zeros(n, dtype=np.float64)
    right = np.zeros(n, dtype=np.float64)
    norm = 1.0 / math.sqrt(max(1, len(freqs)))
    for idx, f in enumerate(freqs):
        ph = idx * 0.91
        l1 = np.sin(TAU * f * (1.0 - detune) * t + ph)
        l2 = bright * 0.42 * np.sin(TAU * 2.0 * f * (1.0 + detune * 0.6) * t + ph)
        l3 = bright * 0.16 * np.sin(TAU * 3.0 * f * t + ph * 1.7)
        r1 = np.sin(TAU * f * (1.0 + detune) * t + ph + 0.6)
        r2 = bright * 0.42 * np.sin(TAU * 2.0 * f * (1.0 - detune * 0.6) * t + ph + 0.4)
        r3 = bright * 0.16 * np.sin(TAU * 3.0 * f * (1.0 + detune * 0.3) * t + ph)
        left += (l1 + l2 + l3) * norm
        right += (r1 + r2 + r3) * norm
    scale = env * lfo * gain
    return left * scale, right * scale


def voice_sub_bass(freq: float, dur: float, punch: float = 0.25, gain: float = 0.30) -> np.ndarray:
    """Clean, deep warm sub-bass foundation."""
    n = round((dur + 0.35) * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    attack = 1.0 - np.exp(-t / 0.025)
    rel = np.where(t <= dur, 1.0, np.exp(-(t - dur) / 0.14))
    sig = (
        0.82 * np.sin(TAU * freq * t)
        + (0.18 + 0.22 * punch * np.exp(-t / 0.12)) * np.sin(TAU * 2.0 * freq * t)
        + 0.06 * punch * np.exp(-t / 0.08) * np.sin(TAU * 3.0 * freq * t)
    )
    return sig * attack * rel * gain


def voice_tension_pulse(freq: float, dur: float, accent: float = 1.0) -> np.ndarray:
    """Muted dark analog synth bass pulse for LabTension stem."""
    n = round((dur + 0.25) * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    env = (1.0 - np.exp(-t / 0.008)) * np.exp(-t / (dur * 0.72 + 0.06))
    # Filtered saw-like harmonic series with envelope-modulated brightness.
    bright = np.exp(-t / 0.14) * accent
    sig = (
        0.78 * np.sin(TAU * freq * t)
        + 0.42 * (0.4 + 0.6 * bright) * np.sin(TAU * 2.0 * freq * t)
        + 0.22 * bright * np.sin(TAU * 3.0 * freq * t)
        + 0.11 * bright * np.sin(TAU * 4.0 * freq * t)
        + 0.05 * bright * np.sin(TAU * 5.0 * freq * t)
    )
    return sig * env * 0.32 * accent


def voice_soft_perc(kind: str, rng: np.random.Generator, velocity: float = 0.6) -> np.ndarray:
    """Subtle laboratory-appropriate brushed percussion & heartbeat pulse."""
    if kind == "brush":
        n = round(0.085 * RATE)
        t = np.arange(n, dtype=np.float64) / RATE
        noise = fft_band(rng.standard_normal(n), 4200.0, 10800.0, order=1.5)
        return noise * np.exp(-t / 0.022) * (1.0 - np.exp(-t / 0.003)) * velocity * 0.22
    if kind == "pulse_kick":
        n = round(0.24 * RATE)
        t = np.arange(n, dtype=np.float64) / RATE
        f_inst = 46.0 + 78.0 * np.exp(-t / 0.024)
        phase = TAU * np.cumsum(f_inst) / RATE
        return np.sin(phase) * np.exp(-t / 0.085) * (1.0 - np.exp(-t / 0.003)) * velocity * 0.42
    # "rim" / glass tick
    n = round(0.095 * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    sig = np.sin(TAU * 1120.0 * t) * np.exp(-t / 0.015) + 0.4 * np.sin(TAU * 2340.0 * t) * np.exp(-t / 0.009)
    return sig * (1.0 - np.exp(-t / 0.0015)) * velocity * 0.22


# ---------------------------------------------------------------------------
# 1. Adaptive Stereo BGM Suite (Lobby, LabCalm, LabTension)
# ---------------------------------------------------------------------------

def synthesize_bgm(stats: dict) -> None:
    print("[1/4] Synthesizing Adaptive Stereo BGM suite...")
    reverb_hall = make_room_ir(seconds=2.1, decay_s=0.95, predelay_ms=18.0, bright_hz=4400.0, seed=101, stereo=True)
    reverb_lab = make_room_ir(seconds=1.7, decay_s=0.72, predelay_ms=14.0, bright_hz=3800.0, seed=202, stereo=True)

    # ---- BGM_Lobby: 72 BPM, 8 bars (exact 26.666667 s = 1,176,000 samples) ----
    # Warm sunlit Alpine laboratory: D Lydian / D Major9
    bpm = 72.0
    beat_s = 60.0 / bpm
    bar_s = 4.0 * beat_s
    total_n = round(8.0 * bar_s * RATE)  # exact 1,176,000
    lobby_dry = np.zeros((2, total_n), dtype=np.float64)
    lobby_wet_send = np.zeros((2, total_n), dtype=np.float64)

    # 8-bar progression: Dmaj9 | Gmaj9#11 | Bm9 | A6add9 | Dmaj9 | Em9 | Gmaj9 | Asus4 -> A9
    chords_lobby = [
        ("D2", ["D3", "A3", "E4", "F#4"], ["A4", "F#4", "E4", "D5"]),
        ("G1", ["G2", "D3", "A3", "B3", "F#4"], ["B4", "A4", "F#4", "G4"]),
        ("B1", ["B2", "F#3", "A3", "C#4", "D4"], ["D5", "C#5", "A4", "F#4"]),
        ("A1", ["A2", "E3", "F#3", "B3", "C#4"], ["E5", "C#5", "B4", "A4"]),
        ("D2", ["D3", "A3", "C#4", "E4", "F#4"], ["F#5", "E5", "D5", "A4"]),
        ("E2", ["E3", "B3", "D4", "F#4", "G4"], ["G5", "F#5", "D5", "B4"]),
        ("G1", ["G2", "D3", "F#3", "A3", "B3"], ["A4", "B4", "D5", "F#5"]),
        ("A1", ["A2", "E3", "G3", "B3", "D4"], ["E5", "D5", "C#5", "A4"]),
    ]

    for bar, (bass_n, pad_ns, arp_ns) in enumerate(chords_lobby):
        bar_start = round(bar * bar_s * RATE)
        # Lush warm Alpine pad
        pl, pr = voice_warm_pad([note_hz(x) for x in pad_ns], bar_s * 0.96, attack_s=0.75, release_s=1.35, gain=0.145)
        add_stereo_wrapped(lobby_dry, bar_start, pl, pr, gain=0.72)
        add_stereo_wrapped(lobby_wet_send, bar_start, pl, pr, gain=0.62)

        # Warm sub-bass root on beat 1 and gentle 5th pickup on beat 3.5
        b_voice = voice_sub_bass(note_hz(bass_n), bar_s * 0.85, punch=0.18, gain=0.27)
        add_stereo_wrapped(lobby_dry, bar_start, b_voice, pan=0.0, gain=1.0)

        # Felt upright piano broken voicing across the bar
        piano_times = [0.0, 0.5, 1.5, 2.5, 3.25]
        for idx, b_off in enumerate(piano_times):
            note_name = pad_ns[idx % len(pad_ns)]
            vel = 0.78 if idx == 0 else (0.58 + 0.08 * (idx % 2))
            pv = voice_felt_piano(note_hz(note_name), beat_s * 1.9, velocity=vel)
            pan = -0.35 + 0.18 * idx
            t_idx = round((bar * 4.0 + b_off) * beat_s * RATE)
            add_stereo_wrapped(lobby_dry, t_idx, pv, pan=pan, gain=0.78)
            add_stereo_wrapped(lobby_wet_send, t_idx, pv, pan=pan, gain=0.55)

        # Crystalline glass harmonica melody (sparse, leaving breathing space)
        melody_slots = [(0.0, arp_ns[0], 0.62), (1.5, arp_ns[1], 0.48), (2.75, arp_ns[2], 0.54)]
        if bar % 2 == 1:
            melody_slots.append((3.5, arp_ns[3], 0.44))
        for b_off, m_note, vel in melody_slots:
            gv = voice_glass_bell(note_hz(m_note), beat_s * 1.6, velocity=vel)
            pan = 0.32 if (bar % 2 == 0) else -0.28
            t_idx = round((bar * 4.0 + b_off) * beat_s * RATE)
            add_stereo_wrapped(lobby_dry, t_idx, gv, pan=pan, gain=0.52)
            add_stereo_wrapped(lobby_wet_send, t_idx, gv, pan=pan, gain=0.78)

    lobby_delay = stereo_pingpong_delay(lobby_wet_send, round(beat_s * 0.75 * RATE), feedback=0.34)
    lobby_rev = convolve_circular(lobby_wet_send + 0.55 * lobby_delay, reverb_hall)
    lobby_mix = lobby_dry + 0.34 * lobby_delay + 0.58 * lobby_rev
    lobby_mix = fft_band(lobby_mix, 28.0, 14500.0, order=1.5)
    lobby_mix = fft_peak_eq(lobby_mix, 280.0, 1.1, -1.8)   # Clear mud for crisp speech/UI
    lobby_mix = fft_peak_eq(lobby_mix, 4200.0, 0.9, +1.2)  # Gentle air sheen
    render_wav("BGM_Lobby", lobby_mix, target_peak=0.68, loop=True, stats=stats)

    # ---- BGM_LabCalm & BGM_LabTension: 84 BPM, 8 bars (exact 22.857143 s = 1,008,000 samples) ----
    # Both share identical BPM, bar count, and sample length for sample-aligned vertical layering!
    bpm_lab = 84.0
    beat_l = 60.0 / bpm_lab
    bar_l = 4.0 * beat_l
    lab_n = round(8.0 * bar_l * RATE)  # exact 1,008,000

    # --- BGM_LabCalm (Scientific Minimalism in D Major / D Dorian neutral) ---
    rng_calm = np.random.default_rng(303)
    calm_dry = np.zeros((2, lab_n), dtype=np.float64)
    calm_wet = np.zeros((2, lab_n), dtype=np.float64)

    # Neutral D5/Dmaj7/Aadd9/Gmaj9 palette so Calm + Tension blend gracefully mid-crossfade.
    chords_calm = [
        ("D2", ["D3", "A3", "E4", "F#4"], ["D4", "A4", "E5", "A4", "F#4", "A4", "D5", "E5"]),
        ("D2", ["D3", "A3", "E4", "G4"],  ["D4", "A4", "G4", "A4", "E4", "A4", "D5", "A4"]),
        ("G1", ["G2", "D3", "A3", "B3"],  ["G4", "D4", "A4", "B4", "A4", "D4", "F#4", "A4"]),
        ("A1", ["A2", "E3", "A3", "E4"],  ["A4", "E4", "B4", "A4", "E4", "D5", "C#5", "A4"]),
        ("B1", ["B2", "F#3", "A3", "E4"], ["B4", "F#4", "A4", "D5", "A4", "F#4", "E4", "A4"]),
        ("G1", ["G2", "D3", "A3", "D4"],  ["G4", "D4", "A4", "D5", "B4", "A4", "F#4", "D4"]),
        ("E2", ["E3", "B3", "E4", "A4"],  ["E4", "B4", "G4", "B4", "F#4", "A4", "E5", "B4"]),
        ("A1", ["A2", "E3", "A3", "D4"],  ["A4", "E4", "D5", "E5", "C#5", "A4", "E4", "A4"]),
    ]

    for bar, (bass_n, pad_ns, arp_8ths) in enumerate(chords_calm):
        bar_start = round(bar * bar_l * RATE)
        # Breathing soft ambient pad
        pl, pr = voice_warm_pad([note_hz(x) for x in pad_ns], bar_l * 0.94, attack_s=0.65, release_s=1.1, bright=0.22, gain=0.115)
        add_stereo_wrapped(calm_dry, bar_start, pl, pr, gain=0.68)
        add_stereo_wrapped(calm_wet, bar_start, pl, pr, gain=0.55)

        # Gentle grounded bass pulse on beats 1 and 3
        for b_off, vel in ((0.0, 0.25), (2.0, 0.17)):
            bv = voice_sub_bass(note_hz(bass_n), beat_l * 1.75, punch=0.15, gain=vel)
            add_stereo_wrapped(calm_dry, round((bar * 4.0 + b_off) * beat_l * RATE), bv, pan=0.0, gain=1.0)

        # Delicate marimba eighth-note arpeggio with intentional rests (~35% silence)
        rest_mask = [1, 1, 0, 1, 1, 0, 1, 1] if (bar % 2 == 0) else [1, 0, 1, 1, 0, 1, 1, 0]
        for step, (active, note_name) in enumerate(zip(rest_mask, arp_8ths)):
            if not active:
                continue
            vel = 0.56 if step in (0, 4) else 0.38
            mv = voice_marimba(note_hz(note_name), beat_l * 0.45, velocity=vel)
            pan = -0.32 if (step % 2 == 0) else 0.32
            t_idx = round((bar * 4.0 + step * 0.5) * beat_l * RATE)
            add_stereo_wrapped(calm_dry, t_idx, mv, pan=pan, gain=0.72)
            add_stereo_wrapped(calm_wet, t_idx, mv, pan=pan, gain=0.45)

        # Sparse high glass sparkle on downbeats of bars 0, 2, 4, 6
        if bar % 2 == 0:
            spark = voice_glass_bell(note_hz(arp_8ths[2]), beat_l * 1.8, velocity=0.42)
            t_idx = round((bar * 4.0 + 1.0) * beat_l * RATE)
            add_stereo_wrapped(calm_dry, t_idx, spark, pan=0.25 if bar % 4 == 0 else -0.25, gain=0.42)
            add_stereo_wrapped(calm_wet, t_idx, spark, pan=0.25 if bar % 4 == 0 else -0.25, gain=0.68)

        # Soft brushed micro-rhythm for laboratory precision feel
        for step in range(8):
            if step in (1, 3, 5, 7):
                br = voice_soft_perc("brush", rng_calm, velocity=0.35 if step in (3, 7) else 0.22)
                t_idx = round((bar * 4.0 + step * 0.5) * beat_l * RATE)
                add_stereo_wrapped(calm_dry, t_idx, br, pan=0.18 if step % 4 == 1 else -0.18, gain=0.48)

    calm_delay = stereo_pingpong_delay(calm_wet, round(beat_l * 0.75 * RATE), feedback=0.30)
    calm_rev = convolve_circular(calm_wet + 0.45 * calm_delay, reverb_lab)
    calm_mix = calm_dry + 0.28 * calm_delay + 0.48 * calm_rev
    calm_mix = fft_band(calm_mix, 30.0, 12500.0, order=1.5)
    calm_mix = fft_peak_eq(calm_mix, 320.0, 1.0, -2.0)
    render_wav("BGM_LabCalm", calm_mix, target_peak=0.62, loop=True, stats=stats)

    # --- BGM_LabTension (Reactive Hazard Stem, 84 BPM, 8 bars, D Minor / Phrygian) ---
    rng_tens = np.random.default_rng(404)
    tens_dry = np.zeros((2, lab_n), dtype=np.float64)
    tens_wet = np.zeros((2, lab_n), dtype=np.float64)

    # Tension stays centered on D5 / Dm / Eb / C / A so it layers dramatically over Calm.
    tension_bars = [
        ("D2", ["D3", "A3", "D4", "F4"],  ["D2", "D2", "A2", "D2", "F2", "D2", "A2", "D2"]),
        ("D2", ["D3", "A3", "E4", "F4"],  ["D2", "D2", "A2", "D2", "E2", "D2", "A2", "C2"]),
        ("Bb1",["Bb2", "F3", "A3", "D4"], ["Bb1","Bb1","F2", "Bb1","D2", "Bb1","F2", "A1"]),
        ("A1", ["A2", "E3", "Bb3", "D4"], ["A1", "A1", "E2", "A1", "Bb1","A1", "E2", "G1"]),
        ("D2", ["D3", "A3", "Eb4", "F4"], ["D2", "D2", "A2", "D2", "Eb2","D2", "A2", "D2"]),
        ("C2", ["C3", "G3", "D4", "F4"],  ["C2", "C2", "G2", "C2", "D2", "C2", "G2", "Bb1"]),
        ("Bb1",["Bb2", "F3", "C4", "D4"], ["Bb1","Bb1","F2", "Bb1","C2", "Bb1","F2", "A1"]),
        ("A1", ["A2", "E3", "A3", "C#4"], ["A1", "A1", "E2", "G2", "A1", "E2", "A1", "C#2"]),
    ]

    for bar, (_root, drone_ns, ostinato) in enumerate(tension_bars):
        bar_start = round(bar * bar_l * RATE)
        # Tense high-pressure dark harmonic drone
        pl, pr = voice_warm_pad([note_hz(x) for x in drone_ns], bar_l * 0.96, attack_s=0.45, release_s=0.85,
                                detune=0.0048, bright=0.48, gain=0.14)
        add_stereo_wrapped(tens_dry, bar_start, pl, pr, gain=0.65)
        add_stereo_wrapped(tens_wet, bar_start, pl, pr, gain=0.58)

        # Driving 8th-note muted bass ostinato
        for step, n_name in enumerate(ostinato):
            acc = 1.0 if step in (0, 3, 6) else 0.62
            pv = voice_tension_pulse(note_hz(n_name), beat_l * 0.42, accent=acc)
            t_idx = round((bar * 4.0 + step * 0.5) * beat_l * RATE)
            add_stereo_wrapped(tens_dry, t_idx, pv, pan=-0.12 if step % 2 == 0 else 0.12, gain=0.85)

        # Heartbeat low kick on beats 1 and 2.5 + crisp lab-glass tick on offbeats
        for b_off, vel in ((0.0, 0.85), (1.5, 0.55), (2.0, 0.72), (3.5, 0.48)):
            kv = voice_soft_perc("pulse_kick", rng_tens, velocity=vel)
            add_stereo_wrapped(tens_dry, round((bar * 4.0 + b_off) * beat_l * RATE), kv, pan=0.0, gain=0.78)
        for step in (2, 5, 7):
            rv = voice_soft_perc("rim", rng_tens, velocity=0.45 if step == 5 else 0.32)
            t_idx = round((bar * 4.0 + step * 0.5) * beat_l * RATE)
            add_stereo_wrapped(tens_dry, t_idx, rv, pan=0.35 if step == 5 else -0.30, gain=0.55)
            add_stereo_wrapped(tens_wet, t_idx, rv, pan=0.35 if step == 5 else -0.30, gain=0.50)

        # Eerie high crystalline warning shimmer on alternating bars
        if bar in (1, 3, 5, 7):
            hi = voice_glass_bell(note_hz("A5" if bar != 3 else "Bb5"), beat_l * 1.4, velocity=0.48)
            t_idx = round((bar * 4.0 + 2.5) * beat_l * RATE)
            add_stereo_wrapped(tens_wet, t_idx, hi, pan=-0.42 if bar % 4 == 1 else 0.42, gain=0.75)

    tens_delay = stereo_pingpong_delay(tens_wet, round(beat_l * 0.5 * RATE), feedback=0.38)
    tens_rev = convolve_circular(tens_wet + 0.5 * tens_delay, reverb_lab)
    tens_mix = tens_dry + 0.25 * tens_delay + 0.45 * tens_rev
    tens_mix = fft_band(tens_mix, 32.0, 11800.0, order=1.5)
    # Scoop 700-1100 Hz slightly so SFX_HazardAlarm (690/920 Hz) always cuts through cleanly!
    tens_mix = fft_peak_eq(tens_mix, 820.0, 1.4, -3.5)
    render_wav("BGM_LabTension", tens_mix, target_peak=0.66, loop=True, stats=stats)


# ---------------------------------------------------------------------------
# 2. Stereo Cleanroom / Alpine Laboratory Ambience
# ---------------------------------------------------------------------------

def synthesize_ambience(stats: dict) -> None:
    print("[2/4] Synthesizing Stereo Alpine Lab Ambience...")
    rng = np.random.default_rng(505)
    seconds = 8.0
    size = round(seconds * RATE)
    ov = round(0.35 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE

    # Stereo decorrelated HVAC airflow + fume-hood ventilation air + warm low room tone
    left_air = make_loop_noise(size, ov, 36.0, 320.0, rng, order=1.8)
    right_air = make_loop_noise(size, ov, 36.0, 320.0, rng, order=1.8)
    mid_air = make_loop_noise(size, ov, 180.0, 1150.0, rng, order=1.4)
    high_vent_l = make_loop_noise(size, ov, 900.0, 3600.0, rng, order=1.3)
    high_vent_r = make_loop_noise(size, ov, 900.0, 3600.0, rng, order=1.3)

    # Very subtle organic air-draft swell (exact integer cycle over 8 seconds)
    swell_l = 1.0 + 0.06 * np.sin(TAU * 1.0 * t / seconds) + 0.03 * np.sin(TAU * 2.0 * t / seconds + 0.7)
    swell_r = 1.0 + 0.06 * np.sin(TAU * 1.0 * t / seconds + 1.2) + 0.03 * np.sin(TAU * 3.0 * t / seconds)

    # Gentle laboratory chiller/transformer mains warmth (50 Hz + soft 100 Hz, very restrained)
    mains = (
        0.022 * np.sin(TAU * 50.0 * t)
        + 0.014 * np.sin(TAU * 100.0 * t + 0.4)
        + 0.005 * np.sin(TAU * 150.0 * t + 1.1)
    )

    L = (0.72 * left_air + 0.24 * mid_air + 0.065 * high_vent_l) * swell_l + mains
    R = (0.72 * right_air + 0.24 * mid_air + 0.065 * high_vent_r) * swell_r + mains
    stereo = np.vstack([L, R])
    render_wav("AMB_LabHum", stereo, target_peak=0.22, loop=True, stats=stats)


# ---------------------------------------------------------------------------
# 3. Physical Laboratory Sound Effects (12 Mono 3D-Spatializable SFX)
# ---------------------------------------------------------------------------

def add_bubble_pop(buf: np.ndarray, start: int, freq_start: float,
                   pitch_rise: float, decay_s: float, amp: float,
                   wrap: bool = False) -> None:
    """Minnaert resonant bubble chirp (frequency rises as bubble pinches/bursts)."""
    length = min(round(7.5 * decay_s * RATE), len(buf))
    if length <= 4:
        return
    t = np.arange(length, dtype=np.float64) / RATE
    f_t = freq_start * (1.0 + pitch_rise * (1.0 - np.exp(-t / (decay_s * 0.75))))
    phase = TAU * np.cumsum(f_t) / RATE
    env = (1.0 - np.exp(-t / 0.0012)) * np.exp(-t / decay_s)
    pop = amp * env * (np.sin(phase) + 0.14 * np.sin(2.0 * phase))
    if wrap:
        idx = (start + np.arange(length)) % len(buf)
        np.add.at(buf, idx, pop)
    else:
        end = min(len(buf), start + length)
        buf[start:end] += pop[: end - start]


def synthesize_sfx(stats: dict) -> None:
    print("[3/4] Synthesizing 12 Physical Laboratory SFX...")
    rng = np.random.default_rng(7130)
    lab_ir_mono = make_room_ir(seconds=0.42, decay_s=0.18, predelay_ms=6.0, bright_hz=5200.0, seed=777, stereo=False)

    # 1. SFX_PourLiquid (4.0 s seamless loop): resonant glassware pour + stream + glugs
    size = round(4.0 * RATE)
    ov = round(0.22 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    stream = make_loop_noise(size, ov, 520.0, 4600.0, rng, order=1.6)
    splash = make_loop_noise(size, ov, 2200.0, 8800.0, rng, order=1.4)
    cavity = make_loop_noise(size, ov, 310.0, 920.0, rng, order=2.2)
    mod = 0.78 + 0.13 * np.sin(TAU * 2.5 * t) + 0.09 * np.sin(TAU * 6.0 * t + 0.8)
    pour = 0.56 * stream * mod + 0.24 * splash * (0.85 + 0.15 * np.sin(TAU * 4.0 * t)) + 0.34 * cavity
    # Add realistic fluid glugs & splashing bubbles inside glass vessel
    for _ in range(320):
        start = int(rng.integers(0, size))
        f0 = float(rng.uniform(420.0, 1480.0))
        add_bubble_pop(pour, start, f0, pitch_rise=0.42, decay_s=float(rng.uniform(0.007, 0.017)),
                       amp=float(rng.uniform(0.08, 0.24)), wrap=True)
    for _ in range(42):
        # Deeper vessel resonance glugs
        start = int(rng.integers(0, size))
        f0 = float(rng.uniform(240.0, 460.0))
        add_bubble_pop(pour, start, f0, pitch_rise=0.25, decay_s=float(rng.uniform(0.018, 0.032)),
                       amp=float(rng.uniform(0.14, 0.28)), wrap=True)
    render_wav("SFX_PourLiquid", pour, target_peak=0.72, loop=True, stats=stats)

    # 2. SFX_FizzBubbles (3.5 s seamless loop): sparkling chemical effervescence
    size = round(3.5 * RATE)
    ov = round(0.18 * RATE)
    fizz = 0.22 * make_loop_noise(size, ov, 2800.0, 11500.0, rng, order=1.5)
    fizz += 0.10 * make_loop_noise(size, ov, 900.0, 2600.0, rng, order=1.6)
    for _ in range(950):
        start = int(rng.integers(0, size))
        f0 = float(rng.uniform(1350.0, 6200.0))
        add_bubble_pop(fizz, start, f0, pitch_rise=0.28, decay_s=float(rng.uniform(0.0018, 0.0052)),
                       amp=float(rng.uniform(0.08, 0.34)), wrap=True)
    render_wav("SFX_FizzBubbles", fizz, target_peak=0.68, loop=True, stats=stats)

    # 3. SFX_Boiling (4.0 s seamless loop): rolling thermal boil + steam hiss
    size = round(4.0 * RATE)
    ov = round(0.22 * RATE)
    boil = 0.52 * make_loop_noise(size, ov, 55.0, 420.0, rng, order=1.8)
    boil += 0.14 * make_loop_noise(size, ov, 1800.0, 6400.0, rng, order=1.4)  # gentle steam
    for _ in range(195):
        start = int(rng.integers(0, size))
        f0 = float(rng.uniform(82.0, 340.0))
        add_bubble_pop(boil, start, f0, pitch_rise=0.35, decay_s=float(rng.uniform(0.020, 0.048)),
                       amp=float(rng.uniform(0.12, 0.36)), wrap=True)
    render_wav("SFX_Boiling", boil, target_peak=0.70, loop=True, stats=stats)

    # 4. SFX_BunsenFlame (3.5 s seamless loop): roaring blue gas burner jet
    size = round(3.5 * RATE)
    ov = round(0.18 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    roar = make_loop_noise(size, ov, 78.0, 640.0, rng, order=1.7)
    jet = make_loop_noise(size, ov, 1900.0, 8600.0, rng, order=1.4)
    flutter = 1.0 + 0.09 * np.sin(TAU * 4.0 * t) + 0.06 * np.sin(TAU * 9.0 * t + 1.1)
    flame = (0.76 * roar + 0.24 * jet) * flutter
    flame = fft_peak_eq(flame, 220.0, 1.3, +3.0)
    render_wav("SFX_BunsenFlame", flame, target_peak=0.58, loop=True, stats=stats)

    # 5. SFX_HazardAlarm (2.0 s seamless loop): authoritative modern lab safety klaxon
    # Must sit clearly above all ducked channels in phase5_audit.py!
    size = round(2.0 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    alarm = np.zeros(size, dtype=np.float64)
    # 4 urgent pulses per 2 seconds: high-low-high-low (920 Hz / 690 Hz) with crisp FM bite
    pulse_dur = 0.5
    for idx in range(4):
        s0 = round(idx * pulse_dur * RATE)
        s1 = round((idx + 1) * pulse_dur * RATE)
        u = np.arange(s1 - s0, dtype=np.float64) / RATE
        f = 920.0 if (idx % 2 == 0) else 690.0
        env = (1.0 - np.exp(-u / 0.009)) * np.exp(-2.1 * u) * np.clip((0.41 - u) / 0.035, 0.0, 1.0)
        tone = (
            1.00 * np.sin(TAU * f * u)
            + 0.34 * np.sin(TAU * 2.0 * f * u)
            + 0.16 * np.sin(TAU * 3.0 * f * u)
            + 0.06 * np.sin(TAU * 4.0 * f * u)
        )
        alarm[s0:s1] = env * tone
    alarm = 0.88 * alarm + 0.16 * convolve_circular(alarm, lab_ir_mono)
    render_wav("SFX_HazardAlarm", alarm, target_peak=0.74, loop=True, stats=stats)

    # 6. SFX_DropDrip (0.38 s): physical Minnaert water drop into liquid
    size = round(0.38 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    drip = np.zeros(size, dtype=np.float64)
    # Initial tiny impact tick + classic rising Minnaert bubble chirp + subtle secondary droplet
    impact = fft_band(rng.standard_normal(size), 1400.0, 5400.0) * np.exp(-t / 0.006) * 0.22
    drip += impact
    add_bubble_pop(drip, round(0.005 * RATE), 680.0, pitch_rise=1.15, decay_s=0.026, amp=0.95)
    add_bubble_pop(drip, round(0.011 * RATE), 1820.0, pitch_rise=0.45, decay_s=0.011, amp=0.28)
    drip = 0.88 * drip + 0.18 * convolve_linear(drip, lab_ir_mono)
    render_wav("SFX_DropDrip", drip, target_peak=0.76, loop=False, stats=stats)

    # 7. SFX_GlassClink (0.55 s): authentic borosilicate Pyrex glassware resonance
    size = round(0.55 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    # 8 measured radial & flexural borosilicate modes
    modes = [
        (1785.0, 1.00, 9.5),  (1802.0, 0.42, 11.2),  # slight glass asymmetry beating
        (3320.0, 0.50, 15.0), (3348.0, 0.21, 18.0),
        (4890.0, 0.34, 24.0), (6420.0, 0.19, 36.0),
        (8150.0, 0.11, 52.0), (10400.0, 0.06, 75.0),
    ]
    clink = np.zeros(size, dtype=np.float64)
    for f, a, d in modes:
        clink += a * np.exp(-d * t) * np.sin(TAU * f * t)
    # Crisp hard glass-on-glass contact impulse
    strike = fft_band(rng.standard_normal(size), 2400.0, 12000.0) * np.exp(-t / 0.0022) * 0.55
    clink = (clink * (1.0 - np.exp(-t / 0.0006)) + strike)
    clink = 0.86 * clink + 0.20 * convolve_linear(clink, lab_ir_mono)
    render_wav("SFX_GlassClink", clink, target_peak=0.78, loop=False, stats=stats)

    # 8. SFX_GlassBreak (1.15 s): 3-stage borosilicate shatter + cascading shards
    size = round(1.15 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    shatter = np.zeros(size, dtype=np.float64)
    # Stage 1: Brittle snap & stress release
    shatter += 0.95 * fft_band(rng.standard_normal(size), 950.0, 12800.0) * np.exp(-t / 0.018)
    shatter += 0.42 * fft_band(rng.standard_normal(size), 180.0, 720.0) * np.exp(-t / 0.032)
    # Stage 2 & 3: 48 cascading glass fragments bouncing and settling
    for p in range(48):
        delay = 0.0 if p == 0 else float(rng.triangular(0.008, 0.085, 0.82))
        s0 = round(delay * RATE)
        f = float(rng.uniform(1150.0, 6800.0))
        dec = float(rng.uniform(0.014, 0.072))
        g = (0.34 if p < 4 else float(rng.uniform(0.035, 0.14))) * math.exp(-delay * 2.8)
        m = min(size - s0, round(6.0 * dec * RATE))
        if m > 4:
            u = np.arange(m, dtype=np.float64) / RATE
            frag = g * (1.0 - np.exp(-u / 0.0003)) * np.exp(-u / dec) * (
                np.sin(TAU * f * u) + 0.35 * np.sin(TAU * f * 2.18 * u) + 0.14 * np.sin(TAU * f * 3.41 * u)
            )
            shatter[s0 : s0 + m] += frag
    shatter = 0.84 * shatter + 0.24 * convolve_linear(shatter, lab_ir_mono)
    render_wav("SFX_GlassBreak", shatter, target_peak=0.80, loop=False, stats=stats)

    # 9. SFX_CapUnscrew (0.48 s): threaded GL45 cap turns + subtle vacuum release pop
    size = round(0.48 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    grit = fft_band(rng.standard_normal(size), 850.0, 6200.0, order=1.6)
    plastic = fft_band(rng.standard_normal(size), 320.0, 1400.0, order=1.6)
    # 5 distinct screw-thread friction pulses over 0.34 s
    ribs = np.maximum(0.0, np.sin(TAU * (13.5 * t + 8.0 * t * t))) ** 1.4
    turn_env = np.clip(t / 0.02, 0.0, 1.0) * np.clip((0.35 - t) / 0.06, 0.0, 1.0)
    unscrew = (0.62 * grit + 0.32 * plastic) * (0.28 + 0.72 * ribs) * turn_env
    # Gentle seal-release pop at 0.35 s
    add_bubble_pop(unscrew, round(0.355 * RATE), 380.0, pitch_rise=0.65, decay_s=0.019, amp=0.58)
    unscrew = 0.90 * unscrew + 0.14 * convolve_linear(unscrew, lab_ir_mono)
    render_wav("SFX_CapUnscrew", unscrew, target_peak=0.73, loop=False, stats=stats)

    # 10. SFX_PhBeep (0.28 s): refined two-tone digital laboratory meter confirmation
    size = round(0.28 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    beep = np.zeros(size, dtype=np.float64)
    # Crisp scientific two-step readout: E6 (1318.5 Hz) -> A6 (1760 Hz)
    for start_s, dur_s, freq, gain in ((0.0, 0.075, 1318.5, 0.78), (0.088, 0.115, 1760.0, 1.0)):
        s0 = round(start_s * RATE)
        m = round(dur_s * RATE)
        u = np.arange(m, dtype=np.float64) / RATE
        env = np.minimum(1.0, u / 0.004) * np.minimum(1.0, (dur_s - u) / 0.014)
        beep[s0 : s0 + m] += gain * env * (np.sin(TAU * freq * u) + 0.10 * np.sin(TAU * 2.0 * freq * u))
    beep = 0.92 * beep + 0.10 * convolve_linear(beep, lab_ir_mono)
    render_wav("SFX_PhBeep", beep, target_peak=0.48, loop=False, stats=stats)

    # 11. SFX_Blast (1.85 s): multi-layered chemical reaction detonation + room reflections
    size = round(1.85 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    crack = fft_band(rng.standard_normal(size), 750.0, 11500.0, order=1.4)
    punch = fft_band(rng.standard_normal(size), 34.0, 260.0, order=1.6)
    rumble = fft_band(rng.standard_normal(size), 28.0, 145.0, order=1.8)
    # Instant shockwave crack + pitched sub drop + sustained pressure rumble
    sub_f = 34.0 + 74.0 * np.exp(-t / 0.042)
    sub_phase = TAU * np.cumsum(sub_f) / RATE
    blast = (
        1.75 * crack * np.exp(-t / 0.022)
        + 2.80 * punch * np.exp(-t / 0.15)
        + 1.65 * rumble * np.exp(-t / 0.48)
        + 0.92 * np.sin(sub_phase) * np.exp(-t / 0.16)
    )
    # Subtle glass bench rattle after blast wave
    for k in range(14):
        s0 = round(float(rng.uniform(0.08, 0.72)) * RATE)
        f = float(rng.uniform(1600.0, 4400.0))
        m = min(size - s0, round(0.08 * RATE))
        u = np.arange(m, dtype=np.float64) / RATE
        blast[s0 : s0 + m] += 0.08 * math.exp(-k * 0.18) * np.exp(-u / 0.018) * np.sin(TAU * f * u)
    blast = 0.76 * blast + 0.34 * convolve_linear(blast, lab_ir_mono)
    render_wav("SFX_Blast", blast, target_peak=0.82, loop=False, stats=stats)

    # 12. SFX_Drawer (0.48 s): precision ball-bearing cabinet rail glide + soft wood stop
    size = round(0.48 * RATE)
    t = np.arange(size, dtype=np.float64) / RATE
    rail = fft_band(rng.standard_normal(size), 220.0, 2100.0, order=1.5)
    bearings = fft_band(rng.standard_normal(size), 2400.0, 6200.0, order=1.5)
    glide = np.sin(np.minimum(1.0, t / 0.34) * math.pi) ** 0.85
    drawer = (0.48 * rail + 0.14 * bearings) * glide
    # Soft damped cabinet end-stop thud at 0.355 s
    s0 = round(0.355 * RATE)
    u = np.arange(size - s0, dtype=np.float64) / RATE
    thud = (0.58 * np.sin(TAU * 135.0 * u) + 0.24 * np.sin(TAU * 285.0 * u)) * np.exp(-u / 0.018)
    drawer[s0:] += thud
    render_wav("SFX_Drawer", drawer, target_peak=0.40, loop=False, stats=stats)


# ---------------------------------------------------------------------------
# 4. Crystalline-Tactile UI Sound Suite (7 Mono WAVs <= 0.48 s, D Major)
# ---------------------------------------------------------------------------

def synthesize_ui(stats: dict) -> None:
    print("[4/4] Synthesizing 7 Tactile Crystalline UI SFX...")
    rng = np.random.default_rng(3910)

    def tone_burst(n: int, start_s: float, freq: float, decay_s: float,
                   amp: float, pitch_glide: float = 0.0, overtones: tuple = ((2.0, 0.22),)) -> np.ndarray:
        out = np.zeros(n, dtype=np.float64)
        s0 = round(start_s * RATE)
        if s0 >= n:
            return out
        m = n - s0
        u = np.arange(m, dtype=np.float64) / RATE
        f_t = freq * (1.0 + pitch_glide * (1.0 - np.exp(-u / max(decay_s, 0.01))))
        ph = TAU * np.cumsum(f_t) / RATE
        sig = np.sin(ph)
        for mult, ratio in overtones:
            sig += ratio * np.sin(mult * ph) * np.exp(-u / (decay_s * 0.55))
        env = (1.0 - np.exp(-u / 0.0018)) * np.exp(-u / decay_s)
        out[s0:] = amp * env * sig
        return out

    # UI_Click (65 ms): matte glass-ceramic micro-tap
    n = round(0.065 * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    air = fft_band(rng.standard_normal(n), 900.0, 6800.0) * np.exp(-t / 0.004) * 0.42
    click = air + tone_burst(n, 0.0, 1174.7, 0.011, 0.85, pitch_glide=-0.12, overtones=((2.32, 0.24),))
    render_wav("UI_Click", click, target_peak=0.30, loop=False, ui_zero_edges=True, stats=stats)

    # UI_Back (110 ms): gentle downward warm release
    n = round(0.110 * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    air = fft_band(rng.standard_normal(n), 450.0, 3400.0) * np.exp(-t / 0.007) * 0.26
    back = air + tone_burst(n, 0.0, 587.3, 0.022, 0.82, pitch_glide=-0.28, overtones=((2.0, 0.16),))
    render_wav("UI_Back", back, target_peak=0.29, loop=False, ui_zero_edges=True, stats=stats)

    # UI_Toggle (95 ms): precision dual-stage tactile switch
    n = round(0.095 * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    air = fft_band(rng.standard_normal(n), 1100.0, 7200.0) * np.exp(-t / 0.004) * 0.30
    toggle = (
        air
        + tone_burst(n, 0.0, 740.0, 0.012, 0.68, pitch_glide=0.10, overtones=((2.2, 0.18),))
        + tone_burst(n, 0.026, 1174.7, 0.016, 0.85, pitch_glide=0.05, overtones=((2.0, 0.20),))
    )
    render_wav("UI_Toggle", toggle, target_peak=0.30, loop=False, ui_zero_edges=True, stats=stats)

    # UI_Purchase (280 ms): refined crystalline register chime (D5 -> A5)
    n = round(0.280 * RATE)
    purchase = (
        tone_burst(n, 0.0, note_hz("D5"), 0.055, 0.72, overtones=((2.0, 0.20), (3.0, 0.08)))
        + tone_burst(n, 0.068, note_hz("A5"), 0.085, 0.92, overtones=((2.0, 0.24), (2.756, 0.10)))
    )
    render_wav("UI_Purchase", purchase, target_peak=0.33, loop=False, ui_zero_edges=True, stats=stats)

    # UI_Error (175 ms): muted low glass double-thud (clear, non-harsh)
    n = round(0.175 * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    err = (
        tone_burst(n, 0.0, 261.6, 0.028, 0.85, pitch_glide=-0.12, overtones=((1.5, 0.26),))
        + tone_burst(n, 0.062, 220.0, 0.036, 0.78, pitch_glide=-0.14, overtones=((1.5, 0.22),))
        + fft_band(rng.standard_normal(n), 320.0, 1800.0) * np.exp(-t / 0.010) * 0.20
    )
    render_wav("UI_Error", err, target_peak=0.31, loop=False, ui_zero_edges=True, stats=stats)

    # UI_Discovery (340 ms): bright D Major harmonic bloom (D5 -> F#5 -> A5)
    n = round(0.340 * RATE)
    disc = (
        tone_burst(n, 0.0, note_hz("D5"), 0.080, 0.68, overtones=((2.0, 0.18), (2.756, 0.08)))
        + tone_burst(n, 0.055, note_hz("F#5"), 0.088, 0.78, overtones=((2.0, 0.20), (2.756, 0.09)))
        + tone_burst(n, 0.112, note_hz("A5"), 0.110, 0.92, overtones=((2.0, 0.22), (3.0, 0.08)))
    )
    render_wav("UI_Discovery", disc, target_peak=0.30, loop=False, ui_zero_edges=True, stats=stats)

    # UI_Achievement (460 ms): uplifting crystalline lab fanfare (D5 -> F#5 -> A5 -> D6)
    n = round(0.460 * RATE)
    ach = (
        tone_burst(n, 0.0, note_hz("D5"), 0.095, 0.64, overtones=((2.0, 0.20),))
        + tone_burst(n, 0.068, note_hz("F#5"), 0.105, 0.74, overtones=((2.0, 0.22),))
        + tone_burst(n, 0.136, note_hz("A5"), 0.120, 0.84, overtones=((2.0, 0.24), (2.756, 0.08)))
        + tone_burst(n, 0.205, note_hz("D6"), 0.140, 0.96, overtones=((2.0, 0.22), (2.756, 0.10)))
    )
    render_wav("UI_Achievement", ach, target_peak=0.33, loop=False, ui_zero_edges=True, stats=stats)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    stats: dict = {}
    synthesize_bgm(stats)
    synthesize_ambience(stats)
    synthesize_sfx(stats)
    synthesize_ui(stats)
    assert len(stats) == 23, f"Expected 23 WAVs, got {len(stats)}"
    manifest = OUT / "audio_mix_manifest.json"
    manifest.write_text(json.dumps(stats, indent=2) + "\n", encoding="utf-8")
    print(f"DONE: Generated {len(stats)} WAV clips (3 stereo BGM, 1 stereo AMB, 12 mono SFX, 7 mono UI).")


if __name__ == "__main__":
    main()
