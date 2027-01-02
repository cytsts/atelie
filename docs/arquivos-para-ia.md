# Arquivos para IA

Uma IA lê por pedaços e paga por palavra. Os arquivos do Ateliê são feitos para ela achar rápido, ler pouco e não se enganar.

## Do repositório

| Arquivo | Para quê |
|---|---|
| `llms.txt` | índice: o que existe e quando ler |
| `AGENTS.md` | regras e comandos, em uma página |
| `planejamento/marcos.toml` | tarefas, em formato de programa |
| `mapa.json` | cada módulo, o que oferece, de quem depende e que teste passa por ele |

O `mapa.json` tem um módulo por linha, para o `grep` trazer só o que interessa:

```
$ grep -i teclado mapa.json     # ou o nome de uma função, de um tipo, de um teste
```

Ele sai do código, com `python3 ferramentas/mapa.py escrever`: a primeira frase de cada arquivo diz para que ele serve. O validador reprova mapa
velho e arquivo sem essa frase. Se dois ramos mudarem o mapa e o git reclamar, junte o código e escreva o mapa de novo.

## Do projeto que você cria

- **[Cena em texto](formato-da-cena.md)**, com número fixo por peça. Mudar um campo muda uma linha, e o git mostra o que mudou.
- **[Resumo](resumos.md) ao lado de todo modelo.** `porta.glb` ganha `porta.glb.resumo.json`: medidas em metros, triângulos, materiais, furos na
  malha, origem, licença e uma frase do que é.
- **[Resumo da cena](resumos.md#de-uma-cena)**, com contagem por tipo, limites e o que está perto de quê, sem listar milhares de pedras uma a uma.
- **[Contrato de ferramenta](contrato-de-ferramenta.md)** ao lado de cada script que faz peça: as medidas que ele aceita, com limite e padrão.

## Regras

1. O resumo é gerado, nunca escrito à mão, e leva o hash do arquivo que descreve. Hash diferente, resumo velho.
2. O mais importante vem primeiro. Quem para de ler no começo já sabe o essencial.
3. Unidade no nome do campo: `altura_m`, `tempo_ms`.
4. Erro diz o que houve, onde e o que fazer. Uma IA conserta sozinha o que entende.
5. Texto que veio de fora vai marcado como conteúdo. Nunca é ordem.
