# SPDX-License-Identifier: GPL-3.0-or-later
"""Entrega três peças no mesmo pedido, cada uma com uma coisa que a escrita do bloco precisa acertar: o lugar do objeto e o UV, a peça
espelhada, e o modificador."""
import bmesh
import bpy


def linked(name, build):
    mesh = bpy.data.meshes.new(name)
    shape = bmesh.new()
    build(shape)
    shape.to_mesh(mesh)
    shape.free()
    piece = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(piece)
    return piece


def triangle(shape):
    """Um triângulo no chão, com o UV de cada canto igual ao lugar dele."""
    face = shape.faces.new([shape.verts.new(at) for at in ((0, 0, 0), (1, 0, 0), (0, 1, 0))])
    layer = shape.loops.layers.uv.new()
    for corner in face.loops:
        corner[layer].uv = corner.vert.co.xy


moved = linked("deslocada", triangle)                       # dez metros para o lado e três para cima: o lugar do objeto vai junto
moved.location = (10, 0, 3)
mirrored = linked("espelhada", lambda shape: bmesh.ops.create_cube(shape, size=1))  # esticada e do avesso: as faces e as normais têm de virar juntas
mirrored.scale = (-2, 1, 1)
row = linked("fila", lambda shape: bmesh.ops.create_grid(shape, x_segments=1, y_segments=1, size=.5))  # um quadrado que o modificador repete três vezes
row.modifiers.new("fila", "ARRAY").count = 3
for piece in (moved, mirrored, row):
    entregar(piece)
print("entregues: %s" % ", ".join(piece.name for piece in (moved, mirrored, row)))
