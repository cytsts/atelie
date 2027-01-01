# Testar o jogo sem tela

Um comando roda os testes das regras de um jogo e repete as partidas gravadas. Não precisa de placa de vídeo nem de janela. As regras rodam no mesmo
[script](scripts.md) do jogo, com os mesmos tetos de instruções e de memória.

```
build/nucleo/testar ~/jogos/meu-jogo                 # tudo; sai com erro se algo caiu
build/nucleo/testar ~/jogos/meu-jogo --so "a vez"    # só os que têm isto no nome
build/nucleo/testar ~/jogos/meu-jogo --longos        # só os demorados, de testes/longos/
build/nucleo/testar ~/jogos/meu-jogo --lista         # diz quais há, sem rodar
build/nucleo/testar ~/jogos/meu-jogo --gravar        # grava de novo o fim das partidas
```

```
testes/palitos.lua
  CAIU  a vez passa
        testes/palitos.lua, linha 7: a vez não passou
  ok    partida curta
2 testes, 1 caiu
```

O projeto que `novo.py` cria já traz um teste, `testes/animacao.lua`. Serve a qualquer pasta que tenha `testes/`, mesmo sem `projeto.toml`.

O mesmo comando roda os testes dos [eventos sem código](eventos.md#testar-um-evento), de `testes/NOME.eventos.toml`.

## Escrever um teste

Ponha a conta do jogo em `regras/`, longe da tela, e [inclua](scripts.md#vários-arquivos) esse arquivo. Cada `.lua` de `testes/` é rodado, e o que não chama
`teste` nem `repetir` reprova. O que os testes dividem fica numa pasta dentro dela, como `testes/apoio/`, e se inclui do mesmo jeito.

```lua
local regras = incluir("regras/palitos.lua")

teste("a vez passa", function()
  local jogo = regras.nova(5)
  regras.tirar(jogo, 2)
  assert(jogo.vez == 2, "a vez não passou")
end)
```

- **Cada teste começa do zero:** o arquivo é carregado de novo para ele. O que está fora de `teste` roda uma vez por teste, com o teto de uma chamada.
- **Teste comprido** chama `coroutine.yield()` de tempos em tempos, como a cada partida. Ali o teto de um milhão de instruções recomeça, como no passo
  seguinte do jogo, e chega o resultado do que se pediu com [`pensar`](sorteio-e-conta-longa.md#conta-longa). Só no teste é assim.
  Acabar sem receber o resultado reprova: o que se ia conferir nele não foi conferido.
- **Teste que demora minutos** fica em `testes/longos/`, e só roda com `--longos`: o de todo dia continua rápido.
- O teste tem as funções do motor, com uma cena vazia: `sortear`, que começa sempre da semente zero, `semear`, `dizer`, e `guardar` e `recuperar`, numa
  pasta que some no fim. Se o projeto tem a pasta `fichas/`, `ficha` e `fichas` leem as [fichas](fichas.md) dele; com defeito nelas, nenhum teste roda, e
  o motivo sai com a linha. O que um teste muda numa ficha some no fim dele. `texto` lê os de `idiomas/`, no idioma do projeto. As do jogador, como `acao`, não há: dê as suas à regra.

### Regras que não usam nada de fora

Só em teste, `incluir` aceita uma tabela com tudo o que o arquivo pode ver. Com ela se prova que as regras não tocam na cena nem no sorteio do motor:

```lua
teste("as regras não usam nada de fora", function()
  local fechado = {ipairs = ipairs, error = error, table = table}
  fechado.incluir = function(arquivo) return incluir(arquivo, fechado) end   -- se um arquivo das regras inclui outro
  setmetatable(fechado, {__index = function(_, nome) error("usa de fora: " .. nome, 2) end})
  local regras = incluir("regras/palitos.lua", fechado)
  regras.tirar(regras.nova(5), 2)
end)
```

O erro sai na linha da regra que usou. Cada ambiente roda os arquivos de novo, sem mexer nos que o teste já incluiu.

## Partida gravada

```lua
repetir("curta", function(partida)
  local jogo = regras.nova(partida.palitos)
  for _, n in ipairs(partida.lances) do regras.tirar(jogo, n) end
  return jogo                                                -- como acabou
end, {palitos = 7, lances = {3, 1, 2}})                      -- como começa: só para gravar a primeira vez
```

A partida está em `testes/partidas/curta.partida.toml`: o começo, os lances e, em `fim`, como ela acabou. A função joga tudo de novo, e o que devolve tem
de ser igual a `fim`, campo por campo:

```
testes/palitos.lua, linha 27: a partida acabou diferente da gravada: fim.vez: veio 1, e era 2
```

- **Gravar:** dê o começo no terceiro argumento e rode com `--gravar`. Mudou uma regra de propósito? Rode com `--gravar` de novo, e veja no git o que mudou.
  O começo do código só vale enquanto o arquivo não existe: depois, `--gravar` só troca o `fim`. Para mudar o começo, apague o arquivo.
- **Uma partida jogada de verdade** também serve. O arquivo é o de [`guardar`](salvar.md#do-script): se o jogo guardar uma tabela com os lances e o campo `fim`, copie o
  arquivo para `testes/partidas/`, com o nome dela.
- O sorteio se repete se a semente estiver na partida, e a regra sortear só a partir dela.

## No ctest deste repositório

Uma linha num `CMakeLists.txt` põe as regras de um projeto no `ctest`, sem os demorados. As demos estão no de `testes/nucleo/`:

```cmake
atelie_rules_test(rules_damas "${CMAKE_SOURCE_DIR}/demos/damas")
```

## O que falta

- Repetir o que a pessoa apertou, numa cena inteira: por enquanto, só o que as regras recebem. A cena se testa com o [jogador sem janela](projeto.md#sem-janela).
- Um teste que não confere nada passa: o comando não sabe se ele confere por `assert`, por `error` ou pela regra.
- Um teste que chama `coroutine.yield()` sem fim não para sozinho. No ctest, para em dez minutos.
