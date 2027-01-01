-- SPDX-License-Identifier: MIT
-- O inimigo decide: das regras da ficha dele que servem agora, sorteia uma pelo peso, e depois em quem. Só olha o que está à vista de todos.
--
-- Este arquivo devolve uma função, que recebe as regras e devolve a de escolher.
return function(rules)
  local function share(all, fight, i) return 100 * rules.fighter(fight, i).hp / rules.stats(all, fight, i).hp end

  -- Quem a regra pode mirar agora. Vazio se ela não serve.
  local function reach(all, fight, i, rule)
    local skill, when = all.golpe[rule.golpe], rule.quando
    if skill.custo > rules.fighter(fight, i).energy then return {} end
    if when == "vida ate" and share(all, fight, i) > rule.valor then return {} end
    if when == "de tantas em tantas rodadas" and fight.round % rule.valor ~= 0 then return {} end
    if when == "sozinho" and #rules.living(fight, "foes") > 1 then return {} end
    local targets, whole = rules.targets(fight, i, skill)
    local fit = {}
    for _, t in ipairs(targets) do
      if (when ~= "aliado ferido" or share(all, fight, t) <= rule.valor) and (when ~= "alvo sem estado" or not fight.status[t].states[skill.estado]) then fit[#fit + 1] = t end
    end
    return fit, whole
  end

  -- O golpe e o alvo; sem alvo se o golpe pega todos.
  return function(all, fight, i, draw)
    local choices, sum = {}, 0
    for _, name in ipairs(rules.decisions(all, fight, i)) do
      local rule = all.decisao[name]
      local fit, whole = reach(all, fight, i, rule)
      if #fit > 0 then
        sum = sum + rule.peso
        choices[#choices + 1] = {rule = rule, fit = fit, whole = whole}
      end
    end
    local drawn, chosen = draw(sum), nil
    for _, choice in ipairs(choices) do
      drawn = drawn - choice.rule.peso
      if drawn <= 0 then chosen = choice break end
    end
    local rule, fit = chosen.rule, chosen.fit
    if chosen.whole then return rule.golpe end
    if rule.mira == "qualquer" and rule.quando ~= "aliado ferido" then return rule.golpe, fit[draw(#fit)] end
    local best = fit[1]                                     -- o aliado ferido é sempre o de menos vida
    for _, t in ipairs(fit) do
      local less = share(all, fight, t) < share(all, fight, best)
      local more = share(all, fight, t) > share(all, fight, best)
      if rule.mira == "mais vida" and rule.quando ~= "aliado ferido" then less = more end
      if less then best = t end
    end
    return rule.golpe, best
  end
end
