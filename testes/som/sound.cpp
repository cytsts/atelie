// SPDX-License-Identifier: MIT
// O som, conferido pelo que sai dele, sem placa e sem ninguém ouvir: cada teste toca um tom feito por conta e mede o que se misturou.
//
// la.flac, la.mp3 e la.ogg são o mesmo tom de 440 Hz, nossos, feitos uma vez com:
//   ffmpeg -f lavfi -i "sine=frequency=440:sample_rate=44100:duration=0.5" -af volume=4 -ac 1 la.ogg
#include "atelie/sound.h"

#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <thread>

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static bool near_to(double a, double b, double slack) { return std::fabs(a - b) <= slack; }
static fs::path folder;

static std::vector<float> tone(double pitch, double seconds, int rate, float loud = .5f) {
    std::vector<float> s(size_t(seconds * rate + .5));
    for (size_t i = 0; i < s.size(); i++) s[i] = loud * float(std::sin(2 * std::numbers::pi * pitch * double(i) / rate));
    return s;
}
static std::string file(const std::string& name, const std::vector<float>& samples, int rate, int channels = 1) {
    const auto bytes = wav(samples, rate, channels);
    std::ofstream(folder / name, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    return (folder / name).string();
}

// O quanto há de um tom num trecho, e o que sobra quando ele é tirado: um estalo, uma falha ou um salto na emenda aparecem no resto.
struct Heard { double loud = 0, rest = 0; };
static Heard hear(const std::vector<float>& s, double pitch, double from, double to, int side = 0) {
    const size_t a = size_t(from * Sound::Rate), b = std::min(size_t(to * Sound::Rate), s.size() / 2);
    if (b <= a) return {};
    const double step = 2 * std::numbers::pi * pitch / Sound::Rate;
    std::complex<double> sum;
    for (size_t i = a; i < b; i++) sum += double(s[i * 2 + size_t(side)]) * std::polar(1., -step * double(i));
    sum *= 2. / double(b - a);
    Heard h{std::abs(sum), 0};
    for (size_t i = a; i < b; i++) h.rest = std::max(h.rest, std::fabs(double(s[i * 2 + size_t(side)]) - (sum * std::polar(1., step * double(i))).real()));
    return h;
}
static double peak(const std::vector<float>& s, double from, double to) {
    double most = 0;
    for (size_t i = size_t(from * Sound::Rate) * 2; i < std::min(s.size(), size_t(to * Sound::Rate) * 2); i++) most = std::max(most, std::fabs(double(s[i])));
    return most;
}

static void plays() {
    Sound sound(Output::Memory);
    const std::string la = file("la.wav", tone(440, 1, 48000), 48000);
    check(!sound.silent() && sound.size() == 0 && peak(sound.mix(.1), 0, .1) == 0, "sem nada tocando, é silêncio");
    const Voice v = sound.play(la);
    check(v && sound.error().empty() && sound.playing(v) && sound.size() == 1, "tocar devolve o número do som");
    const auto first = sound.mix(.5);
    check(first.size() == size_t(Sound::Rate) && near_to(hear(first, 440, 0, .5).loud, .5, .002) && near_to(hear(first, 440, 0, .5, 1).loud, .5, .002) && hear(first, 440, .001, .5).rest < .002, "sai igual ao do arquivo, dos dois lados");
    check(sound.playing(v), "no meio, ainda toca");
    const auto second = sound.mix(1);
    check(near_to(hear(second, 440, 0, .5).loud, .5, .002) && peak(second, .51, 1) == 0 && !sound.playing(v) && sound.size() == 0, "chega ao fim e para sozinho");
    const Voice other = sound.play(la, {.volume = .5f});
    check(other && other != v && !sound.playing(v) && near_to(hear(sound.mix(.2), 440, 0, .2).loud, .25, .002), "o volume do som vale, e o número do que acabou não volta");
    sound.stop(other, .2f);
    const auto fading = sound.mix(.4);
    check(near_to(hear(fading, 440, .09, .11).loud, .125, .02) && peak(fading, .21, .4) == 0 && !sound.playing(other), "parar some aos poucos, no tempo pedido");
    sound.stop(v), sound.volume(v, 1), sound.place(v, {});
    check(!sound.playing(v) && !sound.playing({}), "mexer num som que acabou não faz nada");
}

// O pedaço tem um número inteiro de ondas: repetido sem emenda, é um tom só, do começo ao fim. Um quadro a mais ou a menos já estraga.
static void repeats(const fs::path& samples) {
    for (const char* name : {"la.flac", "la.ogg"}) for (const Bus bus : {Bus::Effect, Bus::Ambience}) {
        Sound sound(Output::Memory);
        const Voice v = sound.play((samples / name).string(), {.bus = bus, .repeat = true});
        const Heard h = hear(sound.mix(5), 440, .01, 5);
        check(near_to(h.loud, .5, .03) && h.rest < .03 && sound.playing(v), std::string("repete sem emenda ") + name + (bus == Bus::Effect ? ", da memória" : ", do disco") + ": resto " + std::to_string(h.rest));
    }
    const std::string bit = file("volta.wav", tone(440, .1, 44100), 44100);
    for (const Bus bus : {Bus::Effect, Bus::Ambience}) {
        Sound sound(Output::Memory);
        const Voice v = sound.play(bit, {.bus = bus, .repeat = true});
        const Heard h = hear(sound.mix(5), 440, .01, 5);
        check(near_to(h.loud, .5, .005) && h.rest < .01 && sound.playing(v), std::string("repete sem emenda, ") + (bus == Bus::Effect ? "da memória" : "do disco") + ": resto " + std::to_string(h.rest));
    }
}

static void has_place() {
    Sound sound(Output::Memory);
    const std::string la = file("longe.wav", tone(440, 1, 48000), 48000);
    const auto sides = [&] { sound.mix(.1); const auto s = sound.mix(.1); return std::pair(hear(s, 440, 0, .1, 0).loud, hear(s, 440, 0, .1, 1).loud); };
    const Voice v = sound.play(la, {.repeat = true, .at = Vec3{5, 0, 0}, .near = 10, .far = 110});
    const auto right = sides();
    check(right.second > right.first * 2, "o que está à direita sai mais à direita");
    sound.place(v, {-5, 0, 0});
    const auto left = sides();
    check(near_to(left.first, right.second, .01) && near_to(left.second, right.first, .01), "levado para a esquerda, troca de lado");
    sound.listen({0, 0, 0}, {0, -1, 0});
    const auto turned = sides();
    check(near_to(turned.second, right.second, .01), "quem se vira ouve do outro lado");
    sound.listen({0, 0, 0});
    sound.place(v, {0, 10, 0});
    const double full = sides().first;
    sound.place(v, {0, 60, 0});
    const auto half = sides();
    check(full > .1 && near_to(half.first, full / 2, .01) && near_to(half.first, half.second, .01), "em frente, sai igual dos dois lados, e no meio do caminho entre perto e longe sai pela metade");
    sound.place(v, {0, 111, 0});
    check(sides().first < .001, "de longe, não se ouve");
    sound.listen({0, 101, 0});
    check(near_to(sides().first, full, .01), "e chegando perto, volta");
    sound.listen({NAN, 0, 0}), sound.listen({}, {0, 0, 1}), sound.place(v, {NAN, 0, 0});
    check(near_to(sides().first, full, .01), "lugar que não é número não muda nada");
}

// A prova de que a música é lida aos poucos: o fim do arquivo muda com ela já tocando, e o que se ouve é o novo.
static void long_music() {
    constexpr int Rate = 8000;
    const std::string path = file("longa.wav", tone(200, 60, Rate), Rate);
    Sound sound(Output::Memory);
    const Voice v = sound.play(path, {.bus = Bus::Music});
    check(bool(v), "a música longa começa: " + sound.error());
    const auto start = sound.mix(10);
    check(near_to(hear(start, 200, .01, 10).loud, .5, .005) && hear(start, 200, .01, 10).rest < .01, "e não falha de um pedaço lido para o outro: resto " + std::to_string(hear(start, 200, .01, 10).rest));
    const auto other = wav(tone(500, 30, Rate), Rate, 1);
    std::fstream(path, std::ios::binary | std::ios::in | std::ios::out).seekp(44 + 30 * Rate * 2).write(reinterpret_cast<const char*>(other.data() + 44), std::streamsize(other.size() - 44));
    const auto rest = sound.mix(49.5);
    check(near_to(hear(rest, 200, 0, 15).loud, .5, .005) && hear(rest, 500, 25, 49).loud > .45 && hear(rest, 200, 25, 49).loud < .01, "o fim ainda não tinha sido lido quando ela começou");
    check(sound.playing(v), "ela dura o que dura o arquivo");
    sound.mix(1);
    check(!sound.playing(v), "e acaba");

    const std::string brief = file("breve.wav", tone(440, .2, 48000), 48000);
    check(sound.load(brief) && sound.load(brief) && fs::remove(brief) && sound.play(brief) && near_to(hear(sound.mix(.1), 440, 0, .1).loud, .5, .005), "o efeito fica na memória: toca mesmo sem o arquivo");
}

static void volumes() {
    Sound sound(Output::Memory);
    constexpr std::array<std::pair<Bus, double>, 4> each{{{Bus::Music, 300}, {Bus::Ambience, 500}, {Bus::Jingle, 700}, {Bus::Effect, 1100}}};
    for (const auto& [bus, pitch] : each) check(bool(sound.play(file(std::to_string(int(pitch)) + ".wav", tone(pitch, 1, 48000, .2f), 48000), {.bus = bus, .repeat = true})), "toca em cada grupo");
    const auto levels = [&] { sound.mix(.1); const auto s = sound.mix(.1); std::array<double, 4> l; for (int i = 0; i < 4; i++) l[size_t(i)] = hear(s, each[size_t(i)].second, 0, .1).loud; return l; };
    const auto are = [&](std::array<double, 4> want) { const auto l = levels(); for (size_t i = 0; i < 4; i++) if (!near_to(l[i], .2 * want[i], .003)) return false; return true; };
    check(are({1, 1, 1, 1}) && sound.volume(Bus::Music) == 1, "os quatro juntos, inteiros");
    for (size_t i = 0; i < 4; i++) {
        std::array<double, 4> want{1, 1, 1, 1};
        want[i] = .25;
        sound.volume(each[i].first, .25f);
        check(are(want) && sound.volume(each[i].first) == .25f, "o volume de um grupo só mexe nele: " + std::to_string(i));
        sound.volume(each[i].first, 1);
    }
    sound.volume(Bus::Music, .5f), sound.person({1, .5f, 1, 1, 1});
    check(are({.25, 1, 1, 1}) && sound.volume(Bus::Music) == .5f, "o que a pessoa escolheu multiplica o do jogo, que não muda");
    sound.volume(Bus::Music, 1);
    check(are({.5, 1, 1, 1}), "e o jogo que muda o dele não passa por cima do dela");
    sound.person({1, 1, 1, 1, 1});
    sound.volume(Bus::Ambience, 0), sound.volume(Bus::All, .5f);
    check(are({.5, 0, .5, .5}) && sound.volume(Bus::Music) == 1, "o de tudo vale por cima dos outros");
    sound.volume(Bus::All, NAN);
    check(are({0, 0, 0, 0}) && sound.volume(Bus::All) == 0, "volume que não é número é mudo");
}

static void changes_music() {
    Sound sound(Output::Memory);
    const std::string one = file("um.wav", tone(300, 1, 48000), 48000), two = file("dois.wav", tone(700, 1, 48000), 48000);
    check(sound.music(one, 0), "a primeira música começa");
    check(near_to(hear(sound.mix(2.5), 300, .1, 2.5).loud, .5, .005), "e se repete");
    check(sound.music(two, 2) && sound.size() == 2, "a troca deixa as duas tocando");
    const auto change = sound.mix(3);
    const auto at = [&](double pitch, double when) { return hear(change, pitch, when - .02, when + .02).loud; };
    check(near_to(at(300, .5), .375, .02) && near_to(at(700, .5), .125, .02) && near_to(at(300, 1), .25, .02) && near_to(at(700, 1), .25, .02) && near_to(at(300, 1.5), .125, .02) && near_to(at(700, 1.5), .375, .02), "uma some enquanto a outra chega");
    check(peak(change, 0, 2) < .51 && near_to(at(700, 2.5), .5, .005) && at(300, 2.5) < .001 && sound.size() == 1, "sem salto, e no fim só fica a nova");
    check(sound.music(two, 1) && sound.size() == 1 && near_to(hear(sound.mix(.5), 700, 0, .5).loud, .5, .005), "pedir a que já toca não recomeça");
    check(!sound.music((folder / "nao-ha.wav").string()) && has(sound.error(), "não achei") && near_to(hear(sound.mix(.5), 700, 0, .5).loud, .5, .005), "a que não existe não tira a que toca");
    check(sound.music("", .5f) && peak(sound.mix(1), .55, 1) == 0 && sound.size() == 0, "caminho vazio só tira a música");
    check(sound.music(two, 0) && near_to(hear(sound.mix(.2), 700, .05, .2).loud, .5, .005), "e ela pode voltar");
}

static void formats(const fs::path& samples) {
    for (const char* name : {"la.flac", "la.mp3", "la.ogg"}) for (const Bus bus : {Bus::Effect, Bus::Music}) {
        Sound sound(Output::Memory);
        const Voice v = sound.play((samples / name).string(), {.bus = bus});
        const auto s = sound.mix(1);
        check(v && near_to(hear(s, 440, .1, .4).loud, .5, .03) && hear(s, 440, .1, .4).rest < .03 && peak(s, .6, 1) == 0, std::string("lê ") + name + (bus == Bus::Music ? " aos poucos" : "") + ": " + sound.error());
    }
}

// Metade do arquivo: toca o que há, acaba, e repetido segue. Só com o começo, recusa ou fica mudo, e nunca trava.
static void cut(const fs::path& samples) {
    file("la.wav", tone(440, .5, 44100), 44100);
    for (const char* name : {"la.wav", "la.flac", "la.mp3", "la.ogg"}) for (const Bus bus : {Bus::Effect, Bus::Music}) {
        const fs::path whole = (name == std::string("la.wav") ? folder : samples) / name, half = folder / (std::string("metade-") + name);
        const std::string what = name + std::string(bus == Bus::Music ? ", do disco" : ", na memória");
        fs::copy_file(whole, half, fs::copy_options::overwrite_existing);
        // O Ogg e o FLAC gastam boa parte do arquivo antes do som: deles sai menos.
        fs::resize_file(half, has(name, "ogg") ? fs::file_size(whole) - 200 : fs::file_size(whole) * (has(name, "flac") ? 3 : 2) / 4);
        Sound sound(Output::Memory);
        const Voice v = sound.play(half.string(), {.bus = bus});
        const auto s = sound.mix(1);
        check(v && peak(s, .05, .15) > .4 && peak(s, .48, 1) == 0 && !sound.playing(v), "cortado, toca o que há e acaba: " + what + ": " + sound.error());
        const Voice again = sound.play(half.string(), {.bus = bus, .repeat = true});
        check(again && peak(sound.mix(3), 2.5, 3) > .4 && sound.playing(again), "e repetido, segue: " + what);
        for (const size_t size : {size_t(0), size_t(20), size_t(44), size_t(100)}) {
            const fs::path stub = folder / ("toco-" + std::to_string(size) + name);
            fs::copy_file(whole, stub), fs::resize_file(stub, size);
            Sound other(Output::Memory);
            const Voice w = other.play(stub.string(), {.bus = bus, .repeat = true});
            check(w ? peak(other.mix(.5), .1, .5) < .51 : !other.error().empty(), "só o começo não trava: " + what);
            fs::remove(stub);
        }
    }
}

static void fails() {
    Sound sound(Output::Memory, 2);
    std::ofstream(folder / "texto.wav") << "isto não é som, e é comprido o bastante para alguém tentar ler como se fosse um cabeçalho de arquivo";
    for (const Bus bus : {Bus::Effect, Bus::Music}) {
        check(!sound.play((folder / "nao-ha.ogg").string(), {.bus = bus}) && has(sound.error(), "não achei") && has(sound.error(), "nao-ha.ogg"), "arquivo que não há é recusado, com o nome");
        const Voice v = sound.play((folder / "texto.wav").string(), {.bus = bus});
        check(!v && has(sound.error(), "não é um WAV"), "o que não é som também: " + sound.error());
    }
    const std::string la = file("cheio.wav", tone(440, .2, 48000), 48000);
    check(!sound.play(la, {.at = Vec3{0, NAN, 0}}) && has(sound.error(), "não é um número"), "lugar que não é número é recusado");
    check(sound.play(la) && sound.error().empty() && sound.play(la) && !sound.play(la) && sound.error().empty() && sound.size() == 2, "cheio, o som a mais não toca, e não é erro");
    sound.mix(.5);
    check(bool(sound.play(la)), "quando um acaba, cabe outro");
}

// Cheio, a música ainda troca: o lugar dela é só dela. E trocar sem parar não junta músicas.
static void full() {
    Sound sound(Output::Memory, 3);
    const std::string la = file("cheio.wav", tone(440, 1, 48000, .1f), 48000);
    while (sound.play(la, {.repeat = true})) {}
    check(sound.size() == 3 && sound.music(file("um.wav", tone(300, 1, 48000), 48000), 0) && sound.error().empty(), "cheio, a música começa");
    check(sound.music(file("dois.wav", tone(700, 1, 48000), 48000), .5f) && sound.size() == 5, "e troca");
    sound.mix(.6);
    const auto s = sound.mix(.1);
    check(near_to(hear(s, 700, 0, .1).loud, .5, .01) && hear(s, 300, 0, .1).loud < .001 && sound.size() == 4, "só a nova fica");
    check(!sound.play(la) && sound.error().empty(), "e os outros continuam sem lugar");
    check(!sound.music((folder / "nao-ha.wav").string()) && has(sound.error(), "não achei"), "se a música não dá, o motivo vem, mesmo cheio");
    for (int i = 0; i < 50; i++) check(sound.music((folder / (i % 2 ? "dois.wav" : "um.wav")).string(), 60), "troca de novo");
    check(sound.size() == 7, "das que somem, só ficam as últimas: " + std::to_string(sound.size()));
}

static void all_stop() {
    Sound sound(Output::Memory, 2);
    const std::string la = file("cena.wav", tone(440, 1, 48000), 48000), song = file("tema.wav", tone(300, 1, 48000), 48000);
    const Volumes before = sound.volumes();
    sound.volume(Bus::Music, .5f);
    const Volumes game = sound.volumes();
    check(before == Volumes{1, 1, 1, 1, 1} && game == Volumes{1, .5f, 1, 1, 1}, "os volumes saem todos juntos, na ordem dos grupos");
    for (int scene = 0; scene < 5; scene++) {
        const Voice a = sound.play(la, {.repeat = true}), b = sound.play(la, {.bus = Bus::Ambience, .repeat = true});
        check(a && b && sound.music(song, 0), "a cena nova tem todos os lugares, sem esperar");
        sound.stop_all();
    }
    check(sound.size() == 6, "e as que já tinham calado não se juntam: " + std::to_string(sound.size()));
    check(peak(sound.mix(.2), .03, .2) == 0 && sound.size() == 0, "calar tudo cala também a música");
    check(sound.music(song, 0) && near_to(hear(sound.mix(.2), 300, .05, .2).loud, .25, .005), "e a mesma música pode recomeçar");
    sound.volume(Bus::All, 0), sound.volume(Bus::Music, 3), sound.volumes(game);
    sound.mix(.1);
    check(sound.volumes() == game && near_to(hear(sound.mix(.2), 300, 0, .2).loud, .25, .005), "os volumes voltam ao que eram, e se ouve");
    sound.play(la, {.repeat = true}), sound.mix(.1), sound.stop_all(.02f, false), sound.mix(.1);
    const auto kept = sound.mix(.2);
    check(near_to(hear(kept, 300, 0, .2).loud, .25, .005) && hear(kept, 440, 0, .2).loud < .001 && sound.size() == 1, "ou calar tudo, menos a música, que nem recomeça");
    sound.stop_all(.4f);
    const auto fading = sound.mix(.5);
    check(near_to(hear(fading, 300, .19, .21).loud, .125, .02) && peak(fading, .41, .5) == 0, "ou some aos poucos");

    // No alto da onda, onde um corte seco é o maior salto que há.
    const Voice last = sound.play(file("salto.wav", tone(300, 1, 48000), 48000), {.repeat = true});
    sound.mix(.2), sound.stop_all(.4f);
    const auto a = sound.mix(.2 + 40. / Sound::Rate);
    sound.stop_all();
    const auto b = sound.mix(.1);
    check(last && std::fabs(a[a.size() - 2]) > .2 && std::fabs(a[a.size() - 2] - b[0]) < .02 && peak(b, .03, .1) == 0, "calar de novo apressa quem ainda sumia, e não o corta seco");
    sound.play(la, {.repeat = true}), sound.mix(.1), sound.stop_all(), sound.stop_all(3);
    check(peak(sound.mix(.1), .03, .1) == 0, "nem o faz durar mais");
}

static void stop_twice() {
    Sound sound(Output::Memory);
    const Voice v = sound.play(file("duas.wav", tone(440, 1, 48000), 48000), {.repeat = true});
    sound.stop(v), sound.mix(.1);
    check(!sound.playing(v), "parou");
    sound.stop(v, 3);
    check(!sound.playing(v) && peak(sound.mix(.1), 0, .1) == 0 && sound.size() == 0, "parar de novo não o traz de volta");
}

// O que está na memória não se lê de novo: por isso, apagado o arquivo, só acha o outro nome quem souber que é o mesmo.
static void one_name() {
    Sound sound(Output::Memory);
    const std::string la = file("nome.wav", tone(440, 1, 48000), 48000);
    fs::create_symlink("nome.wav", folder / "atalho.wav");
    check(sound.load(la) && sound.load((folder / "atalho.wav").string()), "guarda");
    std::ofstream(la) << "já não é som";
    for (const char* other : {"./nome.wav", ".//nome.wav", "../sons/nome.wav", "atalho.wav"}) check(bool(sound.play((folder / other).string())), std::string("é o mesmo arquivo: ") + other + ": " + sound.error());
    const std::string song = file("nome2.wav", tone(300, 1, 48000), 48000);
    const size_t before = sound.size();
    check(sound.music(song, 0) && sound.music((folder / "./nome2.wav").string(), 0) && sound.size() == before + 1, "e a mesma música, com outro nome, não recomeça");
}

// Sem placa: nenhum dos dois jeitos de chegar a ela encontra por onde, e o som anda sozinho no tempo certo. Nada se ouve.
static void no_card() {
    setenv("PULSE_SERVER", "unix:/nao-ha", 1), setenv("ALSA_CONFIG_PATH", "/dev/null", 1), setenv("JACK_NO_START_SERVER", "1", 1), setenv("JACK_DEFAULT_SERVER", "nao-ha", 1);
    Sound sound;
    check(sound.silent(), "sem placa de som, ele avisa");
    if (!sound.silent()) return;                            // achou uma: não se toca nada nela
    const Voice v = sound.play(file("curto.wav", tone(440, .1, 48000), 48000));
    check(v && sound.music(file("fundo.wav", tone(300, 3, 48000), 48000)) && sound.mix(1).empty(), "e tudo funciona igual");
    for (int i = 0; i < 500 && sound.playing(v); i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    check(!sound.playing(v) && sound.size() == 1, "o som acaba, e o jogo que o espera segue");
}

static void writes() {
    const std::vector<uint8_t> want{'R', 'I', 'F', 'F', 44, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0, 0x80, 0xBB, 0, 0, 0, 0xEE, 2, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a', 8, 0, 0, 0, 0, 0, 0xFF, 0x7F, 0xFF, 0x7F, 1, 0x80};
    const std::vector<float> samples{0, 1, 3, -9};
    check(wav(samples) == want, "o .wav sai byte a byte como se espera, e o que passa de 1 fica em 1");
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    folder = fs::path(argv[2]) / "sons";
    fs::remove_all(folder), fs::create_directories(folder);
    plays(), repeats(argv[1]), has_place(), long_music(), volumes(), changes_music(), formats(argv[1]), cut(argv[1]), fails(), full(), all_stop(), stop_twice(), one_name(), no_card(), writes();
    fs::remove_all(folder);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
