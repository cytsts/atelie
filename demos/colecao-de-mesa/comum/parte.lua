-- SPDX-License-Identifier: MIT
-- Um jogo dentro da coleção: as funções do motor com o nome do jogo na frente das telas, e com os espaços dele. montar.py o inclui em cada script.
-- `nome` é a pasta do jogo; `espaco`, o primeiro dos dez espaços em que ele guarda.
local motor = {abrir_tela = abrir_tela, fechar_tela = fechar_tela, criar_tela = criar_tela, mudar_na_tela = mudar_na_tela, ler_da_tela = ler_da_tela,
  por_na_tela = por_na_tela, guardar = guardar, recuperar = recuperar, abrir = abrir}

return function(nome, espaco)
  local frente, parte = nome .. "-", {}
  local function tela(qual) return qual and frente .. qual end

  function parte.abrir_tela(qual) return motor.abrir_tela(tela(qual)) end
  function parte.fechar_tela(qual)
    if qual then return motor.fechar_tela(tela(qual)) end
    return motor.fechar_tela()
  end
  function parte.criar_tela(qual) return motor.criar_tela(tela(qual)) end
  function parte.mudar_na_tela(item, campo, valor, qual)
    if qual then return motor.mudar_na_tela(item, campo, valor, tela(qual)) end
    return motor.mudar_na_tela(item, campo, valor)
  end
  function parte.ler_da_tela(item, campo, qual)
    if qual then return motor.ler_da_tela(item, campo, tela(qual)) end
    return motor.ler_da_tela(item, campo)
  end
  function parte.por_na_tela(item)
    local novo = {}
    for campo, valor in pairs(item) do novo[campo] = valor end
    novo.tela = tela(item.tela)
    return motor.por_na_tela(novo)
  end
  function parte.guardar(partida, qual, titulo)
    local no_meio = not qual and partida.jogo and not partida.acabou
    return motor.guardar(partida, espaco + (qual or 0), titulo or (no_meio and nome or ""))   -- pelo título, a estante sabe de quem é
  end
  function parte.recuperar(qual) return motor.recuperar(espaco + (qual or 0)) end
  function parte.fechar_jogo() motor.abrir("cenas/estante.cena.toml") end

  function parte.acionou(funcao)                             -- o jogo recebe o nome da tela como o conhece
    return function(item, valor, qual)
      if qual and qual:sub(1, #frente) == frente then qual = qual:sub(#frente + 1) end
      return funcao(item, valor, qual)
    end
  end
  return parte
end
