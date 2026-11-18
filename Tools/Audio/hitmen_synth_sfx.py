"""Synthesized sounds the sound packs do not cover (headshot, Goobyr squeaks, zipline clamp and cable loop, the tank's
engine, tracks, turret, start-up, shut-down, reload clank and ricochet, the chandelier's rope snap and crash), written as
16-bit mono WAVs into Tools/Audio/Synth. Re-run to regenerate; Tools/Editor/hitmen_patch_0100.py (step "sounds") and
hitmen_patch_0110.py (step "zipline") and hitmen_patch_0120.py (steps "tank_sound", "chandelier") import them.

    python Tools/Audio/hitmen_synth_sfx.py
"""
import os
import wave

import numpy as np

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Synth")


def write(name, samples):
    os.makedirs(OUT, exist_ok=True)
    peak = np.max(np.abs(samples)) or 1.0
    data = np.int16(np.clip(samples / peak * 0.92, -1.0, 1.0) * 32767)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())
    print("wrote", name)


def t(seconds):
    return np.arange(int(RATE * seconds)) / RATE


def bandpass_noise(seconds, low, high, rng):
    n = len(t(seconds))
    spectrum = np.fft.rfft(rng.standard_normal(n))
    freqs = np.fft.rfftfreq(n, 1.0 / RATE)
    spectrum[(freqs < low) | (freqs > high)] = 0
    return np.fft.irfft(spectrum, n)


def headshot(rng):
    """A dry crack (bandpassed noise, 35 ms) under a bright metallic tink (inharmonic partials, 0.35 s)."""
    time = t(0.4)
    crack = np.zeros_like(time)
    burst = bandpass_noise(0.035, 900, 5000, rng) * np.exp(-t(0.035) / 0.008)
    crack[:len(burst)] = burst
    tink = np.zeros_like(time)
    for freq, amp, decay in ((2650, 1.0, 0.09), (4180, 0.55, 0.06), (6900, 0.3, 0.035), (1320, 0.35, 0.12)):
        tink += amp * np.sin(2 * np.pi * freq * time) * np.exp(-time / decay)
    thump = 0.6 * np.sin(2 * np.pi * 140 * time) * np.exp(-time / 0.03)
    return crack * 1.4 + tink * 0.8 + thump


def squeak(rng, base, rise, length):
    """A short rising chirp with vibrato (a hamster's squeak)."""
    time = t(length)
    freq = base + rise * (time / length) ** 0.6 + 120 * np.sin(2 * np.pi * 38 * time)
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    env = np.sin(np.pi * np.clip(time / length, 0, 1)) ** 0.7
    tone = np.sin(phase) + 0.25 * np.sin(2 * phase) + 0.08 * np.sin(3 * phase)
    return tone * env


def zipline_enter(rng):
    """The trolley clamping onto the cable: a metal clack (two struck partial sets) and a short cable twang."""
    time = t(0.55)
    clack = np.zeros_like(time)
    for offset, gain in ((0.0, 1.0), (0.045, 0.6)):
        start = int(offset * RATE)
        hit_time = time[: len(time) - start]
        strike = bandpass_noise(len(hit_time) / RATE, 1500, 7000, rng) * np.exp(-hit_time / 0.012)
        ring = sum(a * np.sin(2 * np.pi * f * hit_time) * np.exp(-hit_time / d)
                   for f, a, d in ((1870, 0.7, 0.05), (3120, 0.45, 0.035), (5230, 0.25, 0.02)))
        clack[start:] += gain * (strike * 1.2 + ring)
    twang_freq = 110 + 25 * np.exp(-time / 0.08)
    twang = 0.55 * np.sin(2 * np.pi * np.cumsum(twang_freq) / RATE) * np.exp(-time / 0.18)
    thump = 0.5 * np.sin(2 * np.pi * 70 * time) * np.exp(-time / 0.05)
    return clack + twang + thump


def zipline_loop(rng):
    """The steady cable sound of a ride, 2 s, seamless: a rolling pulley whir (band noise), a cable hum and a light
    rattle, every component periodic over the clip so the loop has no seam."""
    seconds = 2.0
    time = t(seconds)
    n = len(time)
    whir = bandpass_noise(seconds, 600, 3200, rng)
    hiss = bandpass_noise(seconds, 3000, 9000, rng) * 0.25
    # Periodic modulations: whole cycles over the clip (the FFT noise above is periodic too).
    roll = 1.0 + 0.25 * np.sin(2 * np.pi * 9.0 * time) + 0.1 * np.sin(2 * np.pi * 23.0 * time)
    hum = sum(a * np.sin(2 * np.pi * f * time) for f, a in ((96.0, 0.5), (192.0, 0.3), (288.0, 0.12), (1150.0, 0.08)))
    rattle = bandpass_noise(seconds, 1800, 6000, rng) * (0.5 + 0.5 * np.sin(2 * np.pi * 31.0 * time)) ** 8 * 0.6
    loop = whir * roll + hiss + hum * 0.6 + rattle
    assert len(loop) == n
    return loop


