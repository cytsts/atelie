// SPDX-License-Identifier: MIT
#pragma once
// O que as sombras das imagens 2D recebem: o tamanho da tela, e a folha de cada desenho.
STRUCT(SpritesSizes)
{
    DATA(float4, screen, None);                             // largura, altura e o inverso delas
};
BEGIN_SRT(SpritesData)
    BEGIN_SRT_SET(PerFrame)
        DECL_CBUFFER(PerFrame, CBUFFER(SpritesSizes), gScreen)
    END_SRT_SET(PerFrame)
    BEGIN_SRT_SET(PerBatch)
        DECL_TEXTURE(PerBatch, Tex2D(float4), gImage)
    END_SRT_SET(PerBatch)
END_SRT(SpritesData)
