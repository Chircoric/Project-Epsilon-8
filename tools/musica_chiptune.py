# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
"""Compone y renderiza la música de Nebulosa en estilo arcade/chiptune, sin samples de terceros.

Uso (con cualquier Python 3, sin numpy):
    python tools/musica_chiptune.py [carpeta_salida] [pista ...]

Salida por defecto: game/assets/audio/musica/*.wav (22,05 kHz, 16 bits, mono, en bucle sin corte).
Pistas: menu, exploracion, combate. Sin nombres, genera todas.

La música se genera UNA vez, fuera del juego: el juego solo reproduce el WAV ya hecho, así que no
cuesta CPU en ejecución. Todo es original (ondas de pulso, triángulo y ruido), licencia CC BY-SA 4.0.
"""
import math
import os
import random
import sys
import wave
from array import array

RATE = 22050
PEAK = 0.8
SEMITONO = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
_cache = {}


def hz(nota):
    """'A4' -> 440.0; admite sostenidos y bemoles ('F#5', 'Bb3')."""
    alt, i = 0, 1
    if nota[i] == "#":
        alt, i = 1, i + 1
    elif nota[i] == "b":
        alt, i = -1, i + 1
    midi = 12 * (int(nota[i:]) + 1) + SEMITONO[nota[0]] + alt
    return 440.0 * 2 ** ((midi - 69) / 12)


def voz(f, dur, forma, duty=0.5, vib=0.0, sost=0.7, caida=0.10, lib=0.04, ataque=0.003):
    """Una nota: pulso o triángulo con ataque corto, caída hasta un nivel sostenido y liberación."""
    clave = (round(f, 3), round(dur, 4), forma, duty, vib, sost, caida, lib)
    if clave in _cache:
        return _cache[clave]
    n = int(dur * RATE)
    nl = max(1, int(lib * RATE))
    na = max(1, int(ataque * RATE))
    out = []
    fase = 0.0
    g_fin = sost + (1 - sost) * math.exp(-dur / caida)
    for i in range(n + nl):
        t = i / RATE
        ff = f * (1 + vib * math.sin(6.2831853 * 5.5 * t) * min(1.0, t / 0.25)) if vib else f
        fase += ff / RATE
        p = fase % 1.0
        if forma == "p":
            s = 1.0 if p < duty else -1.0
        else:
            s = 4.0 * abs(p - 0.5) - 1.0
        if i < n:
            g = min(1.0, (i + 1) / na) * (sost + (1 - sost) * math.exp(-t / caida))
        else:
            g = g_fin * (1 - (i - n) / nl)
        out.append(s * g)
    _cache[clave] = out
    return out


def bombo():
    out, fase = [], 0.0
    for i in range(int(0.16 * RATE)):
        t = i / RATE
        fase += (42 + 110 * math.exp(-t * 38)) / RATE
        out.append(math.sin(6.2831853 * fase) * math.exp(-t * 17))
    return out


def caja(seed=7):
    rnd = random.Random(seed)
    out = []
    for i in range(int(0.16 * RATE)):
        t = i / RATE
        out.append(rnd.uniform(-1, 1) * math.exp(-t * 24) * 0.7 + math.sin(6.2831853 * 190 * t) * math.exp(-t * 30) * 0.5)
    return out


def hihat(seed=3, abierto=False):
    rnd = random.Random(seed)
    out, prev = [], 0.0
    dur, k = (0.14, 28) if abierto else (0.05, 90)
    for i in range(int(dur * RATE)):
        r = rnd.uniform(-1, 1)
        out.append((r - prev) * 0.5 * math.exp(-i / RATE * k))
        prev = r
    return out


