// SPDX-License-Identifier: MIT
#include "atelie/proof.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "atelie/image.h"

namespace atelie {
static double middle(std::vector<double>& v) { std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end()); return v[v.size() / 2]; }

int prove(Program& program, const GpuClock& clock, const std::vector<Proof>& list, const std::string& folder) {
    std::filesystem::create_directories(folder);
    std::string report;
    for (auto& proof : list) {
        proof.set();
        for (int i = 0; i < 4; i++) program.render();
        if (!program.save_photo(folder + "/" + proof.name + ".png")) return 1;
        const auto now = [] { return std::chrono::steady_clock::now(); };
        for (const auto start = now(); now() - start < std::chrono::milliseconds(500);) program.render();      // a placa parada anda devagar: primeiro ela acorda
        std::vector<std::vector<double>> times(clock.times.size() + 1);
        for (int i = 0; i < 60; i++) {
            program.render();
            for (size_t k = 0; k < clock.times.size() && k + 1 < times.size(); k++) times[k].push_back(clock.times[k].ms);
            times.back().push_back(clock.total());
        }
        for (size_t k = 0; k < times.size(); k++) {
            char line[200];
            snprintf(line, sizeof line, "%s|%s|%.4f\n", proof.name.c_str(), k < clock.times.size() ? clock.times[k].name : "tudo", middle(times[k]));
            report += line;
        }
    }
    return save_file(folder + "/tempos.txt", report.data(), report.size()) ? 0 : 1;
}
}  // namespace atelie
