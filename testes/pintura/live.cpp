// SPDX-License-Identifier: MIT
// Uma placa com uma imagem de arquivo, fotografada quadro a quadro enquanto o arquivo é regravado: todo quadro mostra a imagem antiga ou a nova,
// nunca preto, branco ou uma mistura, e a nova chega em até um segundo.
//   atelie_live_test --sem-janela [--tela LxA] <pasta> [lado]   lado: o da imagem, em pontos; sem ele, 1024
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>

#include "atelie/live_images.h"
#include "atelie/program.h"

using namespace atelie;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }
using Bytes = std::vector<uint8_t>;

class Wall : public Program {
public:
    Models models;
    LiveImages live;
    std::string file;
    int side = 1024, errors = 0;

    Bytes picture(int r, int g, int b) const {              // com um pouco de desenho, para o arquivo ter o que comprimir
        Bytes dots(size_t(side) * size_t(side) * 3);
        for (size_t i = 0; i < dots.size(); i += 3) { const int grain = int((i / 3 * 2654435761u) >> 28 & 7); dots[i] = uint8_t(r + grain), dots[i + 1] = uint8_t(g + grain), dots[i + 2] = uint8_t(b + grain); }
        return encode_png(dots.data(), side, side, 3);
    }
    static void over(const std::string& to, const Bytes& b) { FILE* f = fopen(to.c_str(), "wb"); fwrite(b.data(), 1, b.size(), f), fclose(f); }

