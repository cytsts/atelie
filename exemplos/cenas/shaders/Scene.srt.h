// SPDX-License-Identifier: MIT
#pragma once
// O que as sombras das cenas recebem. Metros, com Z para cima; a profundidade é invertida: perto 1, longe 0.
STRUCT(Frame)
{
    DATA(float4x4, view[6], None);                          // a câmera, o reflexo e as quatro faixas de sombra
    DATA(float4, eye, None);                                // w: o plano de perto
    DATA(float4, front, None);                              // w: tangente de meia lente
    DATA(float4, right, None);                              // w: largura sobre altura
    DATA(float4, up, None);
    DATA(float4, toLight, None);                            // w: quanto as lâmpadas estão acesas
    DATA(float4, light, None);                              // w: exposição
    DATA(float4, around[9], None);                          // a luz do céu, em harmônicos
    DATA(float4, screen, None);                             // largura, altura e o inverso delas
    DATA(float4, bands, None);                              // meio lado de cada faixa de sombra
    DATA(float4, reach, None);                              // até onde vai cada uma
    DATA(float4, air, None);                                // névoa por metro, quanto cai com a altura, nuvens, noite
    DATA(float4, now, None);                                // segundos, vento, rumo onde a tabela do céu começa, quem olha está na sala
    DATA(float4, room, None);                               // o meio do piso da sala; w: seno do giro
    DATA(float4, roomHalf, None);                           // meio comprimento, meia largura e altura da cumeeira; w: cosseno do giro
    DATA(float4, roomLight, None);                          // a luz que já bateu nas paredes
    DATA(float4, level, None);                              // o que este nível de qualidade tem: cantos, reflexo, quanto brilho, e o lado de cada faixa de sombra
    DATA(float4, lamp[8], None);                            // onde; w: até onde
    DATA(float4, lampColor[8], None);                       // w: tamanho
    DATA(float4, lampFacing[8], None);                      // para onde olha; zero: para todo lado
};
STRUCT(Pass)
{
    DATA(float4, a, None);                                  // que vista; ou, nos passes de tela, o que fazer
};
BEGIN_SRT(Scene)
    BEGIN_SRT_SET(PerFrame)
        DECL_CBUFFER(PerFrame, CBUFFER(Frame), gFrame)
        DECL_BUFFER(PerFrame, Buffer(float4), gSky)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gNoise)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gShadow)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gDepth)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gCorners)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gCornersSoft)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gMirror)
        DECL_TEXTURE(PerFrame, Tex2DMS(float4, 4), gColor)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gGlowA)
        DECL_TEXTURE(PerFrame, Tex2D(float4), gGlowB)
    END_SRT_SET(PerFrame)
    BEGIN_SRT_SET(PerBatch)
        DECL_CBUFFER(PerBatch, CBUFFER(Pass), gPass)
    END_SRT_SET(PerBatch)
END_SRT(Scene)
