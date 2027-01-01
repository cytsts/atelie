// SPDX-License-Identifier: MIT
#include "atelie/frames.h"

#include <algorithm>
#include <cmath>

namespace atelie {
constexpr double MostLaps = 100;                            // num passo só. Além disso é o relógio de quem chama que está errado, e avisar tudo travaria o jogo

static double length(const FrameClip::Frame& f) { return f.seconds > 0 ? double(f.seconds) : 0; }
static double lap(const FrameClip& c) { double sum = 0; for (const auto& f : c.frames) sum += length(f); return sum; }

float FrameClip::seconds() const { return float(lap(*this)); }

FrameClip& FrameSheet::add(std::string name, const std::vector<int>& cells, float seconds, bool loop) {
    FrameClip& c = clips.emplace_back();
    c.name = std::move(name), c.loop = loop;
    for (const int number : cells) c.frames.push_back({.cell = number, .seconds = seconds});
    return c;
}
int FrameSheet::find(std::string_view name) const {
    for (size_t i = 0; i < clips.size(); i++) if (clips[i].name == name) return int(i);
    return -1;
}
Region FrameSheet::region(const FrameClip::Frame& f) const { return f.cell < 0 ? f.region : cell(f.cell, grid.columns, grid.w, grid.h, grid.margin, grid.gap); }

bool FramePlayer::play(std::string_view name, bool restart) {
    const int found = sheet ? sheet->find(name) : -1;
    if (found < 0) return false;
    if (found != playing || sheet != played || restart) played = sheet, playing = found, at = 0, into = 0, fresh = true;
    return true;
}
const FrameClip* FramePlayer::clip() const {
    if (!sheet || sheet != played || playing < 0 || size_t(playing) >= sheet->clips.size()) return nullptr;
    const FrameClip& c = sheet->clips[size_t(playing)];
    return c.frames.empty() ? nullptr : &c;
}
int FramePlayer::frame() const { const FrameClip* c = clip(); return c ? std::min(at, int(c->frames.size()) - 1) : 0; }  // a folha pode ter mudado por baixo
Region FramePlayer::region() const { const FrameClip* c = clip(); return c ? sheet->region(c->frames[size_t(frame())]) : Region{}; }
float FramePlayer::time() const {
    const FrameClip* c = clip();
    if (!c) return 0;
    double sum = 0;
    for (int i = 0; i < frame(); i++) sum += length(c->frames[size_t(i)]);
    return float(sum + std::min(into, length(c->frames[size_t(frame())])));
}
bool FramePlayer::ended() const {
    const FrameClip* c = clip();
    return c && !c->loop && at >= int(c->frames.size()) - 1 && into >= length(c->frames.back());
}

// O lugar na animação é o quadro e quanto tempo já se passou dentro dele. O passo de tempo é gasto quadro a quadro: assim o que importa é quanto
// tempo passou, e não em quantos passos, e nenhum quadro marcado fica sem avisar por ter sido pulado.
void FramePlayer::advance(float seconds) {
    cues.clear();
    const FrameClip* c = clip();
    if (!c || paused) return;
    const int last = int(c->frames.size()) - 1;
    at = frame();
    const auto reach = [&] { if (const std::string& cue = c->frames[size_t(at)].cue; !cue.empty()) cues.push_back(cue); };
    if (fresh) fresh = false, reach();                      // o primeiro quadro também é alcançado
    const double whole = lap(*c);
    double left = double(seconds) * double(speed);
    if (!(left > 0) || !(whole > 0) || std::isinf(left)) return;
    if (c->loop && left > whole * MostLaps) left = std::fmod(left, whole);
    for (;;) {
        const double room = std::max(0., length(c->frames[size_t(at)]) - into);
        if (left < room) { into += left; return; }
        if (at == last && !c->loop) { into = length(c->frames[size_t(at)]); return; }  // parado no fim: daqui em diante não avisa mais
        left -= room, at = at == last ? 0 : at + 1, into = 0, reach();
    }
}
}  // namespace atelie
