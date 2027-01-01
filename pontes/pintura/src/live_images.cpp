// SPDX-License-Identifier: MIT
#include "atelie/live_images.h"

#include <sys/stat.h>

#include <algorithm>
#include <tuple>

#include "atelie/painting.h"

namespace atelie {
static struct stat facts(const std::string& file) {         // tudo zero se ele não está lá
    struct stat s = {};
    if (stat(file.c_str(), &s)) s = {};
    return s;
}
// O que muda quando alguém grava no arquivo ou põe outro no lugar. Só trocar a permissão ou o dono não conta: disso o vigia não avisa.
static std::tuple<ino_t, off_t, time_t, long> mark(const std::string& file) {
    const auto s = facts(file);
    return {s.st_ino, s.st_size, s.st_mtim.tv_sec, s.st_mtim.tv_nsec};
}

LiveImages::LiveImages() { Pool::get(); }                   // nasce antes, e por isso morre depois: quem relê precisa dele até o fim
LiveImages::~LiveImages() { stop(); }
void LiveImages::stop() {
    { std::lock_guard l(lock); quit = true; }
    wake.notify_all();
    if (reader.joinable()) reader.join();
    quit = false, jobs.clear(), done.clear(), followed.clear();
}
void LiveImages::ask(const std::string& file, uint32_t uses) {
    {
        std::lock_guard l(lock);
        if (std::any_of(jobs.begin(), jobs.end(), [&](const Job& j) { return j.file == file && j.uses == uses; })) return;  // ainda nem começou: vai ler a mais nova
        jobs.push_back({file, uses});
    }
    if (!reader.joinable()) reader = std::thread([this] { work(); });
    wake.notify_one();
}
// Falso se o arquivo mudou no meio da leitura, ou sumiu: o que se leu pode ser metade de cada um, e o vigia avisa de novo.
bool LiveImages::reread(const Job& job, Done& out) {
    const auto before = mark(job.file);
    if (!std::get<0>(before)) return false;
    out.file = job.file;
    const Pixels p = load_picture(job.file, out.why);
    if (mark(job.file) != before) return false;
    if (!p.data.empty()) for (int use = 0; use < ImageUses; use++) if (job.uses >> use & 1) out.images.emplace_back(ImageUse(use), pack_image(p, ImageUse(use)));
    return true;
}
void LiveImages::work() {
    std::unique_lock l(lock);
    for (;;) {
        wake.wait(l, [&] { return quit || !jobs.empty(); });
        if (quit) return;
        const Job job = jobs.front();
        jobs.pop_front(), l.unlock();
        Done d;
        const bool whole = reread(job, d);
        l.lock();
        if (whole) done.push_back(std::move(d));
    }
}
bool LiveImages::update(Models& models) {
    for (const auto& [file, uses] : models.files) {
        const auto [at, fresh] = followed.try_emplace(file, uses);
        at->second = uses;
        if (!fresh) continue;
        std::string why;
        if (!watch.add(file, why)) broken[file] = why;
        const auto when = facts(file).st_ctim.tv_sec;       // a hora em que chegou ali, que `mv` e `cp -p` não mantêm. Salva enquanto o modelo abria: a que está na placa já pode ser a velha
        if (when >= std::chrono::system_clock::to_time_t(started)) ask(file, uses);
    }
    for (const std::string& file : watch.changed()) ask(file, followed[file]);
    Done d;
    {
        std::lock_guard l(lock);
        if (done.empty()) return false;
        d = std::move(done.front()), done.pop_front();      // uma por quadro, para várias salvas juntas não pesarem num só
    }
    if (!d.why.empty()) return broken[d.file] = d.why, false;
    return broken.erase(d.file), models.repaint(d.file, d.images);
}
}  // namespace atelie
