// SPDX-License-Identifier: MIT
// O comando de um evento em português que se lê, e o que se escreve em cada campo dele. Tudo sai da lista única, `event_commands`: um comando novo entra lá, e
// aqui só ganha a frase. Não conhece janela. O guia é docs/eventos.md.
#pragma once
#include "atelie/story.h"

namespace atelie {
std::string event_title(const EventCommand&);               // "Mostrar uma fala"
std::string event_group(std::string_view group);            // "Conversa", o título de um pedaço do menu
std::string event_label(std::string_view field);            // "Ao menos"
std::string trigger_title(std::string_view trigger);        // "Quem joga age perto"
std::string say_line(const EventLine&, const Tales&);       // "Dá Limão (3)"
std::string say_conditions(const Arguments&, const Tales&);  // "a chave bau-aberto ligada, e Limão (3) na bolsa"; vazio se não há nenhuma
std::string say_page(const EventPage&, const Tales&);       // o gatilho e as condições

std::string show_value(const Value&);                       // como aparece num campo: a lista vai separada por vírgula, e o número, com a vírgula do português
Value read_value(const EventField&, std::string_view typed);  // o que a pessoa escreveu; o que não serve, `event_misfit` recusa
bool takes_many(const EventField&);                         // cabe mais de um nome
EventLines first_lines(const EventCommand&);                // como o comando nasce: a escolha já com duas respostas
}  // namespace atelie
