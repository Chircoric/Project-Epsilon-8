# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric

import numpy as np
from PIL import Image, ImageFilter, ImageEnhance
from perlin_noise import PerlinNoise
import random
import math
import sys
import os

# ----------------------------------------------------------------------
# CLASE GENERADORA PROCEDURAL
# ----------------------------------------------------------------------

class AstroGenerator:
    """Clase para generar assets espaciales (planetas, estrellas, fondos)"""
    
    def __init__(self, width=1024, height=512):
        self.width = width
        self.height = height
        self.center = (width / 2, height / 2)
        # Radio ajustado para que quepa bien en texturas cuadradas si es necesario
        self.radius = min(width, height) / 2 - 20

    def _get_sphere_normal(self, x, y):
        # Normalizar coordenadas (-1 a 1) para efecto 3D
        nx = (x - self.center[0]) / self.radius
        ny = (y - self.center[1]) / self.radius
        dist_sq = nx**2 + ny**2
        
        if dist_sq > 1.0:
            return None # Fuera del planeta
        
        nz = math.sqrt(1.0 - dist_sq)
        return (nx, ny, nz)

    def _generate_noise_map(self, seed, octaves=4, scale_factor=1.0):
        """Genera texturas usando la librería perlin-noise"""
        noise = PerlinNoise(octaves=octaves, seed=seed)
        data = np.zeros((self.height, self.width))
        
        for y in range(self.height):
            for x in range(self.width):
                # Optimización: Solo calcular si está cerca del centro (para planetas)
                # Si es background (ancho > alto), calculamos todo
                if self.width == self.height:
                    dx = (x - self.center[0]) / self.radius
                    dy = (y - self.center[1]) / self.radius
                    if dx*dx + dy*dy > 1.1:
                        continue

                val = noise([x/self.width * scale_factor, y/self.height * scale_factor, seed * 0.1])
                data[y][x] = (val + 0.5) 
        return data

    # --- Generadores ---
    
    def generate_star(self, seed, star_type, filename):
        random.seed(seed)
        print(f"Generando Estrella: {star_type}")
        
        color_map = {
            "yellow": (255, 255, 150),
            "red": (255, 100, 50),
            "blue": (150, 200, 255),
            "neutron": (200, 255, 255),
            "blackhole": (20, 0, 40)
        }
        # Manejo de mayúsculas/minúsculas
        key = star_type.lower()
        if key not in color_map: key = "yellow"
        base_color = color_map[key]
        
        img = Image.new("RGBA", (self.width, self.height), (0, 0, 0, 0)) # Fondo transparente
        pixels = img.load()
        
        noise_map = self._generate_noise_map(seed, octaves=10, scale_factor=3.0)
        
        for y in range(self.height):
            for x in range(self.width):
                dx = x - self.center[0]
                dy = y - self.center[1]
                dist = math.sqrt(dx*dx + dy*dy)
                norm_dist = dist / self.radius

                if norm_dist < 1.0: 
                    turb = noise_map[y][x]
                    
                    # Efecto corona solar
                    intensity = 1.0 - (norm_dist**3) 
                    intensity += (turb * 0.3)
                    intensity = max(0, min(1, intensity))
                    
                    # Alpha para bordes suaves
                    alpha = int(255 * intensity)
                    if star_type == "blackhole":
                        # Invertir para agujero negro (borde brillante, centro oscuro)
                         r = int(base_color[0] * norm_dist)
                         g = int(base_color[1] * norm_dist)
                         b = int(base_color[2] * norm_dist)
                         alpha = 255 if norm_dist > 0.8 else int(255 * norm_dist)
                    else:
                        r = int(base_color[0] * intensity)
                        g = int(base_color[1] * intensity)
                        b = int(base_color[2] * intensity)
                    
                    pixels[x, y] = (r, g, b, alpha)

        img.save(filename)

    def generate_planet(self, seed, planet_type, filename):
        random.seed(seed)
        print(f"Generando Planeta: {planet_type}")
        
        terrain_map = self._generate_noise_map(seed, octaves=8, scale_factor=2.5)
        
        img = Image.new("RGBA", (self.width, self.height), (0,0,0,0))
        pixels = img.load()

        light_dir = np.array([-0.5, -0.5, 0.8])
        light_dir = light_dir / np.linalg.norm(light_dir)

        colors = {
            "terran": [(10, 10, 80), (20, 80, 200), (30, 150, 40), (100, 100, 80), (250, 250, 255)], 
            "lava": [(40, 0, 0), (120, 10, 0), (200, 60, 0), (255, 180, 0), (80, 80, 80)],
            "gas": [(40, 20, 60), (70, 40, 90), (100, 60, 120), (140, 90, 150), (180, 130, 190)]
        }
        key = planet_type.lower()
        if key not in colors: key = "terran"
        palette = colors[key]

        for y in range(self.height):
            for x in range(self.width):
                normal = self._get_sphere_normal(x, y)
                
                if normal:
                    h = max(0, min(1, terrain_map[y][x]))
                    idx = int(h * (len(palette)-1))
                    r, g, b = palette[idx]

                    # Iluminación
                    intensity = np.dot(normal, light_dir)
                    intensity = max(0.05, intensity)
                    
                    r = int(r * intensity)
                    g = int(g * intensity)
                    b = int(b * intensity)
                    
                    # Atmosfera borde
                    if normal[2] < 0.3:
                         r = min(255, r + 40)
                         g = min(255, g + 40)
                         b = min(255, b + 60)

                    pixels[x, y] = (r, g, b, 255)

        img.save(filename)

    def generate_nebula_background(self, seed, density=0.5, filename="bg.png"):
        # ... (Tu código de nebulosa existente) ...
        # (Para brevedad, si ya lo tienes implementado, usa el anterior. 
        # Si no, avísame y te lo pego completo aquí también)
        pass 

# ----------------------------------------------------------------------
# PUNTO DE ENTRADA
# ----------------------------------------------------------------------

if __name__ == "__main__":
    if len(sys.argv) < 4:
        print("Uso: python astro_gen_v2.py [mode] [seed] [param] [filename]")
        sys.exit(1)

    mode = sys.argv[1]    
    seed = int(sys.argv[2])
    param = sys.argv[3]  
    filename = sys.argv[4]

    # Crear carpeta si no existe
    os.makedirs(os.path.dirname(filename), exist_ok=True)
    
    if mode == "background":
        gen = AstroGenerator(1024, 512)
        # gen.generate_nebula_background(...) # Implementar llamada
    else:
        # Planetas y estrellas son cuadrados
        gen = AstroGenerator(512, 512)
        
        if mode == "planet":
            gen.generate_planet(seed, param, filename)
        elif mode == "star":
            gen.generate_star(seed, param, filename)
