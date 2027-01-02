# SPDX-License-Identifier: GPL-3.0-or-later
"""Imprime a malha da primeira peça da cena, para o teste da conferência: o script de uma ferramenta roda antes deste, no mesmo pedido.

Cada linha é o nome de uma lista e os bytes dela em hexadecimal: posicoes, normais e uv, em números de 32 bits, um ponto por canto de face; e indices,
três por triângulo. Em metros, com z para cima. É só para o teste: a malha de verdade vai pela memória dividida.
"""
import struct

import bpy

piece = next(thing for thing in bpy.context.scene.objects if thing.type == "MESH")
mesh = piece.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
mesh.transform(piece.matrix_world)
mesh.calc_loop_triangles()
corners = [0] * len(mesh.loops)
mesh.loops.foreach_get("vertex_index", corners)
places = [0.0] * (len(mesh.vertices) * 3)
mesh.vertices.foreach_get("co", places)
normals = [0.0] * (len(corners) * 3)
mesh.corner_normals.foreach_get("vector", normals)
spread = [0.0] * (len(corners) * 2)
if mesh.uv_layers.active:
    mesh.uv_layers.active.data.foreach_get("uv", spread)
faces = [0] * (len(mesh.loop_triangles) * 3)
mesh.loop_triangles.foreach_get("loops", faces)
positions = [places[corner * 3 + axis] for corner in corners for axis in range(3)]
for name, form, numbers in (("posicoes", "f", positions), ("normais", "f", normals), ("uv", "f", spread if mesh.uv_layers.active else []), ("indices", "I", faces)):
    print(name, struct.pack("<%d%s" % (len(numbers), form), *numbers).hex())
