# SPDX-License-Identifier: GPL-3.0-or-later
"""Escreve a malha de um objeto do Blender num bloco de memória dividida, no formato que o Ateliê lê: docs/peca-na-memoria.md.

O bloco é um memfd: memória sem nome e sem arquivo, que o sistema solta quando o último descritor fecha, também depois de uma queda. Quem
leva o descritor ao Ateliê é o script de espera, pelo canal. Tudo sai em listas inteiras, com foreach_get e numpy: nenhum laço por ponto.
"""
import os
import struct

import bpy
import numpy as np

MARK = b"ATELPECA"
VERSION = 1                                                 # a do bloco; é a mesma de nucleo/include/atelie/mesh_block.h
MOST_POINTS = 1 << 23                                       # o teto de uma peça, que o Ateliê confere de novo
MOST_INDICES = 3 << 23


def lists(piece):
    """As quatro listas da peça: lugares, normais, UV e índices. É a malha como aparece na cena do Blender: com os modificadores e com o lugar,
    o giro e a escala do objeto, em triângulos, um ponto por canto de face. O UV sai como no glTF, com a origem em cima."""
    if not isinstance(piece, bpy.types.Object):
        raise TypeError("entregar recebe um objeto do Blender, e não %s" % type(piece).__name__)
    if bpy.context.scene.objects.get(piece.name) != piece:
        raise ValueError("%s não está na cena: ligue o objeto a uma coleção dela antes de entregar" % piece.name)
    seen = piece.evaluated_get(bpy.context.evaluated_depsgraph_get())
    try:
        mesh = seen.to_mesh()
    except RuntimeError:
        mesh = None
    if mesh is None:
        raise ValueError("%s não tem malha: é %s" % (piece.name, piece.type))
    try:
        mesh.calc_loop_triangles()
        corners, triangles = len(mesh.loops), len(mesh.loop_triangles)
        if not triangles:
            raise ValueError("%s não tem nenhum triângulo" % piece.name)
        if corners > MOST_POINTS or triangles * 3 > MOST_INDICES:  # antes de tirar as listas: uma peça grande demais não chega a ocupar memória
            raise ValueError("%s tem %d pontos e %d triângulos, e o teto de uma peça é de %d pontos e %d triângulos" % (piece.name, corners, triangles, MOST_POINTS, MOST_INDICES // 3))
        of_vertices = np.empty(len(mesh.vertices) * 3, np.float32)
        which = np.empty(corners, np.int32)
        normals = np.empty(corners * 3, np.float32)
        uv = np.zeros(corners * 2, np.float32)              # sem UV no objeto, fica zero
        faces = np.empty(triangles * 3, np.int32)
        mesh.vertices.foreach_get("co", of_vertices)
        mesh.loops.foreach_get("vertex_index", which)
        mesh.corner_normals.foreach_get("vector", normals)
        if mesh.uv_layers.active:
            mesh.uv_layers.active.uv.foreach_get("vector", uv)
            uv[1::2] = 1 - uv[1::2]                         # no Blender a origem do UV é embaixo; no glTF e no Ateliê, em cima
        mesh.loop_triangles.foreach_get("loops", faces)
    finally:
        seen.to_mesh_clear()
    world = np.array(piece.matrix_world, np.float64)
    turn = world[:3, :3]
    if abs(np.linalg.det(turn)) < 1e-30:
        raise ValueError("%s tem escala zero" % piece.name)
    places = of_vertices.reshape(-1, 3)[which] @ turn.T + world[:3, 3]
    normals = normals.reshape(-1, 3) @ np.linalg.inv(turn)  # a normal de uma peça esticada não gira como a peça
    normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-30)
    faces = faces.reshape(-1, 3)
    if np.linalg.det(turn) < 0:                             # peça espelhada: as faces viram do avesso
        faces = faces[:, ::-1]
    return [np.ascontiguousarray(places, "<f4"), np.ascontiguousarray(normals, "<f4"), np.ascontiguousarray(uv.reshape(-1, 2), "<f4"), np.ascontiguousarray(faces, "<u4")]


def write(piece):
    """Escreve a peça num bloco novo e devolve o descritor dele, que quem chama entrega e fecha."""
    parts = lists(piece)
    points, indices = len(parts[0]), parts[3].size
    total = 32 + points * 32 + indices * 4
    block = os.memfd_create("atelie-peca", os.MFD_CLOEXEC)
    try:
        if os.writev(block, [struct.pack("<8sIIIIQ", MARK, VERSION, points, indices, 0, total), *parts]) != total:
            raise OSError("faltou memória para o bloco de %d bytes" % total)
    except BaseException:
        os.close(block)
        raise
    return block