def tank_engine_loop(rng):
    """A diesel idle, 2 s, seamless: a low firing pulse (27 Hz, whole cycles over the clip), its harmonics and a
    breathy intake rumble. The tank raises its pitch and volume with speed."""
    seconds = 2.0
    time = t(seconds)
    pulse = (0.5 + 0.5 * np.sin(2 * np.pi * 27.0 * time)) ** 6
    body = sum(a * np.sin(2 * np.pi * f * time) for f, a in ((27.0, 0.9), (54.0, 0.6), (81.0, 0.35), (108.0, 0.2), (162.0, 0.1)))
    rumble = bandpass_noise(seconds, 40, 400, rng) * 0.8
    return body * (0.6 + 0.4 * pulse) + rumble * (0.7 + 0.3 * pulse)


def tank_track_loop(rng):
    """Tracks rolling, 2 s, seamless: steel links clattering over the sprockets (a click train), a grinding squeal."""
    seconds = 2.0
    time = t(seconds)
    clicks = (0.5 + 0.5 * np.sin(2 * np.pi * 14.0 * time)) ** 30
    clatter = bandpass_noise(seconds, 900, 5000, rng) * clicks * 2.0
    grind = bandpass_noise(seconds, 200, 1400, rng) * 0.5
    squeal = np.sin(2 * np.pi * 1350.0 * time + 2.0 * np.sin(2 * np.pi * 3.0 * time)) * 0.06
    return clatter + grind + squeal


def tank_turret_loop(rng):
    """The turret's traverse motor, 1 s, seamless: an electric whine with its gear hum."""
    seconds = 1.0
    time = t(seconds)
    whine = sum(a * np.sin(2 * np.pi * f * time) for f, a in ((420.0, 0.5), (840.0, 0.25), (1260.0, 0.1)))
    gears = bandpass_noise(seconds, 150, 900, rng) * (0.6 + 0.4 * np.sin(2 * np.pi * 20.0 * time))
    return whine + gears * 0.4


def tank_startup(rng):
    """The engine catching: starter cranks, a cough, then the idle swelling in (1.6 s)."""
    time = t(1.6)
    crank = bandpass_noise(1.6, 80, 600, rng) * (0.5 + 0.5 * np.sin(2 * np.pi * 9.0 * time)) ** 4
    crank *= np.clip(1.0 - (time - 0.7) * 3.0, 0.0, 1.0)
    rate = 18.0 + 9.0 * np.clip((time - 0.6) / 0.6, 0.0, 1.0)
    phase = 2 * np.pi * np.cumsum(rate) / RATE
    idle = (np.sin(phase) * 0.9 + np.sin(2 * phase) * 0.5) * np.clip((time - 0.55) * 2.5, 0.0, 1.0)
    cough = bandpass_noise(1.6, 60, 900, rng) * np.exp(-((time - 0.62) / 0.05) ** 2) * 3.0
    return crank + idle + cough


def tank_shutdown(rng):
    """The engine dying: the idle slows and fades, a last sigh of air (1.2 s)."""
    time = t(1.2)
    rate = 27.0 * np.clip(1.0 - time / 1.1, 0.15, 1.0)
    phase = 2 * np.pi * np.cumsum(rate) / RATE
    idle = (np.sin(phase) * 0.9 + np.sin(2 * phase) * 0.4) * np.clip(1.0 - time / 1.15, 0.0, 1.0)
    sigh = bandpass_noise(1.2, 300, 3000, rng) * np.exp(-((time - 1.0) / 0.12) ** 2) * 0.6
    return idle + sigh


def tank_reload(rng):
    """The breech closing: a heavy metal clank (struck partials) after a short slide (0.6 s)."""
    time = t(0.6)
    slide = bandpass_noise(0.6, 500, 3000, rng) * np.clip(1.0 - np.abs(time - 0.12) / 0.12, 0.0, 1.0) * 0.5
    hit = time >= 0.25
    struck = sum(a * np.sin(2 * np.pi * f * time) for f, a in ((180.0, 1.0), (410.0, 0.7), (733.0, 0.5), (1310.0, 0.3)))
    clank = struck * np.exp(-np.maximum(time - 0.25, 0.0) * 14.0) * hit
    thud = bandpass_noise(0.6, 40, 300, rng) * np.exp(-np.maximum(time - 0.25, 0.0) * 30.0) * hit * 1.5
    return slide + clank + thud


