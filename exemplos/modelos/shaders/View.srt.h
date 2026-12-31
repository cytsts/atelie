// SPDX-License-Identifier: MIT
#pragma once
// O céu atrás dos modelos, e a passagem da luz para a tela.
STRUCT(ViewNumbers)
{
    DATA(float4, front, None);                              // w: exposição
    DATA(float4, right, None);                              // já com a meia largura da lente
    DATA(float4, up, None);
    DATA(float4, toSun, None);
    DATA(float4, sun, None);
    DATA(float4, sky, None);
    DATA(float4, ground, None);
    DATA(float4, haze, None);
};
BEGIN_SRT(ViewData)
    BEGIN_SRT_SET(PerFrame)
        DECL_CBUFFER(PerFrame, CBUFFER(ViewNumbers), gView)
        DECL_TEXTURE(PerFrame, Tex2DMS(float4, 4), gLight)
    END_SRT_SET(PerFrame)
END_SRT(ViewData)
