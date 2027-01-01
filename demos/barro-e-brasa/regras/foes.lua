-- SPDX-License-Identifier: MIT
-- Os bichos. Cada um atende ao mesmo contrato: um passo, que o move e pode devolver um tiro. Quanto andam e quanto aguentam vem da ficha.
-- `world.solid(x, y)` diz se há parede num ponto; `hero` é o pé da Moringa. Tudo em pontos e segundos.
local foes = {gravity = 620}

-- Meia largura e altura de cada um, a partir do pé: é o que machuca e o que apanha.
foes.size = {caco = {8, 13}, pingo = {7, 15}, bolota = {8, 12}, fuligem = {8, 15}}

local function toward(from, to) return to < from and -1 or 1 end

-- Vai e vem em linha reta, de -1 a 1, a cada `period` segundos. Sem seno: a conta é a mesma em toda máquina.
local function sway(clock, period)
  local t = clock / period % 1
  return t < 0.5 and t * 4 - 1 or 3 - t * 4
end

local steps = {}

-- Caco: anda no chão, e vira na parede e na beira.
function steps.caco(foe, card, world, _, dt)
  local ahead = foe.x + foe.way * 9
  if world.solid(ahead, foe.y - 6) or not world.solid(ahead, foe.y + 4) then foe.way = -foe.way end
  foe.x = foe.x + foe.way * card.velocidade * dt
  foe.look = "caco"
end

-- Pingo: paira no lugar dele. Com a Moringa por perto, vai atrás; longe, volta.
function steps.pingo(foe, card, world, hero, dt)
  local near = (hero.x - foe.home_x) ^ 2 + (hero.y - foe.home_y) ^ 2 < card.alcance ^ 2
  local to_x, to_y = foe.home_x, foe.home_y
  if near then to_x, to_y = hero.x, hero.y - 2 end
  local dx, dy = to_x - foe.x, to_y - foe.y
  local far = math.sqrt(dx * dx + dy * dy)
  if far > 2 then
    local go = math.min(far, card.velocidade * (near and 1 or 0.6) * dt)
    local x, y = foe.x + dx / far * go, foe.y + dy / far * go
    if not world.solid(x + toward(0, dx) * 7, foe.y - 8) then foe.x = x end
    if not world.solid(foe.x, y - (dy < 0 and 16 or 0)) then foe.y = y end
  end
  foe.way = toward(foe.x, hero.x)
  foe.lift = sway(foe.clock, 1.1) * 3                        -- o balanço é só da imagem
  foe.look = "pingo"
end

-- Bolota: espera, agacha para avisar e salta para o lado da Moringa.
function steps.bolota(foe, card, world, hero, dt)
  foe.wait = foe.wait - dt
  if foe.mode == "air" then
    foe.fall = foe.fall + foes.gravity * dt
    local x, y = foe.x + foe.way * card.velocidade * dt, foe.y + foe.fall * dt
    if not world.solid(x + foe.way * 8, foe.y - 5) then foe.x = x end
    if foe.fall > 0 and world.solid(foe.x, y) then
      foe.y, foe.mode, foe.wait = y // 16 * 16, "rest", card.espera
    elseif foe.fall < 0 and world.solid(foe.x, y - 12) then
      foe.fall = 0
    else
      foe.y = y
    end
  elseif foe.mode == "warn" then
    if foe.wait <= 0 then foe.mode, foe.fall, foe.way = "air", -card.pulo, toward(foe.x, hero.x) end
  elseif foe.wait <= 0 and math.abs(hero.x - foe.x) < card.alcance and math.abs(hero.y - foe.y) < 80 then
    foe.mode, foe.wait = "warn", card.aviso
  end
  foe.look = ({air = "bolota-salta", warn = "bolota-agacha"})[foe.mode] or "bolota"
end

-- Fuligem: fica no lugar. Acende a boca para avisar, e cospe para onde a Moringa estava quando avisou.
function steps.fuligem(foe, card, _, hero, dt)
  foe.wait = foe.wait - dt
  foe.look = foe.mode == "warn" and "fuligem-avisa" or "fuligem"
  if foe.mode == "warn" then
    if foe.wait > 0 then return end
    foe.mode, foe.wait = "rest", card.espera
    local dx, dy = foe.aim_x - foe.x, foe.aim_y - (foe.y - 8)
    local far = math.max(1, math.sqrt(dx * dx + dy * dy))
    return {x = foe.x, y = foe.y - 8, vx = dx / far * card.tiro, vy = dy / far * card.tiro, half = 4, hurt = card.dano, look = "cuspe", life = 4}
  end
  foe.way = toward(foe.x, hero.x)
  if foe.wait <= 0 and (hero.x - foe.x) ^ 2 + (hero.y - foe.y) ^ 2 < card.alcance ^ 2 then
    foe.mode, foe.wait, foe.aim_x, foe.aim_y = "warn", card.aviso, hero.x, hero.y - 9
  end
end

function foes.new(kind, card, x, y)
  if not steps[kind] then error("não há o bicho " .. tostring(kind)) end
  return {kind = kind, x = x, y = y, home_x = x, home_y = y, life = card.vida, way = -1, clock = 0, wait = card.espera, mode = "rest", fall = 0, lift = 0, push = 0, hurt = 0, look = kind}
end

-- Um passo de um bicho. Devolve o tiro que ele deu, ou nada.
function foes.step(foe, card, world, hero, dt)
  foe.clock, foe.hurt = foe.clock + dt, math.max(0, foe.hurt - dt)
  if foe.push ~= 0 then                                      -- o tranco de quem apanhou
    local x = foe.x + foe.push * dt
    local way = toward(0, foe.push)
    if not world.solid(x + way * 8, foe.y - 6) and (foe.kind == "pingo" or foe.mode == "air" or world.solid(x + way * 8, foe.y + 4)) then foe.x = x end
    foe.push = math.abs(foe.push) < 12 and 0 or foe.push * 0.86
    if foe.kind == "caco" then return end
  end
  return steps[foe.kind](foe, card, world, hero, dt)
end

-- Apanhou de quem está em `from_x`. Devolve se acabou com ele.
function foes.hit(foe, much, from_x)
  foe.life = foe.life - much
  foe.hurt = 0.18
  if foe.kind ~= "fuligem" then foe.push = toward(from_x, foe.x) * 170 end
  return foe.life <= 0
end

-- As duas caixas se encostam? Cada uma é {x do meio, y do pé, meia largura, altura}.
function foes.touch(ax, ay, ahalf, atall, bx, by, bhalf, btall)
  return math.abs(ax - bx) < ahalf + bhalf and ay > by - btall and by > ay - atall
end

-- Um passo de um tiro. Devolve falso quando ele acaba.
function foes.fly(shot, world, dt)
  shot.life = shot.life - dt
  shot.x, shot.y = shot.x + shot.vx * dt, shot.y + shot.vy * dt
  return shot.life > 0 and not world.solid(shot.x + (shot.nose or 0), shot.y - (shot.belly or 0))
end

return foes
