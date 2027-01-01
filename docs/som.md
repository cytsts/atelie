# Som

Tocar, repetir sem emenda, pôr um som num lugar do mundo e trocar de música. O jogo só fala com `atelie/sound.h`. Quem mistura é o
[miniaudio](https://github.com/mackron/miniaudio), que fica escondido e se pode trocar.

```cpp
#include "atelie/sound.h"
using namespace atelie;

Sound sound;                                                   // a placa de som
sound.load("sons/passo.wav");                                  // opcional: o primeiro toque não espera o disco
sound.play("sons/passo.wav");                                  // um efeito
sound.play("sons/porta.ogg", {.at = Vec3{12, 4, 1}});          // num lugar, em metros
const Voice rain = sound.play("sons/chuva.ogg", {.bus = Bus::Ambience, .repeat = true});
sound.music("musicas/floresta.ogg");                           // a de antes some em dois segundos, enquanto esta chega

sound.listen(eye, front);                                      // a cada quadro: de onde se ouve
sound.stop(rain, 3);                                           // some em três segundos
sound.stop_all();                                              // cala tudo, e a música também; stop_all(.02f, false) a deixa tocando
```

No CMake: `target_link_libraries(jogo PRIVATE atelie::sound)`. Não precisa de placa de vídeo nem de janela. Use sempre da mesma linha de execução.

## Formatos

WAV, FLAC, MP3 e Ogg Vorbis. Para o que se repete, prefira os outros ao MP3: o próprio formato põe um pouco de silêncio nas pontas.

**Arquivo de origem desconhecida:** o som não acredita na duração que o arquivo diz ter, não reserva mais de 64 MB de uma vez, e confere o cabeçalho
do Ogg antes de o stb_vorbis o ler, porque lá um número mentiroso escreveria fora da memória. As anotações do Ogg, como nome, autor e capa, nem
chegam a ele. Isso fecha os casos que conhecemos, e não é garantia.
Use Ogg só de quem você conhece, e converta para FLAC o que vier de fora. O que se fecha e o que sobra está em
[som/externos/LEIA-ME.md](../som/externos/LEIA-ME.md#o-que-um-ogg-mal-intencionado-pode-fazer). Um Ogg com mais de 16 MB antes do som, que só uma
capa enorme explica, é recusado: tire a capa.

## Volumes

| Grupo | No script | Para | De onde se lê |
|---|---|---|---|
| `Bus::Music` | `musica` | a música da vez | do disco, aos poucos |
| `Bus::Ambience` | `ambiente` | chuva, vento, rio | do disco, aos poucos |
| `Bus::Jingle` | `vinheta` | o toque curto de quem ganhou ou achou algo | da memória |
| `Bus::Effect` | `efeito` | todo o resto; é o de quem não diz | da memória |
| `Bus::All` | `tudo` | fica por cima dos quatro | |

`sound.volume(Bus::Music, 0.5f)` vale para o que já toca e para o que vier. Vai de 0 a 4, e 1 é como está no arquivo. Cada som tem ainda o seu.

O que a pessoa escolheu nas [opções](opcoes-e-idiomas.md) entra por `sound.person(volumes)`, e multiplica o do jogo: o script que muda o volume da
música não passa por cima da escolha dela.

Ao trocar de cena ou parar, guarde e devolva os cinco de uma vez:

```cpp
const Volumes before = sound.volumes();                        // antes de a cena mexer neles
sound.stop_all();                                              // ao sair: todos os lugares ficam livres na hora
sound.volumes(before);
```

O que se lê aos poucos gasta a memória de dois segundos de som, dure o que durar. O que fica na memória fica até o `Sound` acabar: um minuto em
dois lados, a 48 mil por segundo, são 23 MB. Por isso som longo vai em `Music` ou `Ambience`.

## Som num lugar

Com `at`, o som sai mais do lado em que está e enfraquece com a distância: inteiro até `near`, e em linha reta até sumir em `far`. Sem dizer, 1 e
50 metros. `place` leva o som junto com quem o faz. Use arquivo de um lado só, mono: o de dois não faz sentido num ponto.

`listen` diz onde está quem ouve, para onde olha e qual é o lado de cima, que é o z. Num jogo 2D, em que x vai para a direita e y para cima,
ponha quem ouve alguns metros para fora da tela: `sound.listen({x, y, 5}, {0, 0, -1}, {0, 1, 0})`.

## Quando não dá

- **Arquivo que falta ou não serve:** `play` devolve um `Voice` vazio, e `sound.error()` diz o nome e o motivo. O jogo segue.
- **Sons demais:** cabem 256 ao mesmo tempo, ou quantos o segundo argumento de `Sound` disser. O que passa não toca, e não é erro. A música tem lugar
  próprio, fora dessa conta: ela troca mesmo com tudo cheio. Trocada muitas vezes seguidas, só as quatro últimas continuam a tocar.
- **Sem placa de som:** tudo funciona igual e no tempo certo, só não se ouve. `sound.silent()` avisa.
- **Música nova que não abre:** a que tocava continua.

## No script

```cpp
#include "atelie/sound_script.h"

auto list = script_functions(editor);
for (auto& f : sound_functions(editor, sound, "meu-jogo")) list.push_back(std::move(f));  // a pasta do jogo: o script não sai dela, nem por atalho
auto script = lua_script(list);
```

O [jogador](projeto.md#o-que-o-script-ganha) já faz isso, e lá `em` é em pontos da cena. No CMake: `atelie::sound_script`. O script ganha estas funções, chamadas como as [outras](scripts.md#o-que-o-script-chama):

| Função | Argumentos | O que devolve |
|---|---|---|
| `tocar` | `arquivo`, (`grupo`), (`repetir`), (`volume`), (`em`) | o número do som, ou `nil` se já há sons demais |
| `parar` | `som`, (`segundos`) | nada |
| `tocando` | `som` | sim ou não |
| `musica` | `arquivo`, (`segundos`) | nada. Com `""`, só tira a que toca |
| `volume` | `grupo`, (`quanto`) | o volume do grupo |

```lua
-- Uma floresta com passarinhos, e uma porta que range no lugar dela. Quando o chefe chega, a música muda.
local chuva

function comeco()
  musica("floresta.wav")
  chuva = tocar{arquivo = "chuva.wav", grupo = "ambiente", repetir = true, volume = 0.5}
end

function abriu()
  tocar{arquivo = "porta.wav", em = {12, 4, 1}}
end

function chefe()
  musica("chefe.wav", 1)                                    -- a da floresta some em um segundo, enquanto esta chega
  volume("ambiente", 0.3)
  if tocando(chuva) then parar(chuva, 2) end
end
```

Este é o script de [testes/som/porta.lua](../testes/som/porta.lua), que o teste roda. Arquivo que falta é erro do script, com a linha.
Quem ouve, o programa diz com `listen`.

## Testar sem ouvir

`Sound sound(Output::Memory)` não toca em placa nenhuma: `mix(segundos)` anda esse tempo e devolve o que se ouviria, sempre igual, e `wav` faz disso um
arquivo. É assim que os testes medem cada tom, cada lado e cada emenda.

`atelie_sound_delay_test SOM.wav...` mede o atraso de um som: o que a chamada segura o jogo, e quanto vai de pedi-lo até ele se ouvir na mistura. Não conta a placa de
som, que pede o som aos pedaços e soma o tempo dela: isso só se mede com ela e um microfone.

## Trocar de biblioteca

Só `som/src/miniaudio.cpp` conhece o miniaudio e o stb_vorbis, que lê o Ogg. O validador recusa quem os incluir em outro lugar. Para trocar,
escreva outro arquivo que faça o que `atelie/sound.h` diz, mude `som/CMakeLists.txt` e passe em `ctest --test-dir build -R sound`.

## O que falta

- No Android: parar na ligação e voltar depois. Está adiado, como o resto do Android.
- Um arquivo pequeno que guarda horas de silêncio de verdade ainda enche a memória, se não for em `Music` ou `Ambience`.
- A velocidade de quem passa não muda o tom, e parede não abafa.
- O script não leva um som de um lugar para outro; o programa leva, com `place`.
