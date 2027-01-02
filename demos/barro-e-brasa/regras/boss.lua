-- SPDX-License-Identifier: MIT
-- O Fole, o chefe. Três fases, e três golpes: a rajada rente ao chão, o salto que levanta poeira e a fuligem que cai do teto.
-- Todo golpe avisa antes. A ordem é fixa: quem aprende, ganha. Os números vêm da ficha.
local boss = {half = 25, tall = 32, gravity = 620}

-- O que ele faz em cada fase, na ordem, e de novo.
boss.plans = {{"gust", "gust", "leap"}, {"leap", "gust", "rain"}, {"rain", "leap", "gust", "gust", "leap"}}
local looks = {wait = "para", gust = "puxa", leap = "agacha", rain = "puxa", air = "salta", blow = "sopra", tired = "cansado", down = "caido"}

function boss.new(card, x, y, left, right)
  return {x = x, y = y, floor = y, left = left, right = right, life = card.vida, top = card.vida, way = -1, mode = "wait", clock = 1.2, phase = 1, turn = 0, hurt = 0, fall = 0, speed = 0, blows = 0, look = "para"}
end

function boss.phase_of(life, top)
  return life > top * 2 / 3 and 1 or life > top / 3 and 2 or 3
end

local function pace(card, b) return card["aviso_" .. b.phase] end

-- Um passo. Devolve a lista do que aconteceu: {kind = "warn" | "gust" | "wave" | "mark" | "rock" | "land" | "jump" | "blow", ...}.
function boss.step(b, card, hero, dt)
  local events = {}
  local function add(e) events[#events + 1] = e end
  b.hurt = math.max(0, b.hurt - dt)
  if b.mode == "down" then b.look = looks.down; return events end
  b.clock = b.clock - dt

  if b.mode == "air" then
    b.fall = b.fall + boss.gravity * dt
    b.x, b.y = b.x + b.speed * dt, b.y + b.fall * dt
    if b.y >= b.floor then
      b.y, b.mode, b.clock = b.floor, "tired", card["descanso_" .. b.phase]
      add{kind = "land", x = b.x, y = b.y}
      for _, way in ipairs{-1, 1} do add{kind = "wave", x = b.x + way * boss.half, y = b.y, vx = way * card.onda} end
    end
  elseif b.clock <= 0 then
    if b.mode == "wait" or b.mode == "tired" then            -- escolhe o golpe e avisa
      local plan = boss.plans[b.phase]
      b.turn = b.turn % #plan + 1
      b.mode, b.clock, b.way = plan[b.turn], pace(card, b), hero.x < b.x and -1 or 1
      add{kind = "warn", what = b.mode}
      if b.mode == "rain" then
        b.marks = {}
        for i = -2, 2 do
          local x = hero.x + i * card.vao
          if x > b.left + 8 and x < b.right - 8 then b.marks[#b.marks + 1] = x; add{kind = "mark", x = x, time = b.clock} end
        end
      end
    elseif b.mode == "gust" then
      b.mode, b.blows, b.clock = "blow", b.phase == 3 and 2 or 1, 0
    elseif b.mode == "blow" then
      if b.blows > 0 then
        b.blows, b.clock = b.blows - 1, 0.8                -- entre uma rajada e a outra dá para pousar e pular de novo
        add{kind = "gust", x = b.x + b.way * 30, y = b.y, vx = b.way * card.rajada}
      else
        b.mode, b.clock = "tired", card["descanso_" .. b.phase]
      end
    elseif b.mode == "leap" then                             -- cai onde a Moringa está agora, sem passar da parede
      local to = math.max(b.left + 34, math.min(b.right - 34, hero.x))
      local time = 2 * card.salto / boss.gravity
      b.mode, b.fall, b.speed = "air", -card.salto, (to - b.x) / time
      add{kind = "jump"}
    elseif b.mode == "rain" then
      for _, x in ipairs(b.marks) do add{kind = "rock", x = x} end
      b.mode, b.clock = "tired", card["descanso_" .. b.phase]
    end
  end
  b.look = looks[b.mode]
  return events
end

-- Apanhou. Devolve "down" se acabou, "phase" se mudou de fase, ou nada. A fase nova começa com um descanso.
function boss.hit(b, much)
  if b.mode == "down" then return end
  b.life, b.hurt = math.max(0, b.life - much), 0.14
  if b.life == 0 then b.mode, b.look, b.y = "down", looks.down, b.floor; return "down" end
  local phase = boss.phase_of(b.life, b.top)
  if phase ~= b.phase then
    b.phase, b.turn = phase, 0
    if b.mode ~= "air" then b.mode, b.clock = "tired", 1.3 end
    return "phase"
  end
end

return boss
