// SPDX-License-Identifier: MIT
#pragma once
// A imagem pronta do jogo, a caminho da janela.
BEGIN_SRT(Window)
    BEGIN_SRT_SET(PerFrame)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gImage)
    END_SRT_SET(PerFrame)
END_SRT(Window)
