/**
 * @file AllocationData.h
 * @brief Definição das estruturas de dados centrais do programa: @ref Config
 *        e @ref AllocationData.
 *
 * @details Este ficheiro centraliza o programa. Após a
 * fase de parsing, toda a informação necessária para construir o grafo de
 * interferências e executar a alocação de registos está reunida num único
 * objeto @ref AllocationData, que é passado por referência entre os
 * subsistemas (Parser, Menu, RegisterAllocator).
 */

#pragma once
#include "LiveRange.h"
#include "Web.h"
#include <map>
#include <string>
#include <vector>

/**
 * @brief Configuração lida do ficheiro de registos/algoritmo.
 *
 * @details Agrega todos os parâmetros que controlam a execução do alocador:
 * quantos registos físicos estão disponíveis, que algoritmo usar e qual o
 * parâmetro numérico associado (K para spilling/splitting). É preenchida por
 * @ref Parser::parseConfigFile.
 */
struct Config {
  int numRegisters = 0; ///< Número de registos físicos disponíveis (N).
                        ///< Corresponde a r0…r(N-1).
  std::string algorithm = "basic"; ///< Nome do algoritmo: "basic", "spilling",
                                   ///< "splitting" ou "free".
  int algorithmParam =
      0; ///< Parâmetro K para spilling/splitting (0 se não aplicável).
  std::string outputFile; ///< Caminho do ficheiro de saída em modo batch (vazio
                          ///< se não usado).
};

/**
 * @brief Contentor central de todos os dados analisados e derivados.
 *
 * @details Armazena o resultado completo do processo de parsing e construção
 * das webs, e serve de interface entre os três subsistemas principais:
 *
 * 1. **Parser**, preenche `rawRanges`, `webs` e `config`.
 * 2. **RegisterAllocator**, lê `webs` e `config`; escreve `web.assignment`.
 * 3. **Menu**, lê qualquer campo para apresentação ao utilizador.
 *
 * O campo `loaded` serve de guarda para evitar que o Menu tente operar sobre
 * dados ainda não inicializados.
 */
struct AllocationData {
  /**
   * @brief Live ranges brutos por variável, tal como lidos do ficheiro.
   *
   * @details Mapa de nome de variável para lista de @ref LiveRange. Cada
   * entrada corresponde a uma linha do ficheiro de ranges. Estes dados
   * ainda não estão fundidos em webs; são o estado intermédio produzido
   * por @ref Parser::parseRangesFile e consumido por @ref Parser::buildWebs.
   */
  std::map<std::string, std::vector<LiveRange>> rawRanges;

  /**
   * @brief Lista global de webs após fusão dos live ranges.
   *
   * @details Preenchida por @ref Parser::buildWebs. Cada @ref Web
   * corresponde a um nó no grafo de interferências. O índice na lista
   * coincide com o `id` da web. O campo `web.assignment` é atualizado
   * pelo @ref RegisterAllocator após a coloração.
   */
  std::vector<Web> webs;

  Config config; ///< Configuração do algoritmo lida do ficheiro de registos.
  bool loaded =
      false; ///< `true` após parsing bem-sucedido; impede operações sem dados.
  std::string rangesFilePath; ///< Caminho do ficheiro de live ranges (para
                              ///< apresentação no Menu).
  std::string configFilePath; ///< Caminho do ficheiro de configuração (para
                              ///< apresentação no Menu).

  /**
   * @brief Indica se os dados foram carregados com sucesso.
   * @return `true` se @ref Parser::parse completou sem erros; `false` caso
   * contrário.
   */
  bool isLoaded() const { return loaded; }
};
