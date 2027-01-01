-- SPDX-License-Identifier: MIT
-- O que a pessoa pediu neste passo, por tecla, controle, mouse ou dedo. É o único lugar que pergunta isso ao motor.
local controls = {}
local tap, age = nil, 99                                     -- onde o mouse ou o dedo encostou por último, e há quantos passos

-- `near(x, y)` diz se há ali algo em que bater: tocar nele é golpe, e tocar em outro lugar é pulo.
function controls.read(near)
  local at = dedo()
  if at then tap, age = at, 0 else age = age + 1 end
  local jump, strike = apertou("pular"), apertou("agir")
  if jump and tap and age < 3 and near(tap[1], tap[2]) then jump, strike = false, true end
  local way = acao("direita") - acao("esquerda")
  if math.abs(way) < 0.25 then way = 0 end
  return {
    way = way, jump = jump, strike = strike, pause = apertou("voltar"), down = apertou("baixo") and acao("baixo") > 0.5,
    held = acao("pular") > 0.5 or tap ~= nil and age < 20,   -- o toque não fica apertado: o pulo dele sai inteiro
  }
end

return controls
