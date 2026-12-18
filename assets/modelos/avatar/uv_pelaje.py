# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Coordenadas de textura para el pelaje: proyeccion de caja con la misma densidad en todo el cuerpo (una
# baldosa de la textura de pelo mide BALDOSA metros). Cada cara se proyecta sobre el plano de su eje dominante;
# en las junturas la textura se corta, pero es ruido de hebras y no se nota. Usa una capa propia ("pelaje").
import numpy as np

BALDOSA = 0.10


def uv_caja(me, nombre="pelaje", baldosa=BALDOSA):
    capa = me.uv_layers.get(nombre) or me.uv_layers.new(name=nombre)
    capa.active = True
    P = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", P)
    P = P.reshape(-1, 3)
    for p in me.polygons:
        n = np.abs(np.array(p.normal))
        eje = int(np.argmax(n))
        a, b = [(1, 2), (0, 2), (0, 1)][eje]
        for lazo in p.loop_indices:
            v = P[me.loops[lazo].vertex_index]
            capa.data[lazo].uv = (float(v[a]) / baldosa, float(v[b]) / baldosa)
    return capa
