# SPDX-License-Identifier: GPL-3.0-or-later
"""Conta o que há no Blender, cria uma peça e conta de novo: rodado duas vezes, mostra se o segundo pedido vê o que o primeiro deixou."""
import bpy


def count():
    return "%d objetos, %d malhas, %d materiais" % (len(bpy.data.objects), len(bpy.data.meshes), len(bpy.data.materials))


print("antes:", count())
mesh = bpy.data.meshes.new("sobra")
mesh.materials.append(bpy.data.materials.new("sobra"))
bpy.context.scene.collection.objects.link(bpy.data.objects.new("sobra", mesh))
print("depois:", count())
