// SPDX-License-Identifier: MIT
// A janela de arquivos do próprio sistema, para escolher uma pasta ou o nome de um arquivo. Ela roda ao lado, e o editor continua desenhando: quem usa
// pergunta a cada quadro se já há resposta. Por baixo está a nativefiledialog-extended, que fala com o portal do sistema pelo D-Bus. Onde não há portal, e
// nos testes, com ATELIE_SEM_CAIXA, nada abre e a resposta é `Missing`: digita-se o caminho.
//     if (dialog.ask(SystemDialog::Folder, "Abrir projeto", pasta)) ...   if (auto r = dialog.poll()) ...
#pragma once
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace atelie {
class SystemDialog {
public:
    enum Kind { Folder, Save };
    struct Reply { enum { Chosen, Cancelled, Missing } what = Missing; std::filesystem::path path; std::string why; };
    // `name` é o nome sugerido ao guardar, e `window` a janela do X11 a que ela pertence. Falso se a de antes ainda está aberta.
    bool ask(Kind, const std::string& title, const std::filesystem::path& start = {}, const std::string& name = {}, unsigned long window = 0);
    std::optional<Reply> poll();                            // uma vez só; nada enquanto a pessoa escolhe
    void forget() { dropped = true; }                       // a resposta já não interessa; a janela é a pessoa que fecha
    bool busy() const { return asked != nullptr; }

private:
    struct Asked;
    std::shared_ptr<Asked> asked;
    bool dropped = false;
};
}  // namespace atelie
