-- SPDX-License-Identifier: MIT
-- A Moringa: do que se apertou e do que há em volta, decide o que pedir à física. Não conhece tecla nem cena.
-- A borda tolerante e o pulo guardado são da física do motor; aqui ficam a parede, o peso, o golpe e o susto de quem se fere.
local hero = {half = 5, tall = 18, strike_time = 0.15, strike_wait = 0.3, safe_time = 1.2, late = 0.08}

function hero.new(way)
  return {way = way or 1, lock = 0, lock_way = 0, wall = 0, wall_time = 0, strike = 0, rest = 0, safe = 0, heavy = false, hurt = 0, swing = 0, air = 0, twice = false}
end

-- `want`: {way, jump, held, down, strike}. `is`: {ground, wall, vx, vy}. `card` é a ficha dela.
-- Devolve {way, jump, cut, drop, launch = {x, y}, heavy, events = {...}}.
function hero.step(h, want, is, skills, card, dt)
  local out = {way = want.way, events = {}}
  local function add(name) out.events[#out.events + 1] = name end
  for _, clock in ipairs{"lock", "wall_time", "strike", "rest", "safe", "hurt"} do h[clock] = math.max(0, h[clock] - dt) end

  if h.heavy then
    if is.ground then
      h.heavy = false
      add("slam")
    else
      out.way, out.heavy = 0, true
      return out
    end
  end

  if h.lock > 0 then out.way = h.lock_way elseif want.way ~= 0 then h.way = want.way < 0 and -1 or 1 end
  if is.wall ~= 0 and not is.ground then h.wall, h.wall_time = is.wall, 0.1 end
  if is.ground then h.wall_time, h.air, h.twice = 0, 0, false else h.air = h.air + dt end
  h.on_wall = skills.garra and is.wall ~= 0 and not is.ground and is.vy > 0 or false

  if want.jump then
    if is.ground then
      out.jump = true
      add("jump")
    elseif skills.garra and h.wall_time > 0 then
      h.lock, h.lock_way, h.way, h.wall_time = card.parede_tempo, -h.wall, -h.wall, 0
      out.launch, out.way = {-h.wall * card.parede_lado, -card.parede_cima}, -h.wall
      add("kick")
    elseif h.air <= hero.late and is.vy >= 0 then            -- acabou de sair da beira: ainda é o primeiro pulo
      out.jump = true
      add("jump")
    else
      out.jump = true                                        -- sem o segundo pulo, a física guarda o pedido para quando ela pousar
      if skills.duplo and not h.twice then h.twice = true; add("steam") end
    end
  elseif not want.held then
    out.cut = is.vy < 0
  end

  if want.down then
    if is.ground then
      out.drop = true
    elseif skills.peso then
      h.heavy, out.heavy, out.way, out.launch = true, true, 0, nil
      add("heavy")
      return out
    end
  end
  if h.on_wall and not out.launch and not out.jump and is.vy > card.parede_desce then out.launch = {is.wall * 20, card.parede_desce} end

  if want.strike and h.rest == 0 then
    h.strike, h.rest, h.swing = hero.strike_time, hero.strike_wait, h.swing + 1
    add("strike")
  end
  return out
end

-- Onde o golpe alcança: {x do meio, y do pé, meia largura, altura}. Nada, se não está golpeando.
function hero.reach(h, x, y)
  if h.strike > 0 then return x + h.way * 15, y + 2, 15, 24 end
end

-- Feriu-se, com o perigo em `from_x`. Devolve para onde o tranco a joga, ou nada se ela ainda está a salvo do último.
function hero.hurt_by(h, x, from_x)
  if h.safe > 0 then return end
  h.safe, h.hurt, h.heavy = hero.safe_time, 0.25, false
  h.lock, h.lock_way = 0.2, x < from_x and -1 or 1
  return {h.lock_way * 120, -150}
end

-- O desenho que ela mostra agora.
function hero.look(h, is)
  if h.hurt > 0 then return "fere" end
  if h.heavy then return "peso" end
  if h.strike > 0 then return "golpe" end
  if h.on_wall then return "parede" end
  if not is.ground then return is.vy < 0 and "pula" or "cai" end
  return math.abs(is.vx) > 8 and "anda" or "para"
end

return hero
