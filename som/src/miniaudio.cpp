// SPDX-License-Identifier: MIT
// O único arquivo que conhece o miniaudio e o stb_vorbis. Para trocar de biblioteca, escreve-se outro como este.
#include "atelie/sound.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>                                     // antes, para o miniaudio saber que pode ler Ogg
#define MA_API static                                       // nenhum nome dele aparece para fora
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

namespace atelie {
namespace {
constexpr ma_uint32 Chunk = Sound::Rate / 100;              // de quanto em quanto mix() anda: bem menos que o pedaço de um segundo que se lê adiante
constexpr int Buses = 5;
struct Playing { ma_sound sound; bool placed = false; };    // o miniaudio guarda o endereço: não pode mudar de lugar

float between(float v, float low, float high) { return v >= low ? std::min(v, high) : low; }  // o que não é número vira o menor
ma_uint64 milliseconds(float seconds) { return ma_uint64(between(seconds, 0, 3600) * 1000); }
bool real(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool streamed(Bus b) { return b == Bus::Music || b == Bus::Ambience; }

std::string reason(const std::string& path, ma_result r) {
    if (r == MA_DOES_NOT_EXIST) return "não achei " + path;
    if (r == MA_ERROR || r == MA_INVALID_FILE || r == MA_NO_BACKEND || r == MA_INVALID_DATA || r == MA_FORMAT_NOT_SUPPORTED || r == MA_AT_END) return path + " não é um WAV, FLAC, MP3 ou Ogg Vorbis que se possa ler";
    return "não consegui abrir " + path + ": " + ma_result_description(r);
}
}  // namespace

struct Sound::Inner {
    Output output;
    size_t most;
    ma_resource_manager files;
    ma_engine engine;
    std::array<ma_sound_group, Buses> buses;
    std::array<float, Buses> volumes{1, 1, 1, 1, 1};
    std::map<uint64_t, std::unique_ptr<Playing>> voices;
    std::map<std::string, bool> kept;                       // os que já estão na memória
    uint64_t last = 0;
    Voice song;
    std::string song_path, wrong;

