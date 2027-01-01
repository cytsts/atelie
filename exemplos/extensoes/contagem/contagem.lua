-- SPDX-License-Identifier: MIT
-- Contagens regressivas com nome: a bomba que explode em 3 segundos, o poder que dura 10, a fase com tempo. Andam com os passos do jogo, e param com ele.
--   contagem.comecar("bomba", 3)        começa, ou recomeça
--   contagem.resta("bomba")             quantos segundos faltam, ou nil se ela não está andando
--   contagem.acabou("bomba")            true uma vez só, quando chega ao fim
--   contagem.parar("bomba")             desiste dela
contagem = {}

local left, over = {}, {}                                   -- em passos inteiros: somar segundos erraria um passo no fim de uma contagem longa
local Steps = 60

function contagem.comecar(name, seconds)
  if type(name) ~= "string" or type(seconds) ~= "number" or not (seconds > 0 and seconds < 1e6) then error("comecar: é comecar(\"nome\", segundos), com mais de zero", 0) end
  left[name], over[name] = math.ceil(seconds * Steps - 1e-6), nil
end
function contagem.parar(name) left[name], over[name] = nil, nil end
function contagem.resta(name) return left[name] and left[name] / Steps end
function contagem.acabou(name)
  local yes = over[name] == true
  over[name] = nil
  return yes
end

function contagem.passo()
  for name, steps in pairs(left) do
    if steps > 1 then left[name] = steps - 1 else left[name], over[name] = nil, true end
  end
end
function contagem.fechar() return {left = left, over = over} end
function contagem.abrir(before) if before then left, over = before.left, before.over end end
