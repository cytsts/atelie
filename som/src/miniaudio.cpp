// SPDX-License-Identifier: MIT
// O único arquivo que conhece o miniaudio e o stb_vorbis. Para trocar de biblioteca, escreve-se outro como este.
#include "atelie/sound.h"
#include "ogg.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <new>
#include <tuple>
#include <utility>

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
constexpr int Buses = int(std::tuple_size_v<Volumes>);
enum class Seat { Common, Music, Leaving };                 // só os comuns contam no teto: a música tem lugar próprio, e o que stop_all() calou já não é de ninguém
constexpr int Songs = 4;                                    // a da vez e as que ainda somem. Mais que isso, a mais antiga é cortada
struct Playing { ma_sound sound; bool placed = false; Seat seat = Seat::Common; ma_uint64 until = 0; };  // o miniaudio guarda o endereço: não pode mudar de lugar

constexpr size_t Most = size_t(64) << 20;                   // bytes que a leitura reserva de uma vez só. Um arquivo pode mentir, e nenhum pedaço honesto de som chega a isso
void* take(size_t size, void*) { return size <= Most ? std::malloc(size) : nullptr; }
void* grow(void* old, size_t size, void*) { return size <= Most ? std::realloc(old, size) : nullptr; }
void give(void* old, void*) { std::free(old); }

// Todo arquivo se abre por aqui. Do Ogg, o miniaudio e o stb_vorbis veem `head` no lugar do começo, e depois o arquivo a partir de `rest`. Nos outros,
// `head` é vazio e nada muda. Quem confere e quem lê usam o mesmo arquivo aberto.
constexpr size_t OggFirst = size_t(64) << 10, OggMost = size_t(16) << 20;  // quanto se lê para achar o fim do cabeçalho, dobrando, e até onde se procura
struct File { ma_vfs_file real = nullptr; std::vector<uint8_t> head; ma_int64 rest = 0, at = 0; };
struct Disk { ma_vfs_callbacks calls{}; ma_default_vfs real{}; };  // `calls` vem primeiro: é por ele que o miniaudio o conhece

