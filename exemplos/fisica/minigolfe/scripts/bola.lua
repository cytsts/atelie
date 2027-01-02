-- SPDX-License-Identifier: MIT
-- A bola: parada, puxe o dedo ou o mouse para trás, em qualquer lugar da tela, e solte: quanto mais longe, mais forte. Nas teclas, as setas viram a mira e
-- o pulo dá a tacada mais forte. Se o dedo some sem soltar, porque a janela perdeu a vez, não há tacada. Ela para sozinha pelo amortecimento, que está na cena.
local FORCA = 240         -- pontos por segundo, na tacada mais forte
local PUXADA = 60         -- quantos pontos o dedo anda até ela
local MENOR = 4           -- menos que isto é só um toque, e não dá tacada

local eu, inicio          -- `inicio`: onde o dedo encostou
local graus, puxada = 0, 0

function comeco(quem)
  eu = quem
end

local function bater(forca)
  lancar(eu, {math.cos(math.rad(graus)) * FORCA * forca, math.sin(math.rad(graus)) * FORCA * forca})
  mudar(eu, "conta.tacadas", (ler(eu, "conta.tacadas") or 0) + 1)
end

function passo(segundos)
  local v = velocidade(eu)
  local parada = v[1] == 0 and v[2] == 0
  mudar("mira", "imagem.visivel", parada)
  if not parada then inicio = nil return end

  if inicio and soltou() then
    inicio = nil
    if puxada > MENOR then bater(math.min(puxada / PUXADA, 1)) end
    return                -- o toque também vale como o pulo, e aqui não
  end
  local agora, forca = dedo(), 1
  if agora then
    inicio = inicio or agora
    local x, y = inicio[1] - agora[1], inicio[2] - agora[2]
    puxada = math.sqrt(x * x + y * y)
    if puxada > MENOR then graus = math.deg(math.atan(y, x)) end
    forca = math.min(puxada / PUXADA, 1)
  else
    inicio = nil
    graus = graus + (acao("direita") - acao("esquerda")) * 90 * segundos
    if apertou("pular") then bater(1) end
  end
  mover("mira", ler(eu, "lugar.em"))
  girar("mira", graus)
  escalar("mira", {0.2 + 0.8 * forca, 1})
end