    bool open() override {
        models.open(renderer, queue);
        over(file, red = picture(200, 20, 20)), blue = picture(20, 20, 200), green = picture(20, 180, 20);
        const int wall = add_wall(file, red);
        copies.push_back({wall, {}}), copies.push_back({add_wall(file, red), {.at = {0, -.01f, 0}}});  // duas vezes o mesmo arquivo, a segunda na frente
        return true;
    }
    int add_wall(const std::string& from, const Bytes& bytes) {
        Mesh m;                                             // em pé, de frente para a câmera, maior que a vista
        for (const auto& [x, z] : {std::pair{-4.f, -4.f}, {4.f, -4.f}, {4.f, 4.f}, {-4.f, 4.f}}) { Point p; p.p = {x, 0, z}, p.n[1] = -127, p.uv = {x, z}; m.points.push_back(p); }
        m.indices = {0, 1, 2, 0, 2, 3};
        m.levels.push_back({{{0, 0, 6}}});
        m.images.push_back(decode_image(bytes.data(), bytes.size(), 4)), m.image_files.push_back(from);
        m.materials.push_back({.rough = 1, .metal = 0, .two_sided = true, .color_image = 0});
        m.materials[0].cut = .5f;                           // a mesma imagem em dois usos: a cor e o recorte trocam juntos
        finish(m);
        return models.add(m);
    }
    void close() override { live.stop(), models.close(); }
    void add_shaders() override { models.add_shaders(); }
    void remove_shaders() override { models.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem"), depth = make_target(renderer, TinyImageFormat_D32_SFLOAT, w, h, "fundo"); }
    void remove_targets() override { release(renderer, image), release(renderer, depth); }
    void add_pipelines() override { models.add_pipelines(TinyImageFormat_R8G8B8A8_UNORM, TinyImageFormat_D32_SFLOAT); }
    void remove_pipelines() override { models.remove_pipelines(); }
    RenderTarget* draw(Cmd* cmd, int f) override {
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}, {depth, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_DEPTH_WRITE}});
        models.draw(cmd, f, {.eye = {0, -3, 0}}, {.to_sun = {0, -1, 0}, .sun = {1, 1, 1}, .sky = {1, 1, 1}, .ground = {1, 1, 1}}, copies, image, depth);
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}, {depth, RESOURCE_STATE_DEPTH_WRITE, RESOURCE_STATE_SHADER_RESOURCE}});
        return image;
    }

    void expect(bool ok, const std::string& what) { if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
    // A cor do quadro: 'r', 'g' ou 'b', se todos os pontos são dela; '?' se algum não é.
    char shown() const {
        const auto p = photo();
        char all = 0;
        for (size_t i = 0; i < p.size(); i += 3) {
            const int r = p[i], g = p[i + 1], b = p[i + 2];
            const char c = r > 60 && r > 2 * g && r > 2 * b ? 'r' : g > 60 && g > 2 * r && g > 2 * b ? 'g' : b > 60 && b > 2 * r && b > 2 * g ? 'b' : '?';
            if (all && c != all) return '?';
            all = c;
        }
        return all;
    }
    void frame() { const auto t = Clock::now(); live.update(models), longest = std::max(longest, since(t)), render(); }
    // Um quadro atrás do outro por `seconds`, ou até chegar a cor `next`: devolve quando ela chegou, contando de `start`; -1 se não chegou.
    double watch(char before, char next, Clock::time_point start, double seconds, const std::string& what) {
        for (int frames = 0; since(start) < seconds; frames++) {
            frame();
            const char c = shown();
            if (c == next) return since(start);
            if (c != before) { expect(false, what + ": o quadro " + std::to_string(frames) + " não é nem o antigo nem o novo"); return -1; }
        }
        return -1;
    }
    void arrives(char before, char next, Clock::time_point start, const std::string& what) {
        const double took = watch(before, next, start, 5, what);
        printf("%s: %.0f ms, e o maior trabalho num quadro, %.1f ms\n", what.c_str(), took * 1000, longest * 1000), longest = 0;
        expect(took >= 0 && took <= 1, what + ": a imagem nova não chegou em um segundo");
        for (int i = 0; i < 4; i++) frame(), expect(shown() == next, what + ": depois de trocar, voltou a antiga");
    }

    int check(const std::vector<std::string>&) override {
        for (int i = 0; i < 4; i++) frame();
        expect(shown() == 'r', "no começo, a imagem é a do arquivo");
        longest = 0;
        auto start = Clock::now();
        over(file, blue), arrives('r', 'b', start, "gravada por cima");
        start = Clock::now(), over(file + "~", green), fs::rename(file + "~", file), arrives('b', 'g', start, "trocada pelo nome");

        // Pela metade e fechado: fica a antiga, com o motivo. E o resto, depois, conserta.
        start = Clock::now(), over(file, Bytes(red.begin(), red.begin() + long(red.size() / 2)));
        expect(watch('g', 'r', start, .8, "pela metade") < 0, "pela metade: a imagem não era para trocar");
        expect(live.broken.size() == 1 && live.broken.begin()->first == file && live.broken.begin()->second.find("PNG") != std::string::npos, "pela metade: o motivo não foi dito");
        start = Clock::now(), over(file, red), arrives('g', 'r', start, "consertada");
        expect(live.broken.empty(), "consertada: o motivo antigo ficou");

        // Devagar, com o arquivo aberto: os quadros do meio continuam com a antiga, e sem reclamar.
        FILE* f = fopen(file.c_str(), "wb");
        fwrite(blue.data(), 1, blue.size() / 2, f), fflush(f);
        expect(watch('r', 'b', Clock::now(), .4, "devagar") < 0 && live.broken.empty(), "devagar: o arquivo aberto pela metade foi lido");
        fwrite(blue.data() + blue.size() / 2, 1, blue.size() - blue.size() / 2, f), fclose(f);
        start = Clock::now(), arrives('r', 'b', start, "devagar, depois de fechar");

        // Com a permissão mudando sem parar durante a leitura: o conteúdo é o mesmo, e a imagem tem de chegar.
        {
            std::atomic<bool> enough{false};
            std::thread other([&] { while (!enough) fs::permissions(file, fs::perms::owner_read | fs::perms::owner_write), std::this_thread::sleep_for(std::chrono::milliseconds(1)); });
            start = Clock::now(), over(file, red), arrives('b', 'r', start, "com a permissão mudando");
            enough = true, other.join();
        }

        // Já estragada quando o modelo abre: a parede fica branca, e a imagem consertada aparece nela, e só nela.
        {
            const std::string other = file + "-estragada.png";
            const Bytes half(red.begin(), red.begin() + long(red.size() / 2));
            over(other, half);
            const auto both = std::exchange(copies, {{add_wall(other, half), {}}});
            expect(watch('?', 'g', Clock::now(), .5, "estragada ao abrir") < 0, "estragada ao abrir: não há imagem para aparecer");
            start = Clock::now(), over(other, green), arrives('?', 'g', start, "estragada ao abrir, e consertada");
            expect(live.broken.empty(), "estragada ao abrir, e consertada: o motivo ficou");
            copies = both, frame(), expect(shown() == 'r', "consertar uma imagem mudou a de outra parede");
        }

        // Muitas trocas sem fotografar no meio: a foto espera a placa, e aqui há mesmo dois quadros em andamento. A memória não pode crescer.
        const size_t before = models.weight.images;
        const Packed colors[2] = {pack_image(decode_image(red.data(), red.size(), 4), ColorImage), pack_image(decode_image(green.data(), green.size(), 4), ColorImage)};
        for (int i = 0; i < 200; i++) { expect(models.repaint(file, {{ColorImage, colors[i % 2]}}), "a imagem em uso se troca"); for (int k = 0; k < i % 3; k++) render(); }
        render(), expect(shown() == 'g', "depois de muitas trocas, fica a última");
        expect(models.weight.images == before, "trocar de imagem do mesmo tamanho mudou a memória na placa");
        for (int i = 0; i < 20; i++) models.repaint(file, {{ColorImage, colors[i % 2]}});  // a vista escondida: as imagens chegam, e nada se desenha
        expect(models.weight.images <= before + colors[0].data.size(), "sem desenhar, cada troca deixou uma imagem na placa");
        for (int i = 0; i < 2; i++) render(), expect(shown() == 'g', "ao voltar a desenhar, a imagem é a última");
        expect(models.weight.images == before, "ao voltar a desenhar, a imagem antiga ficou na placa");
        expect(!models.repaint("outro.png", {{ColorImage, colors[0]}}), "imagem que ninguém usa não se troca");
        printf("%d erros\n", errors);
        return errors;
    }

private:
    Bytes red, green, blue;
    std::vector<Copy> copies;
    double longest = 0;
    RenderTarget *image = nullptr, *depth = nullptr;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "Textura viva", options.width = 320, options.height = 240;
    const auto rest = read_options(argc, argv, options);
    if (rest.empty() || !options.headless) return fprintf(stderr, "Uso: atelie_live_test --sem-janela <pasta> [lado]\n"), 1;
    static Wall wall;
    const fs::path folder = fs::absolute(rest[0]);
    fs::create_directories(folder), wall.file = (folder / "parede.png").string();
    if (rest.size() > 1) wall.side = std::clamp(std::atoi(rest[1].c_str()), 16, 8192);
    return run(argc, argv, wall, options);
}
