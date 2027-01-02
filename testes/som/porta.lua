-- SPDX-License-Identifier: MIT
-- Uma floresta com passarinhos, e uma porta que range no lugar dela. Quando o chefe chega, a música muda.
local chuva

function comeco()
  musica("floresta.wav")
  chuva = tocar{arquivo = "chuva.wav", grupo = "ambiente", repetir = true, volume = 0.5}
end

function abriu()
  tocar{arquivo = "porta.wav", em = {12, 4, 1}}
end

function chefe()
  musica("chefe.wav", 1)                                    -- a da floresta some em um segundo, enquanto esta chega
  volume("ambiente", 0.3)
  if tocando(chuva) then parar(chuva, 2) end
end
