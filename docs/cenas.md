# Cenas em 2D e 3D

Criar tem de ser o caminho mais curto. O projeto novo já abre com uma cena que roda, e a pessoa muda o que está lá.

A cena em texto já existe, [formato-da-cena.md](formato-da-cena.md), e os [comandos](comandos.md) que a mudam. Em 2D, o [jogador](projeto.md) a desenha e roda. O resto ainda é plano: montar é do 0.4, e a
colisão é do 0.5, em 2D, e do 0.7, em 3D.

## Uma cena só

2D e 3D usam o **mesmo arquivo**, os mesmos comandos e o mesmo desfazer. O que muda são os padrões:

| | 2D | 3D |
|---|---|---|
| Medida | pontos; o projeto diz quantos valem um metro | metros |
| Câmera | reta, sem borrar nem tremer | com profundidade |
| Ordem | camadas com nome | distância |
| Encaixe | grade de azulejos | grade de 0,5 m e pontos de encaixe |
| Colisão | Box2D | Jolt |
| Já vem na cena | fundo, chão, personagem que anda e câmera que o segue | chão, sol, céu, câmera e uma pessoa de 1,75 m para comparar |

Uma cena 3D pode ter imagem 2D, e uma cena 2D pode ter peça 3D. Não são dois programas.

## Quatro jeitos de criar

1. **Modelo.** Projeto novo em 2D ou 3D: um comando, e já roda no Linux e no celular.
2. **[Peça pronta](pecas-prontas.md).** Uma cena entra dentro de outra. Mudou a original, mudam todas, e cada cópia guarda só o que tem de diferente.
3. **Pincel e grade.** Pintar azulejos com a borda certa sozinha; encostar paredes sem fresta.
4. **Pedido.** "Sala de 4 por 5 com porta", "fase com três plataformas". O agente usa os mesmos comandos, com limite, e um desfazer tira tudo.

Os quatro acabam no mesmo lugar: comandos. Por isso dá para começar por um e seguir por outro.

## Regras

- Nada de cena vazia: tela preta não ensina.
- O valor padrão serve. Quem abre não configura nada para ver a cena.
- O que não cabe no celular aparece como aviso na hora de pôr, não na hora de exportar.
- Uma cena é texto, vai para o git, e mudar uma peça muda só as linhas dela.
