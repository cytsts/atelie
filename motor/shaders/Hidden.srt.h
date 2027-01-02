// SPDX-License-Identifier: MIT
#pragma once
// O que as sombras de conta recebem para escolher, na placa, as cópias que se desenham. A mesma conta, só com números, está em src/hidden.cpp.
// Uma gaveta é um modelo, numa versão, direito ou espelhado; cada desenho tira as cópias dele de uma.
STRUCT(HiddenFrame)
{
    DATA(float4, eye, None);                                // w: o mais perto que aparece
    DATA(float4, front, None);                              // w: a tangente de meia lente, na largura
    DATA(float4, right, None);                              // w: a mesma, na altura
    DATA(float4, up, None);                                 // w: pontos da tela em um metro, a um metro de distância
    DATA(float4, limits, None);                             // a folga das versões, o menor tamanho, e a inclinação das beiras do que se vê, dos lados e em cima
    DATA(float4, screen, None);                             // largura e altura da tela, em pontos, e as amostras de cada ponto
    DATA(uint, copies, None);
    DATA(uint, drawers, None);                              // quantas gavetas
    DATA(uint, draws, None);                                // quantos desenhos por passada
    DATA(uint, pass, None);                                 // 0: o que se via no quadro anterior; 1: o que apareceu
    DATA(uint, pyramidWidth, None);                         // do nível 0: a metade da tela, para cima
    DATA(uint, pyramidHeight, None);
    DATA(uint, spare, None);
    DATA(uint, more, None);
};
STRUCT(HiddenCopy)                                          // como em Models.vert.fsl: os eixos da cópia, e em w onde ela está
{
    DATA(float4, x, None);
    DATA(float4, y, None);
    DATA(float4, z, None);
    DATA(float4, how, None);                                // x: a versão, na saída. y: o modelo, na entrada; negativo se ele não existe
};
STRUCT(HiddenModel)
{
    DATA(float4, ball, None);                               // o meio e o raio da bola que guarda tudo
    DATA(float4, low, None);                                // a caixa; w: quantas versões
    DATA(float4, high, None);
    DATA(float4, errors, None);                             // quanto cada versão se afasta da original, em metros: as quatro primeiras
    DATA(float4, moreErrors, None);                         // e as outras quatro
};
// A cada quadro e passada: gCounted é para o processador ler depois, com as cópias de cada gaveta nas duas passadas.
// Até mudarem os modelos ou o número de cópias: gDrawers é a gaveta de cada desenho; gKeys, a gaveta de cada cópia neste quadro, e se ela está na
// lista desta passada; gSeen, um se a cópia se via no fim do quadro anterior; gTally, de cada gaveta, quantas cópias e onde começam; gOrders, as
// ordens de desenho, cinco números cada; gChosen, as cópias escolhidas, como a sombra dos modelos as lê.
// A cada nível da pirâmide: gFrom é o nível de baixo e gTo o que se escreve.
BEGIN_SRT(HiddenData)
    BEGIN_SRT_SET(PerFrame)
        DECL_CBUFFER(PerFrame, CBUFFER(HiddenFrame), gHidden)
        DECL_BUFFER(PerFrame, Buffer(HiddenCopy), gCopies)
        DECL_RWBUFFER(PerFrame, RWBuffer(uint), gCounted)
#ifdef MANY_SAMPLES
        DECL_TEXTURE(PerFrame, Tex2DMS(float, 4), gDepth)
#else
        DECL_TEXTURE(PerFrame, Tex2D(float), gDepth)
#endif
    END_SRT_SET(PerFrame)
    BEGIN_SRT_SET(PerBatch)
        DECL_BUFFER(PerBatch, Buffer(HiddenModel), gKinds)
        DECL_BUFFER(PerBatch, Buffer(uint), gDrawers)
        DECL_RWBUFFER(PerBatch, RWBuffer(uint), gKeys)
        DECL_RWBUFFER(PerBatch, RWBuffer(uint), gSeen)
        DECL_RWBUFFER(PerBatch, RWBuffer(uint), gTally)
        DECL_RWBUFFER(PerBatch, RWBuffer(uint), gOrders)
        DECL_RWBUFFER(PerBatch, RWBuffer(HiddenCopy), gChosen)
        DECL_TEXTURE(PerBatch, Tex2D(float), gPyramid)
    END_SRT_SET(PerBatch)
    BEGIN_SRT_SET(PerDraw)
        DECL_RWTEXTURE(PerDraw, RWTex2D(float), gFrom)
        DECL_RWTEXTURE(PerDraw, RWTex2D(float), gTo)
    END_SRT_SET(PerDraw)
END_SRT(HiddenData)
#define HIDDEN_NONE 0xFFFFFFFFu                             // a cópia não aparece
#define HIDDEN_LISTED 0x40000000u                           // a cópia está na lista desta passada