ma_result close_file(ma_vfs* vfs, ma_vfs_file file) {
    const std::unique_ptr<File> f(static_cast<File*>(file));
    return ma_default_vfs_close(&static_cast<Disk*>(vfs)->real, f->real);
}
ma_result seek_file(ma_vfs* vfs, ma_vfs_file file, ma_int64 offset, ma_seek_origin origin) {
    File& f = *static_cast<File*>(file);
    ma_vfs* disk = &static_cast<Disk*>(vfs)->real;
    const ma_int64 head = ma_int64(f.head.size());
    if (origin == ma_seek_origin_current) offset += f.at;
    if (origin == ma_seek_origin_end) {
        ma_file_info info;
        if (const ma_result r = ma_default_vfs_info(disk, f.real, &info); r != MA_SUCCESS) return r;
        offset += ma_int64(info.sizeInBytes) - f.rest + head;
    }
    if (offset < 0) return MA_BAD_SEEK;
    const ma_result r = ma_default_vfs_seek(disk, f.real, f.rest + std::max<ma_int64>(0, offset - head), ma_seek_origin_start);
    if (r == MA_SUCCESS) f.at = offset;
    return r;
}
ma_result read_file(ma_vfs* vfs, ma_vfs_file file, void* to, size_t size, size_t* got) {
    File& f = *static_cast<File*>(file);
    size_t done = 0, more = 0;
    if (f.at < ma_int64(f.head.size())) {
        done = std::min(size, f.head.size() - size_t(f.at));
        std::copy_n(f.head.begin() + std::ptrdiff_t(f.at), done, static_cast<uint8_t*>(to));
    }
    const ma_result r = done == size ? MA_SUCCESS : ma_default_vfs_read(&static_cast<Disk*>(vfs)->real, f.real, static_cast<uint8_t*>(to) + done, size - done, &more);
    f.at += ma_int64(done + more);
    if (got) *got = done + more;
    return r == MA_AT_END && done ? MA_SUCCESS : r;
}
ma_result tell_file(ma_vfs*, ma_vfs_file file, ma_int64* at) { *at = static_cast<File*>(file)->at; return MA_SUCCESS; }
ma_result info_file(ma_vfs* vfs, ma_vfs_file file, ma_file_info* info) {
    const File& f = *static_cast<File*>(file);
    const ma_result r = ma_default_vfs_info(&static_cast<Disk*>(vfs)->real, f.real, info);
    if (r == MA_SUCCESS) info->sizeInBytes = ma_uint64(ma_int64(info->sizeInBytes) - f.rest + ma_int64(f.head.size()));
    return r;
}
// Põe em `head` o que os leitores veem no lugar do começo de um Ogg, e em `rest` onde o arquivo continua.
ma_result find_start(ma_vfs* disk, File& f) {
    std::vector<uint8_t> start;
    const auto more = [&](size_t size) {                    // lê até o tamanho que se quer; diz se o arquivo chega lá
        const size_t had = start.size();
        size_t got = 0;
        start.resize(size), ma_default_vfs_read(disk, f.real, start.data() + had, size - had, &got), start.resize(had + got);
        return start.size() == size;
    };
    if (!more(4) || !std::equal(start.begin(), start.end(), "OggS")) return MA_SUCCESS;
    OggStart ogg;
    for (size_t size = OggFirst;; size *= 2) {
        const bool full = more(size);
        ogg = ogg_start(start);
        if (ogg.said != Ogg::Cut || !full || size >= OggMost) break;
    }
    if (ogg.said != Ogg::Fits) return ogg.said == Ogg::Cut && start.size() == OggMost ? MA_TOO_BIG : MA_INVALID_FILE;
    f.head = std::move(ogg.head), f.rest = ma_int64(ogg.rest);
    return MA_SUCCESS;
}
ma_result open_file(ma_vfs* vfs, const char* path, ma_uint32 mode, ma_vfs_file* file) {
    ma_vfs* disk = &static_cast<Disk*>(vfs)->real;
    std::unique_ptr<File> f(new (std::nothrow) File);
    if (!f) return MA_OUT_OF_MEMORY;
    ma_result r = ma_default_vfs_open(disk, path, mode, &f->real);
    if (r != MA_SUCCESS) return r;
    try { r = find_start(disk, *f); } catch (const std::bad_alloc&) { r = MA_OUT_OF_MEMORY; }  // quem chama é C, e exceção não pode passar por ele
    if (r == MA_SUCCESS) r = ma_default_vfs_seek(disk, f->real, f->rest, ma_seek_origin_start);
    if (r != MA_SUCCESS) return ma_default_vfs_close(disk, f->real), r;
    *file = f.release();
    return MA_SUCCESS;
}

float between(float v, float low, float high) { return v >= low ? std::min(v, high) : low; }  // o que não é número vira o menor
ma_uint64 milliseconds(float seconds) { return ma_uint64(between(seconds, 0, 3600) * 1000); }
bool real(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
// O mesmo arquivo com um nome só: ./a.wav, b/../a.wav e um atalho para ele são a.wav.
std::string one_name(const std::string& path) {
    std::error_code bad;
    const auto whole = std::filesystem::absolute(path, bad);
    const auto real = bad ? whole : std::filesystem::weakly_canonical(whole, bad);
    return bad ? path : real.string();
}
bool streamed(Bus b) { return b == Bus::Music || b == Bus::Ambience; }

std::string reason(const std::string& path, ma_result r) {
    if (r == MA_DOES_NOT_EXIST) return "não achei " + path;
    if (r == MA_ERROR || r == MA_INVALID_FILE || r == MA_NO_BACKEND || r == MA_INVALID_DATA || r == MA_FORMAT_NOT_SUPPORTED || r == MA_AT_END) return path + " não é um WAV, FLAC, MP3 ou Ogg Vorbis que se possa ler";
    if (r == MA_TOO_BIG) return path + " tem mais de 16 MB antes do som começar: tire a capa e as anotações dele";
    if (r == MA_OUT_OF_MEMORY) return path + " pede memória demais";
    return "não consegui abrir " + path + ": " + ma_result_description(r);
}
}  // namespace

