// SPDX-License-Identifier: MIT
// O que todo desenho no The Forge repete: guardar pontos e imagens na placa de vídeo, fazer telas, medir cada passe e ler uma
// tela de volta. Inclui o motor; quem só quer matemática e imagens usa `base.h` e `image.h`.
#pragma once
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

#include "Common_3/Graphics/Interfaces/IGraphics.h"
#include "Common_3/Utilities/Math/MathTypes.h"
#include "atelie/base.h"
#include "atelie/quality.h"

namespace atelie {
constexpr int FramesInFlight = 2;                           // quantos quadros a placa pode estar fazendo ao mesmo tempo: o que muda a cada quadro existe nesta quantidade

// ---- memória da placa ----
// `mapped`: fica aberta em `pCpuMappedAddress`, para o que muda a cada quadro. `stride`: o tamanho de um item, no que a sombra lê como lista.
Buffer* make_buffer(DescriptorType, size_t size, const void* data, bool mapped, const char* name, uint32_t stride = 0);
// `data`: os tamanhos de cada camada em seguida, do maior para o menor, sem folga entre as linhas.
Texture* make_texture(Renderer*, TinyImageFormat, uint32_t width, uint32_t height, uint32_t levels, uint32_t layers, const void* data);
void write_texture(Texture*, TinyImageFormat, uint32_t width, uint32_t height, uint32_t levels, uint32_t layers, const void* data);
Texture* open_image(Renderer*, const std::string& file, size_t* bytes = nullptr);  // um .img de `atelie_images`; nulo se não abrir. Soma em `bytes` o que ocupa
void release(Buffer*&), release(Texture*&);

// ---- telas onde se desenha ----
RenderTarget* make_target(Renderer*, TinyImageFormat, int width, int height, const char* name, SampleCount = SAMPLE_COUNT_1);  // nasce em RESOURCE_STATE_SHADER_RESOURCE
void release(Renderer*, RenderTarget*&);
void transition(Cmd*, std::initializer_list<RenderTargetBarrier>);
void bind_targets(Cmd*, std::initializer_list<RenderTarget*> colors, LoadActionType, RenderTarget* depth = nullptr, LoadActionType depth_action = LOAD_ACTION_DONTCARE);  // e acerta o recorte para a tela inteira
inline void unbind_targets(Cmd* cmd) { cmdBindRenderTargets(cmd, nullptr); }
std::vector<uint8_t> read_target(Renderer*, Queue*, RenderTarget*, ResourceState = RESOURCE_STATE_SHADER_RESOURCE);  // RGB, para `encode_png`; espera a placa. Vazio se a tela não for de 8 bits por canal
void run_once(Renderer*, Queue*, const std::function<void(Cmd*)>&);  // um trabalho fora do quadro; volta quando a placa acaba

// ---- receitas ----
void vertex_source(VertexLayout&, uint32_t stride, bool per_instance = false);
void vertex_field(VertexLayout&, ShaderSemantic, TinyImageFormat, uint32_t source, uint32_t where);  // na ordem em que a sombra os declara
BlendStateDesc alpha_blend();                               // transparência comum

// ---- contas ----
void fill(mat4&, const float (&rows)[4][4]);
inline float4 as4(Vec3 v, float w) { return float4(v.x, v.y, v.z, w); }

// Quanto a placa levou em cada passe.
class GpuClock {
public:
    struct Time { const char* name; double ms; };
    void open(Renderer*, Queue*, const Quality&, uint32_t max_passes = 16);  // a qualidade é a do programa, e tem de durar
    void close();
    void begin(Cmd*, int frame);                            // põe em `times` o que se mediu da última vez neste `frame`, que a placa já acabou
    // Faz o passe, se ele cabe no nível de agora, e o mede. Falso se não cabe: quem lê o resultado dele tem de passar sem.
    template <class F> bool measure(Cmd* cmd, const Effect& e, F&& pass) {
        if (!quality->has(e)) return false;
        const int q = open_pass(cmd, e.name);
        return pass(), close_pass(cmd, q), true;
    }
    void end(Cmd*);
    double total() const;
    std::vector<Time> times;

private:
    int open_pass(Cmd*, const char*);
    void close_pass(Cmd*, int);
    Renderer* renderer = nullptr;
    Queue* queue = nullptr;
    const Quality* quality = nullptr;
    QueryPool* queries[FramesInFlight] = {};
    std::vector<const char*> names[FramesInFlight];
    uint32_t limit = 0;
    int f = 0;
};
}  // namespace atelie
