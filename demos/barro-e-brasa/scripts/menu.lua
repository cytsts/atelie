-- SPDX-License-Identifier: MIT
-- O que o menu desta demo tem além do comum: o Grande Forno aceso para quem venceu, a linha da partida guardada, e a pergunta antes de gravar por cima dela.
-- É o script da peça `forno`. O da cena é comum/menu.lua, e ouve cada botão antes deste.
local state = incluir("regras/state.lua")
local nova = incluir("comum/partida.lua")
local saved, lost                                            -- a partida que se pode continuar; e, se há uma que não abre, o texto que diz por quê

local function show()                                        -- quem venceu também continua: explora o que faltou. O menu comum só continua o que não acabou
  mudar_na_tela("continuar", "ativo", saved ~= nil, "menu")
  if saved then mudar_na_tela("tela", "comeca", "continuar", "menu") end
end

function comeco(furnace)
  musica("musicas/barreiro.wav")
  local why
  saved, why = state.load((recuperar() or {}).jogo)
  if why == "versão" then lost = "@menu.mais_nova" end
  for _, one in ipairs(espacos()) do if one.estado == "estragada" then lost = "@menu.estragada" end end
  if saved and saved.boss then mudar(furnace, "quadros.toca", "forno-aceso") end
  if saved then
    mudar_na_tela("guardada", "texto", ("@menu.guardada|%d|%02d|%d"):format(math.floor(saved.time / 60), math.floor(saved.time) % 60, state.count(saved.seen)), "menu")
  elseif lost then
    mudar_na_tela("guardada", "texto", lost, "menu")
    mudar_na_tela("pergunta", "texto", "@nova.certeza_estragada", "nova")
  end
  mudar_na_tela("guardada", "visivel", (saved or lost) ~= nil, "menu")
  show()
end

function acionou(name, _, screen)
  if name == "voltar" and screen == "nova" then show()
  elseif name == "novo" then
    if not saved and not lost then return nova.abre({}) end
    fechar_tela("menu")
    abrir_tela("nova")                                       -- a pergunta: os botões dela são os do menu comum
  end
end
