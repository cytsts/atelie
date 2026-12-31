// SPDX-License-Identifier: MIT
#pragma once
// O que as sombras do painel de ajustes recebem.
STRUCT(PanelSizes)
{
    DATA(float4, screen, None);                             // largura, altura e o inverso delas
};
BEGIN_SRT(PanelData)
    BEGIN_SRT_SET(PerFrame)
        DECL_CBUFFER(PerFrame, CBUFFER(PanelSizes), gSizes)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gLetters)
    END_SRT_SET(PerFrame)
END_SRT(PanelData)
