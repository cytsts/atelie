# SPDX-License-Identifier: GPL-3.0-or-later
"""Faz uma pedra com as medidas do contrato ao lado: uma bola em que cada ponto é puxado ou empurrado por sorteio. A mesma semente dá a mesma pedra."""
import random

import bmesh
import bpy

size, rough = medidas["tamanho"], medidas["aspereza"]       # `medidas` vem do script de espera
dice = random.Random(medidas["semente"])                    # um sorteio só desta pedra: o do módulo `random` mudaria com o que rodou antes
mesh = bpy.data.meshes.new("pedra")
stone = bmesh.new()
stone.loops.layers.uv.new("uv")                             # sem a camada, a bola nasce sem UV
bmesh.ops.create_icosphere(stone, subdivisions=2, radius=size / 2, calc_uvs=True)
for corner in stone.verts:
    corner.co *= 1 + dice.uniform(-rough, rough)
lowest = min(corner.co.z for corner in stone.verts)
for corner in stone.verts:
    corner.co.z -= lowest                                   # o chão fica em z = 0
stone.to_mesh(mesh)
stone.free()
piece = bpy.data.objects.new(mesh.name, mesh)
bpy.context.scene.collection.objects.link(piece)
bpy.context.view_layer.update()
across = piece.dimensions
print("%s de %.3f x %.3f x %.3f m, com %d vértices e %d faces" % (piece.name, across.x, across.y, across.z, len(mesh.vertices), len(mesh.polygons)))
