#!/usr/bin/env python3
import math
import random
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "entradas"
OUT.mkdir(parents=True, exist_ok=True)


def write_input(path, n, steps, dt, seed):
    rng = random.Random(seed)
    with path.open("w", encoding="utf-8") as f:
        f.write(f"{n}\n{steps}\n{dt:.17g}\n")
        for i in range(n):
            angle = 2.0 * math.pi * i / n
            radius = 1.0 + 0.7 * (i % 7) / 7.0
            mass = 0.5 + (i % 5) * 0.25
            x = radius * math.cos(angle) + rng.uniform(-0.02, 0.02)
            y = radius * math.sin(angle) + rng.uniform(-0.02, 0.02)
            vx = -0.12 * math.sin(angle)
            vy = 0.12 * math.cos(angle)
            f.write(f"{mass:.17g} {x:.17g} {y:.17g} {vx:.17g} {vy:.17g}\n")


write_input(OUT / "exemplo.txt", 8, 20, 0.001, 1)
write_input(OUT / "pequena-32.txt", 32, 300, 0.001, 32)
write_input(OUT / "media-128.txt", 128, 500, 0.001, 128)
write_input(OUT / "grande-512.txt", 512, 100, 0.001, 512)
write_input(OUT / "perfil-512.txt", 512, 20, 0.001, 512)
write_input(OUT / "muito-grande-2048.txt", 2048, 20, 0.001, 2048)
