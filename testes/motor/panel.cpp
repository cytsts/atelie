// SPDX-License-Identifier: MIT
// Um programa só com o painel de ajustes. Sem janela, confere que fechado ele não muda a foto; com janela, conta o que acontece para `panel.py` conferir.
#include <cstdio>

#include "atelie/panel.h"

using namespace atelie;
class PanelTest : public Program {
public:
    bool open() override { clock.open(renderer, queue); return panel.open(renderer, "Fonts/NotoSans-Regular.ttf") || fail("a letra não abriu"); }
    void add_shaders() override { panel.add_shaders(); }
    void remove_shaders() override { panel.remove_shaders(); }
    void add_targets(int w, int h) override { finished = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "pronta"); }
    void remove_targets() override { release(renderer, finished); }
    void add_pipelines() override { panel.add_pipelines(); }
    void remove_pipelines() override { panel.remove_pipelines(); }
    void close() override { panel.close(), clock.close(); }

    void adjust(float dt) {
        panel.show(*this, dt, [&] {
            const ImVec2 field = ImGui::GetItemRectMin(), size = ImGui::GetItemRectSize(), first = ImGui::GetCursorScreenPos();
            snprintf(where, sizeof where, "campo %.0f %.0f %.0f", double(field.x + size.x / 2), double(field.y + size.y / 2), double(first.x)), first_y = first.y + size.y / 2;
            panel.setting("sol", sun, 0, 10), panel.setting("névoa", fog, 0, 10);
            called++;
        });
    }
    void update(float dt) override {
        if ((elapsed += dt) > 40) quit();                   // se o teste morrer, o programa não fica aberto
        if (!ready && elapsed > .3f) ready = true, puts("PRONTO");
        adjust(dt);
        if (panel.visible != was) was = panel.visible, puts(was ? "aberto" : "fechado");
        if (was && where[0] && !told) told = true, printf("%s %.0f\n", where, double(first_y));
        say("procurar ", panel.search(), search), say("mudou ", panel.changed(), changes);
        say("mouse ", std::to_string(int(Mouse::x())) + " " + std::to_string(int(Mouse::y())), at);
        if (panel.uses_keyboard() != writing) writing = !writing, puts(writing ? "escreve" : "não escreve");
        if (panel.uses_keyboard()) return fflush(stdout), void();
        if (keyboard.pressed(K_W)) puts("anda");
        if (keyboard.pressed(K_ESCAPE)) puts("sai"), quit();
        fflush(stdout);
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        clock.begin(cmd, frame), transition(cmd, {{finished, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {finished}, LOAD_ACTION_CLEAR);
        clock.measure(cmd, "painel", [&] { panel.draw(cmd, frame); });
        unbind_targets(cmd), transition(cmd, {{finished, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}}), clock.end(cmd);
        return finished;
    }
    int check(const std::vector<std::string>&) override {
        int errors = 0;
        const auto expect = [&](bool ok, const char* what) { printf("%s %s\n", ok ? "certo:" : "ERRO:", what), errors += !ok; };
        const auto shoot = [&](bool visible) { panel.visible = visible; for (int i = 0; i < 6; i++) adjust(1 / 60.f), render(); return photo(); };
        const auto never = shoot(false);
        expect(!never.empty() && called == 0, "nunca aberto, os ajustes nem são chamados");
        const auto opened = shoot(true);
        const double open_ms = clock.total();
        expect(opened != never && called == 6, "aberto, aparece na foto");
        expect(shoot(true) == opened, "aberto e parado, a foto é sempre a mesma");
        const auto closed = shoot(false);
        expect(closed == never && called == 12, "fechado de novo, a foto volta a ser a de antes, ponto por ponto");
        expect(clock.total() < open_ms / 4, "e a placa não gasta com ele");
        panel.draw(nullptr, 0);                             // sem ter onde escrever: se fechado ele mandasse algo para a placa, cairia aqui
        fog = 3, sun = 2.5f, shoot(true);
        expect(panel.changed() == "sol = 2.5\nnévoa = 3\n", "diz o que mudou desde a partida");
        return errors;
    }

private:
    void say(const char* what, const std::string& now, std::string& before) { if (now != before) before = now, printf("%s%s\n", what, now.substr(0, now.find('\n')).c_str()); }
    RenderTarget* finished = nullptr;
    Panel panel;
    GpuClock clock;
    std::string search, changes, at;
    char where[64] = {};
    float elapsed = 0, sun = 1, fog = 1, first_y = 0;
    int called = 0;
    bool ready = false, was = false, told = false, writing = false;
};
int main(int argc, char** argv) {
    Options o;
    o.name = "atelie-panel", o.width = 800, o.height = 600;
    read_options(argc, argv, o);
    static PanelTest e;
    return run(argc, argv, e, o);
}
