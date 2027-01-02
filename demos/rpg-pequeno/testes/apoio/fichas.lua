-- SPDX-License-Identifier: MIT
-- As fichas dos testes das regras. São uma cópia parada, e não as do jogo: quem muda uma ficha do jogo, ou cria outra, não mexe na conta que um
-- teste espera. Primeiro vem o padrão de cada tipo, e depois as fichas, com o que cada uma diz de diferente.
local defaults = {
  ajuste = {
    ataque = "", nivel_maximo = 20, herois_ate = 4, inimigos_ate = 5, item_ate = 99, rodadas_ate = 100, defesa_metade = 30, dano_minimo = 1, variacao = 10, critico = 5,
    critico_forca = 1.5, forte = 1.5, fraco = 0.7, guarda = 0.5, guarda_folego = 2, acerto_agilidade = 1, acerto_minimo = 25, acerto_maximo = 100,
    fuga = 50, fuga_cresce = 20,
  },
  elemento = {
    nome = "", forte = {}, fraco = {},
  },
  estado = {
    nome = "", pega = "", passa = "", turnos_de = 3, turnos_ate = 3, vida = 0, perde_vez = false, acorda = false, ataque = 1, defesa = 1,
    espirito = 1, agilidade = 1, acerto = 0,
  },
  golpe = {
    nome = "", sobre = "", tipo = "dano", alvo = "um inimigo", custo = 0, nivel = 1, usa = "ataque", forca = 1, soma = 0, acerto = 95, elemento = "",
    estado = "", chance = 100, tira = {}, folego = 0, levanta = false,
  },
  item = {
    nome = "", sobre = "", preco = 10, golpe = "",
  },
  equipamento = {
    nome = "", sobre = "", preco = 50, lugar = "arma", nivel = 1, classes = {}, vida = 0, folego = 0, ataque = 0, defesa = 0, espirito = 0,
    agilidade = 0, elemento = "", protege = {}, resiste = {},
  },
  classe = {
    nome = "", vida = 30, vida_cresce = 6, folego = 8, folego_cresce = 2, ataque = 8, ataque_cresce = 2, defesa = 6, defesa_cresce = 1.5, espirito = 6,
    espirito_cresce = 1.5, agilidade = 8, agilidade_cresce = 1, xp = 50, xp_cresce = 50, golpes = {},
  },
  heroi = {
    nome = "", sobre = "", classe = "", arma = "", roupa = "", amuleto = "",
  },
  decisao = {
    golpe = "", quando = "sempre", valor = 0, mira = "qualquer", peso = 10,
  },
  fase = {
    nome = "", aviso = "", vida_ate = 50, decisoes = {}, ataque = 1, defesa = 1, espirito = 1, agilidade = 1, elemento = "", depois = "", desenho = "",
  },
  inimigo = {
    nome = "", sobre = "", vida = 30, folego = 0, ataque = 8, defesa = 6, espirito = 6, agilidade = 8, elemento = "", resiste = {}, decisoes = {},
    fase = "", xp = 5, dinheiro = 3, deixa = "", chance = 20, desenho = "", folha = "", tamanho = 140,
  },
  grupo = {
    nome = "", inimigos = {}, nivel = 1, foge = true, fundo = "",
  },
}
local cards = {
  ajuste = {
    batalha = {ataque = "atacar"},
  },
  elemento = {
    agua = {nome = "Água", forte = {"brasa"}, fraco = {"raiz"}},
    brasa = {nome = "Brasa", forte = {"raiz"}, fraco = {"agua"}},
    breu = {nome = "Breu", forte = {"luz"}, fraco = {"breu"}},
    luz = {nome = "Luz", forte = {"breu"}, fraco = {"luz"}},
    raiz = {nome = "Raiz", forte = {"agua"}, fraco = {"brasa"}},
  },
  estado = {
    alento = {nome = "Alento", pega = "respira melhor", passa = "já respira como antes", turnos_de = 3, turnos_ate = 3, vida = 8},
    cegueira = {nome = "Cegueira", pega = "não enxerga direito", passa = "voltou a enxergar direito", turnos_de = 2, turnos_ate = 4, acerto = -35},
    firmeza = {nome = "Firmeza", pega = "fincou o pé", passa = "soltou o pé", turnos_de = 3, turnos_ate = 3, defesa = 1.6},
    sono = {nome = "Sono", pega = "pegou no sono", passa = "acordou", turnos_de = 1, turnos_ate = 3, perde_vez = true, acorda = true},
    veneno = {nome = "Veneno", pega = "está com veneno", passa = "se livrou do veneno", turnos_de = 3, turnos_ate = 5, vida = -6},
  },
  golpe = {
    apagar = {nome = "Apagar", usa = "espirito", forca = 1.9, acerto = 90, elemento = "breu"},
    atacar = {nome = "Atacar"},
    baba = {nome = "Baba", forca = 0.7, acerto = 90, elemento = "agua", estado = "cegueira", chance = 45},
    ["beber-cafe"] = {nome = "Beber café", tipo = "efeito", alvo = "um aliado", folego = 12},
    ["beber-caldo"] = {nome = "Beber caldo", tipo = "cura", alvo = "um aliado", forca = 0, soma = 45},
    bote = {nome = "Bote", forca = 1.5, acerto = 80},
    ["canto-do-fundo"] = {nome = "Canto do fundo", tipo = "efeito", alvo = "um inimigo", acerto = 65, estado = "sono"},
    ["cha-amargo"] = {nome = "Chá amargo", tipo = "efeito", alvo = "um aliado", custo = 2, nivel = 2, tira = {"veneno", "sono", "cegueira"}},
    ["cheirar-sal"] = {nome = "Cheirar sal", tipo = "cura", alvo = "um aliado", forca = 0, soma = 30, levanta = true},
    clarao = {
      nome = "Clarão", alvo = "todos os inimigos", custo = 7, nivel = 4, usa = "espirito", forca = 1, acerto = 95, elemento = "luz",
      estado = "cegueira", chance = 40,
    },
    derrubada = {nome = "Derrubada", custo = 7, nivel = 5, forca = 2.4, acerto = 85},
    emplastro = {nome = "Emplastro", tipo = "cura", alvo = "um aliado", custo = 3, usa = "espirito", forca = 1.6, soma = 8},
    espinho = {nome = "Espinho", custo = 3, usa = "espirito", forca = 1.4, acerto = 100, elemento = "raiz", estado = "veneno", chance = 35},
    fagulha = {nome = "Fagulha", custo = 3, usa = "espirito", forca = 1.5, acerto = 100, elemento = "luz"},
    faisca = {nome = "Faísca", alvo = "todos os inimigos", custo = 5, usa = "espirito", forca = 0.8, acerto = 90, elemento = "brasa"},
    ["fincar-o-pe"] = {nome = "Fincar o pé", tipo = "efeito", alvo = "todos os aliados", custo = 4, nivel = 3, estado = "firmeza"},
    ["jato-da-mina"] = {nome = "Jato da mina", custo = 5, nivel = 3, usa = "espirito", forca = 1.7, acerto = 95, elemento = "agua"},
    ["jogar-lampiao"] = {nome = "Jogar lampião", alvo = "todos os inimigos", forca = 0, soma = 35, acerto = 100, elemento = "brasa"},
    labareda = {nome = "Labareda", custo = 5, nivel = 2, usa = "espirito", forca = 1.8, acerto = 95, elemento = "brasa"},
    machadada = {nome = "Machadada", custo = 3, forca = 1.7, acerto = 85},
    ["mascar-folha"] = {nome = "Mascar folha", tipo = "efeito", alvo = "um aliado", tira = {"veneno", "sono", "cegueira"}},
    mordida = {nome = "Mordida", acerto = 92},
    ["noite-fechada"] = {
      nome = "Noite fechada", alvo = "todos os inimigos", usa = "espirito", forca = 0.8, acerto = 95, elemento = "breu", estado = "cegueira",
      chance = 30,
    },
    picada = {nome = "Picada", forca = 0.9, acerto = 90, estado = "veneno", chance = 50},
    picareta = {nome = "Picareta", forca = 1.6, acerto = 75},
    pio = {nome = "Pio", tipo = "efeito", custo = 4, acerto = 70, estado = "sono"},
    queimadura = {nome = "Queimadura", usa = "espirito", acerto = 95, elemento = "brasa"},
    ["roda-de-ervas"] = {
      nome = "Roda de ervas", tipo = "cura", alvo = "todos os aliados", custo = 8, nivel = 5, usa = "espirito", forca = 0.9, soma = 6,
      estado = "alento",
    },
    seiva = {nome = "Seiva", tipo = "cura", alvo = "um aliado", custo = 5, usa = "espirito", forca = 1.5, soma = 10},
    ["sol-de-bolso"] = {nome = "Sol de bolso", custo = 10, nivel = 6, usa = "espirito", forca = 2.6, acerto = 95, elemento = "luz"},
    ["sopro-frio"] = {nome = "Sopro frio", usa = "espirito", acerto = 95, elemento = "breu"},
  },
  item = {
    cafe = {nome = "Café", preco = 20, golpe = "beber-cafe"},
    caldo = {nome = "Caldo", preco = 12, golpe = "beber-caldo"},
    ["folha-amarga"] = {nome = "Folha amarga", preco = 8, golpe = "mascar-folha"},
    lampiao = {nome = "Lampião", preco = 30, golpe = "jogar-lampiao"},
    ["sal-grosso"] = {nome = "Sal grosso", preco = 35, golpe = "cheirar-sal"},
  },
  equipamento = {
    ["capa-encerada"] = {nome = "Capa encerada", preco = 180, lugar = "roupa", nivel = 5, vida = 8, defesa = 6, espirito = 6, protege = {"breu"}},
    ["casaco-de-la"] = {nome = "Casaco de lã", preco = 25, lugar = "roupa", defesa = 2, espirito = 1},
    ["couro-de-mina"] = {nome = "Couro de mina", preco = 90, lugar = "roupa", nivel = 3, vida = 6, defesa = 5, espirito = 3},
    ["dente-de-alho"] = {nome = "Dente de alho", preco = 40, lugar = "amuleto", resiste = {"veneno"}},
    figa = {nome = "Figa", preco = 40, lugar = "amuleto", resiste = {"sono"}},
    ["foice-curta"] = {nome = "Foice curta", preco = 30, lugar = "arma", classes = {"raizeira"}, ataque = 3, espirito = 2},
    ["foice-de-prata"] = {
      nome = "Foice de prata", preco = 140, lugar = "arma", nivel = 4, classes = {"raizeira"}, ataque = 6, espirito = 6, elemento = "raiz",
    },
    ["machado-de-lenha"] = {nome = "Machado de lenha", preco = 30, lugar = "arma", classes = {"lenhador"}, ataque = 4},
    ["machado-de-rachar"] = {nome = "Machado de rachar pedra", preco = 150, lugar = "arma", nivel = 4, classes = {"lenhador"}, ataque = 10},
    ["vara-de-acender"] = {nome = "Vara de acender", preco = 30, lugar = "arma", classes = {"lanterneira"}, ataque = 2, espirito = 3},
    ["vara-de-cobre"] = {
      nome = "Vara de cobre", preco = 140, lugar = "arma", nivel = 4, classes = {"lanterneira"}, ataque = 4, espirito = 7, elemento = "luz",
    },
  },
  classe = {
    lanterneira = {
      nome = "Lanterneira", vida = 26, vida_cresce = 5, folego = 12, folego_cresce = 3, ataque = 6, ataque_cresce = 1, defesa = 5, defesa_cresce = 1,
      espirito = 10, espirito_cresce = 2.5, agilidade = 10, agilidade_cresce = 1.2, golpes = {"fagulha", "labareda", "clarao", "sol-de-bolso"},
    },
    lenhador = {
      nome = "Lenhador", vida = 40, vida_cresce = 8, folego = 6, folego_cresce = 1.5, ataque = 10, ataque_cresce = 2.5, defesa = 8, defesa_cresce = 2,
      espirito = 4, espirito_cresce = 1, agilidade = 6, agilidade_cresce = 0.8, golpes = {"machadada", "fincar-o-pe", "derrubada"},
    },
    raizeira = {
      nome = "Raizeira", vida = 32, vida_cresce = 6, folego = 10, folego_cresce = 2.5, ataque = 7, ataque_cresce = 1.5, defesa = 6,
      defesa_cresce = 1.5, espirito = 8, espirito_cresce = 2, agilidade = 8, agilidade_cresce = 1,
      golpes = {"emplastro", "espinho", "cha-amargo", "jato-da-mina", "roda-de-ervas"},
    },
  },
  heroi = {
    dalva = {nome = "Dalva", classe = "lanterneira", arma = "vara-de-acender", roupa = "casaco-de-la"},
    nara = {nome = "Nara", classe = "raizeira", arma = "foice-curta", roupa = "casaco-de-la"},
    tiao = {nome = "Tião", classe = "lenhador", arma = "machado-de-lenha", roupa = "casaco-de-la"},
  },
  decisao = {
    apaga = {golpe = "apagar", mira = "menos vida", peso = 20},
    ["apaga-qualquer"] = {golpe = "apagar", peso = 15},
    ["baba-alguem"] = {golpe = "baba", quando = "alvo sem estado", peso = 15},
    canta = {golpe = "canto-do-fundo", quando = "alvo sem estado", peso = 12},
    ["cura-os-seus"] = {golpe = "seiva", quando = "aliado ferido", valor = 50, peso = 40},
    ["da-o-bote"] = {golpe = "bote", peso = 10},
    desespera = {golpe = "bote", quando = "vida ate", valor = 40, peso = 30},
    ["fecha-a-noite"] = {golpe = "noite-fechada", quando = "de tantas em tantas rodadas", valor = 3, peso = 40},
    morde = {golpe = "mordida", mira = "qualquer", peso = 20},
    ["morde-o-fraco"] = {golpe = "mordida", mira = "menos vida", peso = 10},
    ["noite-toda-hora"] = {golpe = "noite-fechada", peso = 20},
    pia = {golpe = "pio", quando = "alvo sem estado", peso = 15},
    ["pia-sozinho"] = {golpe = "pio", quando = "sozinho", peso = 20},
    pica = {golpe = "picada", quando = "alvo sem estado", peso = 25},
    queima = {golpe = "queimadura", peso = 15},
    ["solta-faisca"] = {golpe = "faisca", peso = 15},
    sopra = {golpe = "sopro-frio", peso = 20},
    ["usa-a-picareta"] = {golpe = "picareta", mira = "mais vida", peso = 15},
  },
  fase = {
    ["chamas-apagadas"] = {
      nome = "Chamas apagadas", aviso = "As lanternas da parede morrem uma por uma.", vida_ate = 65,
      decisoes = {"sopra", "fecha-a-noite", "canta", "apaga-qualquer"}, agilidade = 1.2, depois = "so-o-oco",
    },
    ["so-o-oco"] = {
      nome = "Só o oco", aviso = "O casco racha. O que há dentro é mais escuro.", vida_ate = 30, decisoes = {"sopra", "noite-toda-hora", "apaga"},
      defesa = 0.7, espirito = 1.2, agilidade = 1.4,
    },
  },
  inimigo = {
    ["apaga-luz"] = {
      nome = "O Apaga-luz", vida = 640, ataque = 26, defesa = 18, espirito = 48, agilidade = 14, elemento = "breu", resiste = {"veneno", "sono"},
      decisoes = {"sopra", "fecha-a-noite"}, fase = "chamas-apagadas", xp = 300, dinheiro = 200, deixa = "sal-grosso", chance = 100,
    },
    ["aranha-de-fuligem"] = {
      nome = "Aranha de fuligem", vida = 56, ataque = 24, defesa = 7, espirito = 7, agilidade = 13, elemento = "breu", resiste = {"veneno"},
      decisoes = {"morde", "pica", "morde-o-fraco"}, xp = 16, dinheiro = 7, deixa = "folha-amarga", chance = 30,
    },
    ["brasa-solta"] = {
      nome = "Brasa solta", vida = 72, folego = 15, ataque = 10, defesa = 8, espirito = 21, agilidade = 14, elemento = "brasa", resiste = {"cegueira"},
      decisoes = {"queima", "solta-faisca"}, xp = 24, dinheiro = 12, deixa = "lampiao", chance = 15,
    },
    ["limo-de-poco"] = {
      nome = "Limo de poço", vida = 66, ataque = 22, defesa = 9, espirito = 9, agilidade = 4, elemento = "agua", resiste = {"veneno", "cegueira"},
      decisoes = {"morde", "baba-alguem"}, xp = 14, dinheiro = 6, deixa = "cafe", chance = 15,
    },
    ["mineiro-oco"] = {
      nome = "Mineiro oco", vida = 135, ataque = 42, defesa = 16, espirito = 12, agilidade = 10, elemento = "breu", resiste = {"veneno"},
      decisoes = {"morde", "usa-a-picareta", "desespera"}, xp = 36, dinheiro = 18, deixa = "sal-grosso", chance = 25,
    },
    ["morcego-cego"] = {
      nome = "Morcego cego", vida = 24, folego = 8, ataque = 11, defesa = 3, espirito = 5, agilidade = 15, elemento = "breu",
      decisoes = {"morde", "pia", "pia-sozinho"}, xp = 8, dinheiro = 3, deixa = "folha-amarga", chance = 20,
    },
    ["rato-de-sal"] = {
      nome = "Rato de sal", vida = 28, ataque = 11, defesa = 4, espirito = 3, agilidade = 9, decisoes = {"morde", "da-o-bote"}, xp = 7, dinheiro = 3,
      deixa = "caldo", chance = 20,
    },
    ["toco-andante"] = {
      nome = "Toco andante", vida = 120, folego = 15, ataque = 33, defesa = 14, espirito = 10, agilidade = 5, elemento = "raiz",
      decisoes = {"morde", "da-o-bote", "cura-os-seus"}, xp = 24, dinheiro = 10, deixa = "caldo", chance = 40,
    },
  },
  grupo = {
    chamine = {nome = "A chaminé", inimigos = {"aranha-de-fuligem", "aranha-de-fuligem"}, nivel = 3},
    escoras = {nome = "As escoras", inimigos = {"toco-andante", "aranha-de-fuligem", "toco-andante"}, nivel = 4},
    ["farol-de-dentro"] = {nome = "O farol de dentro", inimigos = {"apaga-luz"}, nivel = 6, foge = false},
    ["fogao-velho"] = {nome = "O fogão velho", inimigos = {"brasa-solta", "brasa-solta"}, nivel = 4},
    poco = {nome = "O poço", inimigos = {"limo-de-poco", "morcego-cego"}, nivel = 2},
    ratos = {nome = "Ratos na entrada", inimigos = {"rato-de-sal", "rato-de-sal"}, nivel = 1},
    ["ratos-e-morcego"] = {nome = "Ratos e um morcego", inimigos = {"rato-de-sal", "morcego-cego", "rato-de-sal"}, nivel = 1},
    ["turno-da-noite"] = {nome = "O turno da noite", inimigos = {"mineiro-oco", "morcego-cego", "brasa-solta"}, nivel = 5},
  },
}
return {defaults = defaults, cards = cards}
