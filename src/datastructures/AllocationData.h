/**
 * @file AllocationData.h
 * @brief Estruturas de dados centrais do programa: @ref Config e @ref
 * AllocationData.
 *
 * @details Este ficheiro define as duas estruturas cruciais para o
 * funcionamento do programa. Após a fase de parsing, toda a informação
 * necessária para construir o grafo de interferências e executar a alocação de
 * registos fica reunida num único objeto @ref AllocationData, passado por
 * referência entre os subsistemas (Parser, RegisterAllocator, Output, Menu).
 */

#pragma once
#include "LiveRange.h"
#include "Web.h"
#include <map>
#include <string>
#include <vector>

/**
 * @brief Parâmetros de configuração lidos do ficheiro de registos/algoritmo.
 *
 * @details Agrega todos os campos que controlam a execução do alocador:
 * quantos registos físicos estão disponíveis, que algoritmo usar e qual o
 * parâmetro numérico associado (K para spilling/splitting). É preenchida
 * por @ref Parser::parseConfigFile e consumida por @ref
 * RegisterAllocator::execute.
 *
 * Exemplo de ficheiro de configuração correspondente:
 * @code
 *   # comentário
 *   registers: 3
 *   algorithm: spilling, 2
 * @endcode
 */
struct Config {
  int numRegisters = 0; ///< Número de registos físicos disponíveis (N).
                        ///< Os registos são nomeados r0, r1, …, r(N-1).

  std::string algorithm = "basic"; ///< Nome do algoritmo a usar.
                                   ///< Valores válidos: "basic", "spilling",
                                   ///< "splitting", "free".

  int algorithmParam = 0; ///< Parâmetro K para os algoritmos "spilling" e
                          ///< "splitting" (número máximo de webs a
                          ///< derramar/dividir). Vale 0 para "basic" e "free".

  std::string
      outputFile; ///< Caminho do ficheiro de saída em modo batch,
                  ///< ou caminho definido interativamente pelo
                  ///< utilizador no @ref Menu. Vazio se não configurado.
};

/**
 * @brief Contentor central de todos os dados analisados e derivados.
 *
 * @details Armazena o resultado completo do processo de parsing e construção
 * das webs. Serve de interface única entre os três subsistemas principais:
 *
 * | Subsistema          | Operação sobre AllocationData                  |
 * |---------------------|------------------------------------------------|
 * | @ref Parser         | Preenche `rawRanges`, `webs` e `config`.       |
 * | @ref RegisterAllocator | Lê `webs` e `config`; escreve `web.assignment`. |
 * | @ref Menu / @ref Output | Lê qualquer campo para apresentação/escrita. |
 *
 * O campo `loaded` funciona como guarda: o @ref Menu verifica-o antes de
 * tentar qualquer operação que pressuponha dados inicializados.
 *
 * @note O objeto é criado em `main` e passado por referência a todos os
 * subsistemas, garantindo um ponto único de estado e evitando cópias.
 */
struct AllocationData {
  /**
   * @brief Live ranges brutos por variável, tal como lidos do ficheiro.
   *
   * @details Mapa de nome de variável para lista de @ref LiveRange. Cada
   * entrada da lista corresponde a uma linha do ficheiro de ranges para essa
   * variável. Estes dados ainda não estão fundidos em webs; são o estado
   * intermédio produzido por @ref Parser::parseRangesFile e consumido por
   * @ref Parser::buildWebs.
   *
   * Exemplo para o ficheiro da Figura 7 do enunciado:
   * @code
   *   rawRanges["sum"] = [ {lines:{7,8,9,10}, defs:{7}, uses:{10}} ]
   *   rawRanges["i"]   = [ {lines:{1..6}, defs:{1}, uses:{6}},
   *                        {lines:{9..12}, defs:{9}, uses:{12}}, ... ]
   * @endcode
   */
  std::map<std::string, std::vector<LiveRange>> rawRanges;

  /**
   * @brief Lista global de webs após fusão dos live ranges.
   *
   * @details Preenchida por @ref Parser::buildWebs. Cada @ref Web corresponde
   * a um nó no grafo de interferências. O índice na lista coincide com o
   * campo `Web::id`. O campo `Web::assignment` começa como "M" e é atualizado
   * pelo @ref RegisterAllocator após a coloração.
   *
   * @note Após o algoritmo de splitting (@ref
   * RegisterAllocator::runSplittingAllocation ou @ref
   * RegisterAllocator::runHybridAllocation), novas webs podem ser acrescentadas
   * a esta lista dinamicamente.
   */
  std::vector<Web> webs;

  Config config; ///< Configuração do algoritmo lida do ficheiro de registos.

  bool loaded = false; ///< `true` após parsing bem-sucedido; `false` caso
                       ///< contrário. Impede operações sem dados inicializados.

  std::string rangesFilePath; ///< Caminho do ficheiro de live ranges (para
                              ///< apresentação no @ref Menu).

  std::string configFilePath; ///< Caminho do ficheiro de configuração (para
                              ///< apresentação no @ref Menu).

  /**
   * @brief Indica se os dados foram carregados com sucesso.
   *
   * @return `true` se @ref Parser::parse completou sem erros; `false` caso
   *         contrário ou antes de qualquer parsing.
   *
   * @par Complexity
   * O(1).
   */
  bool isLoaded() const { return loaded; }
};