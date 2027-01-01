// SPDX-License-Identifier: MIT
// Tira a foto de uma cena 3D, sem janela: as peças com malha.arquivo, no material que cada uma escolheu, vistas de onde se pede. É quem desenha para o servidor MCP, que não conhece a placa.
//   foto --pasta <projeto> --olho x,y,z --alvo x,y,z [--abertura graus] [--tela LARGURAxALTURA] <arquivo.cena.toml> <foto.png>
// Os modelos, os materiais e as peças prontas contam a partir da pasta do projeto, e não saem dela. Sai com 0 e a foto gravada; senão, com o motivo na última linha
// do erro padrão. O que não depende da placa, como o modelo que falta, é dito antes de ela ser aberta.
#include <cstdio>
#include <filesystem>
#include <map>

#include "atelie/library.h"
#include "atelie/material.h"
#include "atelie/model.h"
#include "atelie/program.h"
#include "atelie/view.h"

using namespace atelie;

static constexpr TinyImageFormat Light = TinyImageFormat_R16G16B16A16_SFLOAT, Far = TinyImageFormat_D32_SFLOAT, Ready = TinyImageFormat_R8G8B8A8_UNORM;
static constexpr auto Read = RESOURCE_STATE_SHADER_RESOURCE, Paint = RESOURCE_STATE_RENDER_TARGET, Sink = RESOURCE_STATE_DEPTH_WRITE;

class Photographer : public Program {
public:
    std::vector<Mesh> meshes;                               // lidas antes de a placa abrir
    std::vector<Copy> copies;
    Camera camera;

    bool open() override {
        models.open(renderer, queue), view.open(renderer);
        models.hide_covered = false;                        // numa foto só, quem escolhe as cópias é o processador
        for (const Mesh& m : meshes) models.add(m);
        meshes.clear();
        return true;
    }
    void close() override { models.close(), view.close(); }
    void add_shaders() override { models.add_shaders(), view.add_shaders(); }
    void remove_shaders() override { view.remove_shaders(), models.remove_shaders(); }
    void add_targets(int w, int h) override { light = make_target(renderer, Light, w, h, "luz", SAMPLE_COUNT_4), depth = make_target(renderer, Far, w, h, "fundo", SAMPLE_COUNT_4), image = make_target(renderer, Ready, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, light), release(renderer, depth), release(renderer, image); }
    void add_pipelines() override { models.add_pipelines(Light, Far, SAMPLE_COUNT_4), view.add_pipelines(light, Far, Ready); }
    void remove_pipelines() override { view.remove_pipelines(), models.remove_pipelines(); }

    RenderTarget* draw(Cmd* cmd, int f) override {
        view.look(f, camera, day, float(scene_width()), float(scene_height()));
        transition(cmd, {{light, Read, Paint}, {depth, Read, Sink}});
        models.draw(cmd, f, camera, day, copies, light, depth);  // limpa as telas e as deixa presas
        view.sky(cmd, f);
        unbind_targets(cmd), transition(cmd, {{light, Paint, Read}, {depth, Sink, Read}, {image, Read, Paint}});
        bind_targets(cmd, {image}, LOAD_ACTION_DONTCARE), view.film(cmd, f);
        unbind_targets(cmd), transition(cmd, {{image, Paint, Read}});
        return image;
    }
    int check(const std::vector<std::string>& requests) override {
        render();
        if (save_photo(requests.at(0))) return 0;
        fprintf(stderr, "não consegui gravar a foto em %s\n", requests[0].c_str());
        return 1;
    }

private:
    Models models;
    View view;
    Daylight day{.to_sun = {-.5f, -.7f, .8f}, .haze = {1.5f, 1.6f, 1.7f}};
    RenderTarget *light = nullptr, *depth = nullptr, *image = nullptr;
};

static int refuse(const std::string& why) { return fprintf(stderr, "%s\n", why.c_str()), 1; }

int main(int argc, char** argv) {
    Options options;
    options.name = "Foto", options.headless = true, options.width = 640, options.height = 480;
    options.no_gpu = "não há placa de vídeo com Vulkan 1.1 ou mais novo, nem a imitada pelo processador (lavapipe, do Mesa): sem uma delas não há foto";
    static Photographer photographer;
    Vec3 eye, target;
    float lens = 60;
    std::string folder;
    std::vector<std::string> files;
    bool good = true, placed = false, aimed = false;
    const auto point = [&](const char* text, Vec3& p) { char rest; return sscanf(text, "%f,%f,%f%c", &p.x, &p.y, &p.z, &rest) == 3; };
    for (int i = 1; i < argc && good; i++) {
        const std::string a = argv[i];
        const char* next = i + 1 < argc ? argv[i + 1] : nullptr;
        char rest;
        if (!a.starts_with("--")) { files.push_back(a); continue; }
        if (!next) good = false;
        else if (a == "--pasta") folder = next;
        else if (a == "--olho") good = placed = point(next, eye);
        else if (a == "--alvo") good = aimed = point(next, target);
        else if (a == "--abertura") good = sscanf(next, "%f%c", &lens, &rest) == 1 && lens >= 1 && lens <= 170;
        else if (a == "--tela") good = sscanf(next, "%dx%d%c", &options.width, &options.height, &rest) == 2 && options.width > 0 && options.height > 0 && options.width <= 16384 && options.height <= 16384;
        else good = false;
        i++;
    }
    if (!good || !placed || !aimed || folder.empty() || files.size() != 2)
        return fprintf(stderr, "uso: foto --pasta PROJETO --olho x,y,z --alvo x,y,z [--abertura GRAUS, de 1 a 170] [--tela LARGURAxALTURA] ARQUIVO.cena.toml FOTO.png\n"), 2;
    if (!(length(target - eye) > 1e-6f)) return refuse("o alvo está no mesmo lugar de quem olha");
    photographer.camera = {eye, normalize(target - eye), lens, std::min(.05f, length(target - eye) * .01f)};

    // A cena e os modelos, com os caminhos já inteiros: `run` entra na pasta do programa.
    namespace fs = std::filesystem;
    folder = fs::absolute(folder).lexically_normal().string();
    const std::string photo = fs::absolute(files[1]).string();
    Flaws flaws;
    const auto scene = Scene::load(fs::absolute(files[0]).string(), flaws);
    if (!scene) return refuse(flaws.at(0).say());
    if (scene->flat) return refuse("esta cena é 2D, e a foto é só das 3D");
    Library library(folder);
    const Scene all = library.whole(*scene, "", flaws);
    if (!flaws.empty()) return refuse(flaws[0].say());
    std::map<std::string, int> known;                       // o modelo com os materiais que a peça escolheu: cada combinação se lê e sobe uma vez
    for (const auto& [id, piece] : all.pieces) {
        const std::string mesh = piece.text("malha.arquivo");
        if (mesh.empty()) continue;
        const auto [at, fresh] = known.try_emplace(mesh + "\n" + dressing(piece), int(photographer.meshes.size()));
        if (fresh) {
            std::string why = "está fora da pasta do projeto";
            auto read = mesh.starts_with('/') || mesh.find("..") != mesh.npos ? std::nullopt : load_mesh(library.path(mesh), why);
            if (!read) return refuse(id + ", malha.arquivo: " + mesh + ": " + why);
            if (!dress(*read, piece, folder, why)) return refuse(id + ", " + why);
            photographer.meshes.push_back(std::move(*read));
        }
        photographer.copies.push_back({at->second, all.place(id)});
    }
    if (photographer.copies.empty()) return refuse("nenhuma peça desta cena tem malha.arquivo: não há o que desenhar");
    return run(argc, argv, photographer, options, {photo});
}
