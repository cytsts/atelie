# SPDX-License-Identifier: GPL-3.0-or-later
"""Um chão ondulado de dez por seis metros, com doze mil triângulos, entregue pela memória: é a peça com que se mede o tempo do pedido até a
cena. Diz quanto levou para fazer a malha e para entregá-la."""
import time

import bmesh
import bpy
import numpy as np

start = time.perf_counter()
mesh = bpy.data.meshes.new("grade")
grid = bmesh.new()
grid.loops.layers.uv.new()                                  # sem uma camada já feita, a grade nasce sem UV
bmesh.ops.create_grid(grid, x_segments=100, y_segments=60, size=1, calc_uvs=True)
grid.to_mesh(mesh)
grid.free()
at = np.empty(len(mesh.vertices) * 3, np.float32)           # as ondas, de uma vez: sem laço por ponto
mesh.vertices.foreach_get("co", at)
at[0::3] *= 5
at[1::3] *= 3
at[2::3] = .25 * np.sin(at[0::3] * 1.7) * np.cos(at[1::3] * 2.3)
mesh.vertices.foreach_set("co", at)
mesh.update()
piece = bpy.data.objects.new("grade", mesh)
bpy.context.scene.collection.objects.link(piece)
made = time.perf_counter()
entregar(piece)
print("grade de %d triângulos: %.2f ms para fazer a malha e %.2f ms para entregar" % (len(mesh.loops) - 2 * len(mesh.polygons), (made - start) * 1000, (time.perf_counter() - made) * 1000))
