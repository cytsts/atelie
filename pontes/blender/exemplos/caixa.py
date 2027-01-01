# SPDX-License-Identifier: GPL-3.0-or-later
"""Faz uma caixa com as medidas do contrato ao lado, apoiada no chão, entrega a malha ao Ateliê pela memória e diz o que fez. É o exemplo de script que o Ateliê manda o Blender rodar."""
import bmesh
import bpy

wide, deep, tall = medidas["largura"], medidas["fundo"], medidas["altura"]  # `medidas` vem do script de espera
mesh = bpy.data.meshes.new(medidas["nome"])
box = bmesh.new()
bmesh.ops.create_cube(box, size=1)
for corner in box.verts:
    corner.co.x *= wide
    corner.co.y *= deep
    corner.co.z = (corner.co.z + 0.5) * tall                # o chão fica em z = 0
box.to_mesh(mesh)
box.free()
piece = bpy.data.objects.new(mesh.name, mesh)
bpy.context.scene.collection.objects.link(piece)
entregar(piece)                                             # `entregar` também vem do script de espera: a malha vai sem passar por arquivo
size = piece.dimensions
print("%s de %g x %g x %g m, com %d vértices e %d faces" % (piece.name, size.x, size.y, size.z, len(mesh.vertices), len(mesh.polygons)))