def ricochet(rng):
    """A bullet glancing off armour: a sharp ping that bends down in pitch (0.35 s)."""
    time = t(0.35)
    freq = 3200.0 - 1800.0 * (time / 0.35)
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    ping = np.sin(phase) * np.exp(-time * 9.0)
    tick = bandpass_noise(0.35, 2000, 9000, rng) * np.exp(-time * 60.0) * 0.8
    return ping + tick


def rope_snap(rng):
    """A rope giving way: a few fibre ticks, then a dry whip-crack and a short creak of the hook (0.45 s)."""
    time = t(0.45)
    out = np.zeros_like(time)
    for start, amp in ((0.0, 0.25), (0.025, 0.35), (0.045, 0.3)):
        tick = bandpass_noise(0.012, 1500, 7000, rng) * np.exp(-t(0.012) / 0.003) * amp
        i = int(start * RATE)
        out[i:i + len(tick)] += tick
    crack_at = int(0.07 * RATE)
    crack = bandpass_noise(0.06, 600, 6000, rng) * np.exp(-t(0.06) / 0.012)
    out[crack_at:crack_at + len(crack)] += crack * 1.3
    creak_time = time[crack_at:] - time[crack_at]
    freq = 420.0 - 160.0 * creak_time / creak_time[-1]
    creak = np.sin(2 * np.pi * np.cumsum(freq) / RATE) * np.exp(-creak_time / 0.12) * 0.25
    creak *= 1.0 + 0.6 * np.sign(np.sin(2 * np.pi * 31 * creak_time))
    out[crack_at:] += creak
    return out


def chandelier_crash(rng):
    """A chandelier hitting the floor: a heavy thump, glass shattering (many short bright tinkles) and brass rattling
    down (1.6 s)."""
    time = t(1.6)
    thump = np.sin(2 * np.pi * (70 + 40 * np.exp(-time / 0.05)) * time) * np.exp(-time / 0.09) * 1.2
    smash = bandpass_noise(1.6, 1800, 12000, rng) * np.exp(-time / 0.18) * 0.9
    glass = np.zeros_like(time)
    for _ in range(140):
        start = rng.exponential(0.22)
        if start > 1.4:
            continue
        freq = rng.uniform(2800, 9500)
        length = rng.uniform(0.03, 0.12)
        local = t(length)
        tinkle = np.sin(2 * np.pi * freq * local) * np.exp(-local / (length / 3)) * rng.uniform(0.1, 0.45) * np.exp(-start / 0.5)
        i = int(start * RATE)
        glass[i:i + len(tinkle)] += tinkle[:len(glass) - i]
    rattle = np.zeros_like(time)
    for _ in range(18):
        start = rng.uniform(0.05, 0.9)
        local = t(0.08)
        hit = sum(np.sin(2 * np.pi * f * local) for f in (820, 1370, 2140)) * np.exp(-local / 0.025) * rng.uniform(0.1, 0.3)
        i = int(start * RATE)
        rattle[i:i + len(hit)] += hit
    return thump + smash + glass + rattle


def main():
    rng = np.random.default_rng(7)
    write("SW_Headshot", headshot(rng))
    write("SW_HamsterSqueak_01", squeak(rng, 2300, 1300, 0.14))
    write("SW_HamsterSqueak_02", squeak(rng, 2700, 900, 0.10))
    write("SW_HamsterSqueak_03", squeak(rng, 2100, 1700, 0.18))
    write("SW_ZiplineEnter", zipline_enter(rng))
    write("SW_ZiplineLoop", zipline_loop(rng))
    write("SW_TankEngineLoop", tank_engine_loop(rng))
    write("SW_TankTrackLoop", tank_track_loop(rng))
    write("SW_TankTurretLoop", tank_turret_loop(rng))
    write("SW_TankStartup", tank_startup(rng))
    write("SW_TankShutdown", tank_shutdown(rng))
    write("SW_TankReload", tank_reload(rng))
    write("SW_Ricochet", ricochet(rng))
    write("SW_RopeSnap", rope_snap(rng))
    write("SW_ChandelierCrash", chandelier_crash(rng))


if __name__ == "__main__":
    main()