class Pista:
    def __init__(self, bpm, compases):
        self.paso = 60.0 / bpm / 4  # un paso = una semicorchea
        self.pasos = compases * 16
        self.n = int(self.pasos * self.paso * RATE)
        self.buf = array("f", [0.0]) * self.n

    def poner(self, paso, muestras, vol):
        """Suma las muestras; lo que pasa del final vuelve al principio (bucle sin corte)."""
        i0 = int(paso * self.paso * RATE)
        n, buf = self.n, self.buf
        for k, s in enumerate(muestras):
            buf[(i0 + k) % n] += s * vol

    def melodia(self, texto, paso0, forma, vol, legato=0.92, **kw):
        """texto: 'E5/4 A5/2 r/2' = nota/duración en pasos; 'r' = silencio."""
        paso = paso0
        for tok in texto.split():
            nota, dur = tok.split("/")
            dur = int(dur)
            if nota != "r":
                self.poner(paso, voz(hz(nota), dur * self.paso * legato, forma, **kw), vol)
            paso += dur
        return paso

    def eco(self, retardo_pasos, ganancia, veces=3):
        """Eco circular sobre lo que haya mezclado hasta ahora."""
        base = array("f", self.buf)
        d = int(retardo_pasos * self.paso * RATE)
        for v in range(1, veces + 1):
            g = ganancia ** v
            for i in range(self.n):
                self.buf[(i + d * v) % self.n] += base[i] * g

    def guardar(self, ruta):
        pico = max(max(self.buf), -min(self.buf), 1e-9)
        k = PEAK / pico
        datos = array("h", (int(max(-1.0, min(1.0, s * k)) * 32767) for s in self.buf))
        os.makedirs(os.path.dirname(ruta), exist_ok=True)
        with wave.open(ruta, "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(datos.tobytes())
        print("%s  %.1f s" % (ruta, self.n / RATE))


def batería(p, compases, desde, kick, snare, hat, vol=1.0, hat_cada=2):
    K, S, H = bombo(), caja(), hihat()
    for c in range(desde, desde + compases):
        for s in kick:
            p.poner(c * 16 + s, K, 0.9 * vol)
        for s in snare:
            p.poner(c * 16 + s, S, 0.6 * vol)
        for s in range(0, 16, hat_cada):
            p.poner(c * 16 + s, H, 0.35 * vol)


def arpegio(p, acordes, desde, compases, forma="p", vol=0.18, duty=0.25, patron=(0, 1, 2, 1), cada=1, **kw):
    """acordes: lista de 4 acordes (listas de notas), uno por compás, que se repite."""
    for c in range(desde, desde + compases):
        acorde = acordes[(c - desde) % len(acordes)]
        for k in range(16 // cada):
            nota = acorde[patron[k % len(patron)] % len(acorde)]
            octava = 1 if (k // len(patron)) % 4 == 3 else 0
            f = hz(nota) * (2 if octava else 1)
            p.poner(c * 16 + k * cada, voz(f, cada * p.paso * 0.85, forma, duty=duty, sost=0.45, caida=0.07, **kw), vol)


# --------------------------------------------------------------------------- pistas


def menu():
    """'Órbita de Epsilon': La menor, 120 bpm, 32 compases (64 s). Heroica y luminosa."""
    p = Pista(120, 32)
    acordes = [["A3", "C4", "E4"], ["F3", "A3", "C4"], ["C4", "E4", "G4"], ["G3", "B3", "D4"]]
    raices = ["A2", "F2", "C3", "G2"]
    # Bajo triangular a corcheas con salto de octava
    for c in range(32):
        r = hz(raices[c % 4])
        for k in range(8):
            f = r * (2 if k in (3, 7) else 1)
            p.poner(c * 16 + k * 2, voz(f, 2 * p.paso * 0.9, "t", sost=1.0), 0.5)
    arpegio(p, acordes, 0, 32, vol=0.17)
    batería(p, 24, 8, kick=(0, 8), snare=(4, 12), hat=(), vol=1.0)
    batería(p, 8, 24, kick=(0, 6, 8, 14), snare=(4, 12), hat=(), vol=1.0, hat_cada=2)
    frase_a = ["E5/4 A5/2 G5/2 E5/4 C5/4", "C5/4 F5/2 E5/2 C5/4 A4/4", "E5/4 G5/2 E5/2 C5/4 G4/4", "D5/4 B4/2 D5/2 G5/6 r/2"]
    frase_b = ["A5/6 G5/2 E5/4 C5/4", "A5/6 G5/2 F5/4 C5/4", "G5/4 E5/4 G5/4 C6/4", "B5/4 A5/4 G5/4 D5/4"]
    # Entra la melodía en el compás 8 y se alterna A, B, A, B
    for bloque, frase in enumerate([frase_a, frase_b, frase_a, frase_b]):
        for c, texto in enumerate(frase):
            p.melodia(texto, (8 + bloque * 4 + c) * 16, "p", 0.30, duty=0.5, vib=0.004, sost=0.75, caida=0.2)
    # Segunda mitad: respuesta una octava abajo, más suave
    for bloque, frase in enumerate([frase_a, frase_b]):
        for c, texto in enumerate(frase):
            p.melodia(texto.replace("5", "4").replace("6", "5"), (24 + bloque * 4 + c) * 16 + 0, "p", 0.12, duty=0.125, sost=0.6, caida=0.15)
    return p


def exploracion():
    """'Vacío naranja': Re menor, 90 bpm, 24 compases (64 s). Calma, con eco, para navegar."""
    p = Pista(90, 24)
    acordes = [["D3", "F3", "A3"], ["Bb2", "D3", "F3"], ["G2", "Bb2", "D3"], ["A2", "C#3", "E3"]]
    raices = ["D2", "Bb1", "G2", "A1"]
    for c in range(24):
        p.poner(c * 16, voz(hz(raices[c % 4]), 15 * p.paso, "t", sost=1.0, lib=0.2), 0.45)
    arpegio(p, [[n[:-1] + str(int(n[-1]) + 1) for n in a] for a in acordes], 0, 24, vol=0.11, duty=0.125, patron=(0, 1, 2, 1), cada=2)
    batería(p, 16, 8, kick=(0,), snare=(8,), hat=(), vol=0.55, hat_cada=4)
    frases = ["A4/8 F4/4 G4/4", "D5/8 C5/4 Bb4/4", "Bb4/8 A4/4 G4/4", "A4/12 r/4",
              "F5/6 E5/2 D5/8", "D5/6 C5/2 Bb4/8", "Bb4/6 C5/2 D5/8", "E5/12 r/4"]
    for c in range(4, 24):
        p.melodia(frases[(c - 4) % 8], c * 16, "p", 0.24, duty=0.5, vib=0.006, sost=0.7, caida=0.4, legato=0.97)
    p.eco(3, 0.38)
    return p


def combate():
    """'Frente de onda': Mi menor, 150 bpm, 40 compases (64 s). Rápida y agresiva."""
    p = Pista(150, 40)
    acordes = [["E3", "G3", "B3"], ["C3", "E3", "G3"], ["D3", "F#3", "A3"], ["B2", "D#3", "F#3"]]
    raices = ["E2", "C2", "D2", "B1"]
    for c in range(40):
        r = hz(raices[c % 4])
        for k in range(16):
            f = r * (2 if k % 4 == 3 else 1)
            p.poner(c * 16 + k, voz(f, p.paso * 0.8, "t", sost=1.0, lib=0.01), 0.42)
    arpegio(p, [[n[:-1] + str(int(n[-1]) + 1) for n in a] for a in acordes], 0, 40, vol=0.12, duty=0.25, patron=(0, 1, 2, 1))
    batería(p, 4, 0, kick=(0, 8), snare=(), hat=(), vol=1.0)
    batería(p, 36, 4, kick=(0, 4, 8, 12), snare=(4, 12), hat=(), vol=1.0, hat_cada=2)
    frases = ["B5/2 E6/2 B5/2 G5/2 E5/4 G5/2 B5/2", "G5/2 C6/2 G5/2 E5/2 C5/4 E5/2 G5/2",
              "A5/2 D6/2 A5/2 F#5/2 D5/4 F#5/2 A5/2", "F#5/2 B5/2 F#5/2 D#5/2 B4/4 D#5/2 F#5/2"]
    for c in range(8, 40):
        octava = (c - 8) // 16 % 2  # a mitad de pista sube la tensión una octava
        texto = frases[c % 4]
        if octava:
            texto = texto.replace("5", "6").replace("4", "5").replace("66", "7")
        p.melodia(texto, c * 16, "p", 0.26, duty=0.125, sost=0.7, caida=0.12)
    return p


PISTAS = {"menu": (menu, "musica_menu.wav"), "exploracion": (exploracion, "musica_exploracion.wav"),
          "combate": (combate, "musica_combate.wav")}


def main():
    aqui = os.path.dirname(os.path.abspath(__file__))
    salida = os.path.join(aqui, "..", "game", "assets", "audio", "musica")
    nombres = []
    for a in sys.argv[1:]:
        if a in PISTAS:
            nombres.append(a)
        else:
            salida = a
    for nombre in nombres or list(PISTAS):
        f, archivo = PISTAS[nombre]
        f().guardar(os.path.join(salida, archivo))


if __name__ == "__main__":
    main()
