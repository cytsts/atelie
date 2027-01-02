// SPDX-License-Identifier: MIT
// Os três níveis de qualidade. O jogo tem de ficar bonito em `Phone`, e os outros só acrescentam. Todo efeito diz a partir de que nível
// aparece, e o que muda de tamanho com o nível diz os três valores: faltou um, não compila. Guia em docs/qualidade.md.
#pragma once
#include <string>
#include <utility>

namespace atelie {
enum class Level { Phone, Medium, High };
const char* name_of(Level);                                 // celular, médio e alto
bool read_level(const std::string&, Level&);                // com ou sem acento; falso, e nada muda, se não for um dos três

// Um passe do desenho, do nível em que ele entra para cima. `GpuClock::measure` só o faz onde ele cabe, e mede quanto leva.
struct Effect {
    constexpr Effect(const char* its_name, Level lowest) : name(its_name), from(lowest) {}
    const char* name;                                       // tem de durar: é o que aparece nos tempos
    Level from;
};
// Um valor para cada nível: tamanho de sombra, quanto capim, até onde se vê.
template <class T> struct PerLevel {
    constexpr PerLevel(T on_phone, T on_medium, T on_high) : phone(std::move(on_phone)), medium(std::move(on_medium)), high(std::move(on_high)) {}
    constexpr const T& at(Level l) const { return l == Level::Phone ? phone : l == Level::Medium ? medium : high; }
    T phone, medium, high;
};
// O que o motor segura em cada nível.
struct Limits {
    constexpr Limits(int most_frames, float scene_size) : frames(most_frames), scene(scene_size) {}
    int frames;                                             // o teto de quadros por segundo: poupa bateria, e o celular não esquenta
    float scene;                                            // de .25 a 1: a cena é desenhada nesta parte da tela, em cada lado, e ampliada. O que `Program::draw_on_top` desenha não muda
};

class Quality {
public:
    Level level = Level::High;                              // só para ler: quem troca é `Program::set_level`
    PerLevel<Limits> limits{{60, 1}, {60, 1}, {240, 1}};  // de partida, a cena é do tamanho da tela. Quem desenha 3D pede a menor em `open`, como as cenas de prova

    bool has(const Effect& e) const { return level >= e.from; }
    template <class T> const T& pick(const PerLevel<T>& values) const { return values.at(level); }
    std::string wrong() const;                              // por que os limites não servem; vazio se servem
    double rest(double now);                                // segundos a esperar, no fim de um quadro, para não passar do teto

private:
    double due = 0;
};
}  // namespace atelie
