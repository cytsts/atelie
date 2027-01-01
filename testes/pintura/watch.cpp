// SPDX-License-Identifier: MIT
// O vigia de arquivos, sem placa: cada gravação se avisa uma vez só, depois de acabar, seja por cima, seja num arquivo novo trocado pelo nome.
// E a leitura: o JPEG cortado é recusado. Uso: atelie_watch_test <pasta>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>

#include "atelie/file_watch.h"
#include "atelie/painting.h"

using namespace atelie;
namespace fs = std::filesystem;
using Names = std::vector<std::string>;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static void write(const fs::path& to, const std::string& text) { FILE* f = fopen(to.c_str(), "wb"); fwrite(text.data(), 1, text.size(), f), fclose(f); }
// Tudo o que o vigia diz em meio segundo, olhando como um programa olha: a cada quadro.
static Names heard(FileWatch& w, int ms = 500) {
    Names all;
    for (int i = 0; i < ms / 10; i++) { for (auto& n : w.changed()) all.push_back(n); nap(10); }
    return all;
}
static std::string said(const Names& n) { std::string s = " (avisou " + std::to_string(n.size()) + ")"; for (auto& x : n) s += " " + x; return s; }

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const fs::path folder = fs::path(argv[1]);
    fs::remove_all(folder), fs::create_directories(folder / "tinta");
    const std::string a = (folder / "tinta/a.png").string(), b = (folder / "tinta/b.png").string(), later = (folder / "depois/c.png").string(), link = (folder / "atalho.png").string();
    write(a, "um"), write(b, "um");
    fs::create_symlink("tinta/b.png", link);
    FileWatch w;
    std::string why;
    check(w.add(a, why) && w.add(b, why) && w.add(link, why), "vigia os arquivos que existem: " + why);
    check(!w.add(later, why) && why.find("depois") != why.npos, "a pasta que não existe é dita: " + why);
    Names n = heard(w, 200);
    check(n.empty(), "sem gravar nada, nada se avisa" + said(n));

    write(a, "dois");
    check((n = heard(w)) == Names{a}, "gravado por cima: um aviso, só dele" + said(n));

    write(a + "~novo", "três"), fs::rename(a, a + "~"), fs::rename(a + "~novo", a);
    check((n = heard(w)) == Names{a}, "gravado ao lado e trocado pelo nome: um aviso" + said(n));
    write(a, "quatro");
    check((n = heard(w)) == Names{a}, "depois da troca, o arquivo novo continua vigiado" + said(n));

    for (int i = 0; i < 5; i++) write(a, std::to_string(i)), nap(20);
    check((n = heard(w)) == Names{a}, "cinco gravações seguidas: um aviso só" + said(n));

    FILE* f = fopen(a.c_str(), "wb");                       // devagar: metade, uma pausa maior que o silêncio, e o resto
    fputs("met", f), fflush(f);
    n = heard(w, 300);
    check(n.empty(), "enquanto o arquivo está aberto pela metade, nada se avisa" + said(n));
    fputs("ade", f), fclose(f);
    check((n = heard(w)) == Names{a}, "e ao fechar, sim" + said(n));

    write(b, "dois");
    n = heard(w);
    check(n.size() == 2 && std::find(n.begin(), n.end(), b) != n.end() && std::find(n.begin(), n.end(), link) != n.end(), "pelo atalho, avisa com os dois nomes" + said(n));
    fs::remove(b);
    check((n = heard(w, 300)).empty(), "apagado não é gravado" + said(n));

    fs::create_directories(folder / "depois"), write(later, "um");
    check((n = heard(w)) == Names{later}, "a pasta que aparece depois passa a ser vigiada" + said(n));
    fs::remove_all(folder / "tinta"), heard(w, 50), fs::create_directories(folder / "tinta"), heard(w, 50), write(a, "de volta");
    check((n = heard(w)) == Names{a}, "a pasta apagada e refeita continua vigiada" + said(n));

    const std::vector<uint8_t> dots(64 * 64 * 3, 90);
    auto jpeg = encode_jpeg(dots.data(), 64, 64, 3, 90);
    check(decode_picture(jpeg.data(), jpeg.size(), why).width == 64 && why.empty(), "o JPEG inteiro abre: " + why);
    check(decode_picture(jpeg.data(), jpeg.size() * 3 / 4, why).data.empty() && why == "o JPEG está cortado", "o JPEG cortado é recusado: " + why);
    const auto png = encode_png(dots.data(), 64, 64, 3);
    check(decode_picture(png.data(), png.size(), why).width == 64 && decode_picture(png.data(), png.size() / 2, why).data.empty() && !why.empty(), "o PNG inteiro abre, e o cortado não");

    // Os tetos do arquivo de pintura valem aqui também. Cinco megabytes de blocos vazios do deflate antes dos pontos não são imagem de ninguém.
    const auto stuffed = [&](size_t blocks) {
        const size_t at = 8 + 25 + 8 + 2;                   // a assinatura, o IHDR, o começo do IDAT e os dois bytes da zlib
        auto all = png;
        const size_t size = (size_t(all[33]) << 24 | size_t(all[34]) << 16 | size_t(all[35]) << 8 | all[36]) + 5 * blocks;
        for (int i = 0; i < 4; i++) all[33 + size_t(i)] = uint8_t(size >> (24 - 8 * i));
        std::vector<uint8_t> empty;
        for (size_t i = 0; i < blocks; i++) empty.insert(empty.end(), {0, 0, 0, 0xFF, 0xFF});
        all.insert(all.begin() + long(at), empty.begin(), empty.end());
        return all;
    };
    const std::string file = (folder / "recheio.png").string();
    const auto opens = [&](const std::vector<uint8_t>& bytes) { return save_file(file, bytes.data(), bytes.size()) && load_picture(file, why).width == 64; };
    check(opens(stuffed(1000)), "o PNG com uns blocos vazios abre: " + why);
    check(!opens(stuffed(painting_blocks + 1)) && why.starts_with("o PNG"), "o que passa do teto de blocos é recusado: " + why);
    const size_t huge = painting_bytes + 1;
    auto* const lazy = static_cast<uint8_t*>(calloc(huge, 1));  // zeros que nem chegam a ocupar memória: só o começo e o fim são lidos
    std::copy(jpeg.begin(), jpeg.end() - 2, lazy), lazy[huge - 2] = 0xFF, lazy[huge - 1] = 0xD9;
    check(decode_picture(lazy, huge, why).data.empty() && why == "o JPEG passa do teto de 256 MB", "o JPEG maior que o teto é recusado: " + why);
    free(lazy);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
