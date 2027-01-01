// SPDX-License-Identifier: MIT
// Som: tocar, repetir, pôr num lugar do mundo e trocar de música. O jogo só fala com isto; quem mistura fica escondido e se pode trocar. O guia é docs/som.md.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "atelie/base.h"

namespace atelie {

enum class Output { Speaker, Memory };                      // a placa de som; ou a memória, para teste e para gravar: nada se ouve
enum class Bus { All, Music, Ambience, Jingle, Effect };    // cada um com o seu volume; All fica por cima dos outros
using Volumes = std::array<float, 5>;                       // o de cada um, na ordem de Bus

struct Voice {                                              // o número de um som tocando. O de um que acabou nunca vale para outro
    uint64_t id = 0;
    explicit operator bool() const { return id != 0; }
    auto operator<=>(const Voice&) const = default;
};

struct Play {
    Bus bus = Bus::Effect;                                  // Music e Ambience são lidos do disco aos poucos; os outros ficam na memória
    bool repeat = false;
    float volume = 1;                                       // de 0 a 4; 1 é como está no arquivo
    std::optional<Vec3> at = {};                            // onde está no mundo, em metros; sem isto, toca igual dos dois lados
    float near = 1, far = 50;                               // inteiro até `near`, e some em linha reta até `far`
    float fade = 0;                                         // segundos para chegar ao volume
};

// Lê WAV, FLAC, MP3 e Ogg Vorbis. Use sempre da mesma linha de execução.
class Sound {
public:
    static constexpr int Rate = 48000;                      // quadros por segundo de mix(); cada quadro tem o lado esquerdo e o direito

    explicit Sound(Output output = Output::Speaker, size_t most = 256);  // `most` sons ao mesmo tempo, fora a música
    ~Sound();
    Sound(const Sound&) = delete;
    Sound& operator=(const Sound&) = delete;

    bool silent() const;                                    // pediu a placa de som e não há: tudo funciona igual, só não se ouve
    const std::string& error() const;                       // por que o último play, load ou music não deu; vazio se deu, ou se só não cabia mais um

    bool load(const std::string& path);                     // põe na memória antes da hora, para o primeiro play não esperar o disco
    Voice play(const std::string& path, const Play& how = {});
    void stop(Voice v, float seconds = .02f);               // some nesse tempo; o de sempre é curto, e só evita o estalo
    void stop_all(float seconds = .02f, bool song = true);  // cala tudo, e com `song` também a música da vez: ao trocar de cena ou parar. Os lugares ficam livres na hora
    bool playing(Voice v) const;
    size_t size() const;                                    // quantos estão tocando
    void volume(Voice v, float volume);
    void place(Voice v, Vec3 at);                           // só para o que nasceu com lugar

    // A música da vez: a de antes some enquanto esta chega. A mesma continua de onde está; caminho vazio só tira a que toca.
    // O lugar dela é só dela: toca mesmo com o resto cheio. Se não der, error() sempre diz por quê.
    bool music(const std::string& path, float seconds = 2);

    void volume(Bus b, float volume);                       // de 0 a 4, e vale para o que já toca
    float volume(Bus b) const;
    Volumes volumes() const;                                // para guardar antes de uma cena, e devolver depois
    void volumes(const Volumes& all);
    void person(const Volumes& all);                        // o que a pessoa escolheu nas opções: multiplica o do jogo, que continua sendo o que volume() diz
    void listen(Vec3 at, Vec3 front = {0, 1, 0}, Vec3 up = {0, 0, 1});  // de onde se ouve: quase sempre, a câmera

    void hold(bool on);                                     // tudo se cala onde está, e depois segue dali: para o jogo parado pelo depurador. Em Memory não há o que parar: quem anda o som é mix()
    std::vector<float> mix(double seconds);                 // só em Memory: anda esse tempo e devolve o que se ouviria

private:
    struct Inner;
    std::unique_ptr<Inner> inner;
};

// O arquivo .wav com essas amostras, de 16 bits. O que passa de 1 fica em 1.
std::vector<uint8_t> wav(std::span<const float> samples, int rate = Sound::Rate, int channels = 2);

}  // namespace atelie
