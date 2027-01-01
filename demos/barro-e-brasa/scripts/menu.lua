-- SPDX-License-Identifier: MIT
-- O menu: continuar, começar de novo, opções e sair.
local state = incluir("regras/state.lua")
local GAME = "cenas/jogo.cena.toml"
local saved, lost                                            -- a partida guardada; e, se ela não abre, o texto que diz por quê

local function start()
  guardar(state.new(), 1, "b1")
  abrir(GAME)
end

function comeco()
  musica("musicas/barreiro.wav")
  local why
  saved, why = state.load(recuperar(1))
  if why == "versão" then lost = "@menu.mais_nova" end
  for _, one in ipairs(espacos()) do if one.espaco == 1 and one.estado == "estragada" then lost = "@menu.estragada" end end
  if saved and saved.boss then mudar("forno", "quadros.toca", "forno-aceso") end
  abrir_tela("menu")
  if not saved then
    if lost then mudar_na_tela("guardada", "texto", lost); mudar_na_tela("guardada", "visivel", true) end
    return mudar_na_tela("continuar", "ativo", false)
  end
  mudar_na_tela("guardada", "texto", ("@menu.guardada|%d|%02d|%d"):format(math.floor(saved.time / 60), math.floor(saved.time) % 60, state.count(saved.seen)))
  mudar_na_tela("guardada", "visivel", true)
end

function acionou(name)
  tocar("sons/clique.wav")
  if name == "continuar" then abrir(GAME)
  elseif name == "jogar" then
    if not saved and not lost then return start() end
    abrir_tela("confirma")
    if lost then mudar_na_tela("pergunta", "texto", "@menu.certeza_estragada", "confirma") end
  elseif name == "sim" then start()
  elseif name == "nao" then fechar_tela("confirma")
  elseif name == "opcoes" then abrir_opcoes()
  elseif name == "sair" then fechar_jogo() end
end