    void fail(const char* what, ma_result r) { throw std::runtime_error(std::string(what) + ": " + ma_result_description(r)); }
    Inner(Output o, size_t m) : output(o), most(m) {
        ma_resource_manager_config reading = ma_resource_manager_config_init();
        reading.decodedFormat = ma_format_f32;
        reading.decodedSampleRate = 0;                      // como veio: acertar aqui recomeçaria a conta a cada volta, e a emenda se ouviria
        if (o == Output::Memory) reading.flags |= MA_RESOURCE_MANAGER_FLAG_NO_THREADING, reading.jobThreadCount = 0;  // quem lê é mix(), e o resultado é sempre o mesmo
        if (const ma_result r = ma_resource_manager_init(&reading, &files); r != MA_SUCCESS) fail("som: não consegui preparar a leitura", r);
        ma_engine_config config = ma_engine_config_init();
        config.pResourceManager = &files;
        config.channels = 2;
        if (o == Output::Memory) config.noDevice = MA_TRUE, config.sampleRate = Rate;
        ma_result r = ma_engine_init(&config, &engine);     // sem placa de som, o próprio miniaudio cai numa de mentira, que anda no tempo certo
        if (r != MA_SUCCESS) { ma_resource_manager_uninit(&files); fail("som: não consegui começar", r); }
        for (int i = 0; i < Buses; i++) {
            ma_sound_group_config bus = ma_sound_group_config_init_2(&engine);
            bus.flags = MA_SOUND_FLAG_NO_SPATIALIZATION | MA_SOUND_FLAG_NO_PITCH;
            bus.pInitialAttachment = i ? &buses[0] : nullptr;
            bus.volumeSmoothTimeInPCMFrames = ma_engine_get_sample_rate(&engine) / 100;  // mexer no volume não estala
            if (r = ma_sound_group_init_ex(&engine, &bus, &buses[i]); r == MA_SUCCESS) continue;
            while (i--) ma_sound_group_uninit(&buses[i]);
            ma_engine_uninit(&engine), ma_resource_manager_uninit(&files);
            fail("som: não consegui criar os grupos", r);
        }
    }
    ~Inner() {
        for (auto& [id, v] : voices) ma_sound_uninit(&v->sound);
        for (int i = Buses; i--;) ma_sound_group_uninit(&buses[i]);
        ma_engine_uninit(&engine), ma_resource_manager_uninit(&files);
    }
    Playing* find(Voice v) const { const auto i = voices.find(v.id); return i == voices.end() ? nullptr : i->second.get(); }
    static bool alive(const Playing& p) { return ma_sound_is_playing(&p.sound) && !ma_sound_at_end(&p.sound); }
    void sweep() { std::erase_if(voices, [](auto& v) { if (alive(*v.second)) return false; ma_sound_uninit(&v.second->sound); return true; }); }
};

Sound::Sound(Output output, size_t most) : inner(std::make_unique<Inner>(output, most)) {}
Sound::~Sound() = default;

bool Sound::silent() const { const ma_device* d = ma_engine_get_device(&inner->engine); return d && d->pContext->backend == ma_backend_null; }
const std::string& Sound::error() const { return inner->wrong; }

bool Sound::load(const std::string& path) {
    inner->wrong.clear();
    if (inner->kept.contains(path)) return true;
    if (const ma_result r = ma_resource_manager_register_file(&inner->files, path.c_str(), MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_DECODE); r != MA_SUCCESS) return inner->wrong = reason(path, r), false;
    return inner->kept[path] = true;
}

Voice Sound::play(const std::string& path, const Play& how) {
    inner->wrong.clear();
    if (how.at && !real(*how.at)) return inner->wrong = path + ": o lugar do som não é um número", Voice{};
    inner->sweep();
    if (inner->voices.size() >= inner->most) return {};
    const bool disk = streamed(how.bus);
    if (!disk && !load(path)) return {};
    ma_sound_config config = ma_sound_config_init_2(&inner->engine);
    config.pFilePath = path.c_str();
    config.pInitialAttachment = &inner->buses[size_t(how.bus)];
    config.flags = (disk ? MA_SOUND_FLAG_STREAM : MA_SOUND_FLAG_DECODE) | (how.at ? 0 : MA_SOUND_FLAG_NO_SPATIALIZATION);
    config.isLooping = how.repeat;
    auto p = std::make_unique<Playing>();
    if (const ma_result r = ma_sound_init_ex(&inner->engine, &config, &p->sound); r != MA_SUCCESS) return inner->wrong = reason(path, r), Voice{};
    ma_sound_set_volume(&p->sound, between(how.volume, 0, 4));
    if (how.at) {
        p->placed = true;
        const float near = between(how.near, .01f, 1e6f);
        ma_sound_set_position(&p->sound, how.at->x, how.at->y, how.at->z);
        ma_sound_set_attenuation_model(&p->sound, ma_attenuation_model_linear);
        ma_sound_set_min_distance(&p->sound, near);
        ma_sound_set_max_distance(&p->sound, std::max(near * 1.001f, between(how.far, 0, 1e7f)));
    }
    if (how.fade > 0) ma_sound_set_fade_in_milliseconds(&p->sound, 0, 1, milliseconds(how.fade));
    if (const ma_result r = ma_sound_start(&p->sound); r != MA_SUCCESS) { ma_sound_uninit(&p->sound); return inner->wrong = reason(path, r), Voice{}; }
    inner->voices.emplace(++inner->last, std::move(p));
    return {inner->last};
}

void Sound::stop(Voice v, float seconds) { if (Playing* p = inner->find(v)) ma_sound_stop_with_fade_in_milliseconds(&p->sound, milliseconds(seconds)); }
bool Sound::playing(Voice v) const { const Playing* p = inner->find(v); return p && Inner::alive(*p); }
size_t Sound::size() const { inner->sweep(); return inner->voices.size(); }
void Sound::volume(Voice v, float volume) { if (Playing* p = inner->find(v)) ma_sound_set_volume(&p->sound, between(volume, 0, 4)); }
void Sound::place(Voice v, Vec3 at) { if (Playing* p = inner->find(v); p && p->placed && real(at)) ma_sound_set_position(&p->sound, at.x, at.y, at.z); }

bool Sound::music(const std::string& path, float seconds) {
    inner->wrong.clear();
    if (path == inner->song_path && (path.empty() || playing(inner->song))) return true;
    Voice next;
    if (!path.empty() && !(next = play(path, {.bus = Bus::Music, .repeat = true, .fade = seconds}))) return false;  // a que tocava continua
    stop(inner->song, std::max(seconds, .02f));
    inner->song = next, inner->song_path = path;
    return true;
}

void Sound::volume(Bus b, float volume) { ma_sound_group_set_volume(&inner->buses[size_t(b)], inner->volumes[size_t(b)] = between(volume, 0, 4)); }
float Sound::volume(Bus b) const { return inner->volumes[size_t(b)]; }

void Sound::listen(Vec3 at, Vec3 front, Vec3 up) {
    if (!real(at) || !real(front) || !real(up) || !(length(cross(front, up)) > 0)) return;  // olhar na direção de cima não tem lado direito
    ma_engine_listener_set_position(&inner->engine, 0, at.x, at.y, at.z);
    ma_engine_listener_set_direction(&inner->engine, 0, front.x, front.y, front.z);
    ma_engine_listener_set_world_up(&inner->engine, 0, up.x, up.y, up.z);
}

std::vector<float> Sound::mix(double seconds) {
    std::vector<float> heard;
    if (inner->output != Output::Memory || !(seconds > 0)) return heard;
    const size_t frames = size_t(std::llround(seconds * Rate));
    heard.resize(frames * 2);
    for (size_t done = 0; done < frames;) {
        while (ma_resource_manager_process_next_job(&inner->files) == MA_SUCCESS) {}  // lê do disco o próximo pedaço de quem precisa
        ma_uint64 got = 0;
        if (ma_engine_read_pcm_frames(&inner->engine, heard.data() + done * 2, std::min<ma_uint64>(Chunk, frames - done), &got) != MA_SUCCESS || !got) break;
        done += size_t(got);
    }
    return heard;
}

std::vector<uint8_t> wav(std::span<const float> samples, int rate, int channels) {
    std::vector<uint8_t> out;
    const auto put = [&](uint32_t v, int bytes) { for (int i = 0; i < bytes; i++) out.push_back(uint8_t(v >> (8 * i))); };
    const auto name = [&](const char* four) { out.insert(out.end(), four, four + 4); };
    const uint32_t size = uint32_t(samples.size() * 2);
    out.reserve(44 + size);
    name("RIFF"), put(36 + size, 4), name("WAVE");
    name("fmt "), put(16, 4), put(1, 2), put(uint32_t(channels), 2), put(uint32_t(rate), 4), put(uint32_t(rate * channels * 2), 4), put(uint32_t(channels * 2), 2), put(16, 2);
    name("data"), put(size, 4);
    for (const float s : samples) put(uint32_t(std::lround(between(s, -1, 1) * 32767)), 2);
    return out;
}
}  // namespace atelie

#undef STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>                                     // no fim, porque deixa macros de uma letra só