struct Sound::Inner {
    Output output;
    size_t most;
    Disk disk;
    ma_resource_manager files;
    ma_engine engine;
    std::array<ma_sound_group, Buses> buses;
    Volumes volumes{1, 1, 1, 1, 1}, person{1, 1, 1, 1, 1};  // os do jogo, e os que a pessoa escolheu
    std::map<uint64_t, std::unique_ptr<Playing>> voices;
    std::map<std::string, std::string> kept;                // os que já estão na memória: como foram pedidos, e o caminho de verdade, um por arquivo
    uint64_t last = 0;
    Voice song;
    std::string song_path, wrong;

    void fail(const char* what, ma_result r) { throw std::runtime_error(std::string(what) + ": " + ma_result_description(r)); }
    Inner(Output o, size_t m) : output(o), most(m) {
        ma_resource_manager_config reading = ma_resource_manager_config_init();
        reading.allocationCallbacks.onMalloc = take, reading.allocationCallbacks.onRealloc = grow, reading.allocationCallbacks.onFree = give;
        if (const ma_result r = ma_default_vfs_init(&disk.real, nullptr); r != MA_SUCCESS) fail("som: não consegui preparar a leitura", r);
        disk.calls.onOpen = open_file, disk.calls.onClose = close_file, disk.calls.onRead = read_file, disk.calls.onSeek = seek_file, disk.calls.onTell = tell_file, disk.calls.onInfo = info_file;
        reading.pVFS = &disk;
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
    ma_result opens(const std::string& path) {              // antes de guardar: se ma_resource_manager_register_file falha, o miniaudio 0.11.25 lê memória já solta
        ma_decoder_config config = ma_decoder_config_init_default();
        config.allocationCallbacks = files.config.allocationCallbacks;
        ma_decoder one;
        if (const ma_result r = ma_decoder_init_vfs(&disk, path.c_str(), &config, &one); r != MA_SUCCESS) return r;
        const size_t second = size_t(one.outputSampleRate) * one.outputChannels * sizeof(float);  // o tamanho do pedaço que se reserva
        ma_decoder_uninit(&one);
        return second < Most ? MA_SUCCESS : MA_OUT_OF_MEMORY;
    }
    Playing* find(Voice v) const { const auto i = voices.find(v.id); return i == voices.end() ? nullptr : i->second.get(); }
    static bool alive(const Playing& p) { return ma_sound_is_playing(&p.sound) && !ma_sound_at_end(&p.sound); }
    template <class F> void drop(F which) { std::erase_if(voices, [&](auto& v) { if (!which(*v.second)) return false; ma_sound_uninit(&v.second->sound); return true; }); }
    void sweep() { drop([](const Playing& p) { return !alive(p); }); }
    void drop_first(Seat s) { bool first = true; drop([&](const Playing& p) { return p.seat == s && std::exchange(first, false); }); }  // a mais antiga
    auto seated(Seat s) const { return size_t(std::count_if(voices.begin(), voices.end(), [&](const auto& v) { return v.second->seat == s; })); }
    Voice play(const std::string& path, const Play& how, Seat seat);
};

Sound::Sound(Output output, size_t most) : inner(std::make_unique<Inner>(output, most)) {}
Sound::~Sound() = default;

void Sound::hold(bool on) { if (inner->output == Output::Memory) return; if (on) ma_engine_stop(&inner->engine); else ma_engine_start(&inner->engine); }
bool Sound::silent() const { const ma_device* d = ma_engine_get_device(&inner->engine); return d && d->pContext->backend == ma_backend_null; }
const std::string& Sound::error() const { return inner->wrong; }

bool Sound::load(const std::string& path) {
    inner->wrong.clear();
    if (inner->kept.contains(path)) return true;
    const std::string name = one_name(path);
    if (inner->kept.contains(name)) return inner->kept[path] = name, true;
    ma_result r = inner->opens(name);
    // Sem perguntar a duração: o que o arquivo diz ter viraria memória reservada. Assim vai de segundo em segundo, até onde há som.
    if (r == MA_SUCCESS) r = ma_resource_manager_register_file(&inner->files, name.c_str(), MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_DECODE | MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_UNKNOWN_LENGTH);
    if (r != MA_SUCCESS) return inner->wrong = reason(path, r), false;
    inner->kept[path] = inner->kept[name] = name;
    return true;
}

Voice Sound::play(const std::string& path, const Play& how) {
    inner->wrong.clear();
    if (how.at && !real(*how.at)) return inner->wrong = path + ": o lugar do som não é um número", Voice{};
    inner->sweep();
    if (inner->seated(Seat::Common) >= inner->most || (!streamed(how.bus) && !load(path))) return {};
    return inner->play(path, how, Seat::Common);
}

Voice Sound::Inner::play(const std::string& path, const Play& how, Seat seat) {
    const bool disk = streamed(how.bus);
    const std::string name = disk ? one_name(path) : kept.at(path);
    ma_sound_config config = ma_sound_config_init_2(&engine);
    config.pFilePath = name.c_str();
    config.pInitialAttachment = &buses[size_t(how.bus)];
    config.flags = MA_SOUND_FLAG_UNKNOWN_LENGTH | (disk ? MA_SOUND_FLAG_STREAM : MA_SOUND_FLAG_DECODE) | (how.at ? 0 : MA_SOUND_FLAG_NO_SPATIALIZATION);
    config.isLooping = how.repeat;
    auto p = std::make_unique<Playing>();
    p->seat = seat;
    if (const ma_result r = ma_sound_init_ex(&engine, &config, &p->sound); r != MA_SUCCESS) return wrong = reason(path, r), Voice{};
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
    if (const ma_result r = ma_sound_start(&p->sound); r != MA_SUCCESS) { ma_sound_uninit(&p->sound); return wrong = reason(path, r), Voice{}; }
    voices.emplace(++last, std::move(p));
    return {last};
}

void Sound::stop(Voice v, float seconds) { if (Playing* p = inner->find(v); p && Inner::alive(*p)) ma_sound_stop_with_fade_in_milliseconds(&p->sound, milliseconds(seconds)); }
void Sound::stop_all(float seconds, bool song) {
    inner->sweep();
    const ma_uint64 until = ma_engine_get_time_in_milliseconds(&inner->engine) + milliseconds(seconds);
    for (auto& [id, p] : inner->voices) if ((song || p->seat != Seat::Music) && (p->seat != Seat::Leaving || until < p->until)) stop({id}, seconds), p->seat = Seat::Leaving, p->until = until;  // quem já sumia pode acabar antes, e não depois
    for (size_t over = inner->seated(Seat::Leaving); over > inner->most + Songs; over--) inner->drop_first(Seat::Leaving);  // chamado sem parar, não junta
    if (song) inner->song = {}, inner->song_path.clear();
}
bool Sound::playing(Voice v) const { const Playing* p = inner->find(v); return p && Inner::alive(*p); }
size_t Sound::size() const { inner->sweep(); return inner->voices.size(); }
void Sound::volume(Voice v, float volume) { if (Playing* p = inner->find(v)) ma_sound_set_volume(&p->sound, between(volume, 0, 4)); }
void Sound::place(Voice v, Vec3 at) { if (Playing* p = inner->find(v); p && p->placed && real(at)) ma_sound_set_position(&p->sound, at.x, at.y, at.z); }

bool Sound::music(const std::string& path, float seconds) {
    inner->wrong.clear();
    const std::string name = path.empty() ? path : one_name(path);
    if (name == inner->song_path && (path.empty() || playing(inner->song))) return true;
    inner->sweep();
    Voice next;
    if (!path.empty() && !(next = inner->play(path, {.bus = Bus::Music, .repeat = true, .fade = seconds}, Seat::Music))) return false;  // a que tocava continua
    if (inner->seated(Seat::Music) > Songs) inner->drop_first(Seat::Music);
    stop(inner->song, std::max(seconds, .02f));
    inner->song = next, inner->song_path = name;
    return true;
}

void Sound::volume(Bus b, float volume) { inner->volumes[size_t(b)] = between(volume, 0, 4), ma_sound_group_set_volume(&inner->buses[size_t(b)], inner->volumes[size_t(b)] * inner->person[size_t(b)]); }
void Sound::person(const Volumes& all) {
    for (size_t i = 0; i < all.size(); i++) if (const float v = between(all[i], 0, 4); v != inner->person[i]) inner->person[i] = v, volume(Bus(i), inner->volumes[i]);
}
float Sound::volume(Bus b) const { return inner->volumes[size_t(b)]; }
Volumes Sound::volumes() const { return inner->volumes; }
void Sound::volumes(const Volumes& all) { for (size_t i = 0; i < all.size(); i++) volume(Bus(i), all[i]); }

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
