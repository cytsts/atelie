// SPDX-License-Identifier: MIT
#pragma once
// O que as sombras do pincel recebem.
STRUCT(BrushSizes)
{
    DATA(float4, screen, None);                             // largura, altura e o inverso delas
};
BEGIN_SRT(BrushData)
    BEGIN_SRT_SET(PerFrame)
        DECL_CBUFFER(PerFrame, CBUFFER(BrushSizes), gSizes)
        DECL_BUFFER(PerFrame, Buffer(uint), gSheet)
    END_SRT_SET(PerFrame)
END_SRT(BrushData)
