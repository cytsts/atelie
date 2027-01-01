// SPDX-License-Identifier: MIT
#pragma once
// A vista 3D do editor: o fundo atrás das peças, e a passagem da luz para a imagem pronta.
STRUCT(SightNumbers)
{
    DATA(float4, front, None);                              // w: exposição
    DATA(float4, right, None);                              // já com a meia largura da lente
    DATA(float4, up, None);
    DATA(float4, sky, None);
    DATA(float4, ground, None);
    DATA(float4, haze, None);
};
BEGIN_SRT(SightData)
    BEGIN_SRT_SET(PerFrame)
        DECL_CBUFFER(PerFrame, CBUFFER(SightNumbers), gSight)
        DECL_TEXTURE(PerFrame, Tex2DMS(float4, 4), gLight)
    END_SRT_SET(PerFrame)
END_SRT(SightData)
