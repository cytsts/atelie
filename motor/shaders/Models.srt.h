// SPDX-License-Identifier: MIT
#pragma once
// O que as sombras dos modelos recebem. Metros, com Z para cima; a profundidade é invertida: perto 1, longe 0.
STRUCT(ModelsFrame)
{
    DATA(float4x4, view, None);
    DATA(float4, eye, None);                                // w: um, se é para mostrar as versões em cores
    DATA(float4, toSun, None);
    DATA(float4, sun, None);
    DATA(float4, sky, None);                                // a luz que vem de cima
    DATA(float4, ground, None);                             // e a que o chão devolve
    DATA(float4, haze, None);                               // a cor do longe; w: quanto dela entra em cada metro
};
STRUCT(ModelsMaterial)
{
    DATA(float4, color, None);
    DATA(float4, glow, None);                               // w: abaixo disto some
    DATA(float4, surface, None);                            // áspero, metal, relevo, e um se tem dois lados
};
BEGIN_SRT(ModelsData)
    BEGIN_SRT_SET(PerFrame)
        DECL_CBUFFER(PerFrame, CBUFFER(ModelsFrame), gModels)
        DECL_BUFFER(PerFrame, Buffer(float4), gBones)       // três linhas por osso: onde ele põe a pele, no modelo
    END_SRT_SET(PerFrame)
    BEGIN_SRT_SET(PerBatch)
        DECL_CBUFFER(PerBatch, CBUFFER(ModelsMaterial), gMaterial)
        DECL_TEXTURE(PerBatch, Tex2D(float4), gColorImage)
        DECL_TEXTURE(PerBatch, Tex2D(float4), gCutImage)
        DECL_TEXTURE(PerBatch, Tex2D(float4), gRoughImage)
        DECL_TEXTURE(PerBatch, Tex2D(float4), gMetalImage)
        DECL_TEXTURE(PerBatch, Tex2D(float4), gNormalImage)
        DECL_TEXTURE(PerBatch, Tex2D(float4), gGlowImage)
    END_SRT_SET(PerBatch)
END_SRT(ModelsData)
