/**
 * @file Parser.h
 * @brief Declaração da classe @ref Parser, responsável por ler e interpretar
 *        os dois ficheiros de entrada e construir as webs.
 *
 * @details O Parser opera em três fases sequenciais, todas desencadeadas pela
 * chamada pública a @ref Parser::parse:
 *
 * 1. **parseRangesFile**, lê o ficheiro de live ranges e produz
 *    `AllocationData::rawRanges`.
 * 2. **parseConfigFile**, lê o ficheiro de configuração e preenche
 *    `AllocationData::config`.
 * 3. **buildWebs**, funde os live ranges brutos em webs e preenche
 *    `AllocationData::webs`.
 *
 * Todos os erros de formato são acumulados e lançados como uma única
 * `std::runtime_error` no final de cada fase, de modo a apresentar todos os
 * problemas de uma só vez em vez de abortar ao primeiro erro.
 */

#pragma once
#include "../datastructures/AllocationData.h"
#include "../datastructures/LiveRange.h"
#include "../datastructures/Web.h"
#include <map>
#include <string>
#include <vector>

/**
 * @brief Classe utilitária (apenas métodos estáticos) para análise dos
 *        ficheiros de entrada e construção das estruturas de dados internas.
 *
 * @details Não mantém estado próprio, todos os resultados são escritos
 * diretamente no objeto @ref AllocationData fornecido por referência. A classe
 * é usada tanto no modo interativo (@ref Menu::doLoad) como no modo batch
 * (`main` com argumento `-b`).
 */
class Parser {
public:
  /**
   * @brief Ponto de entrada principal: lê ambos os ficheiros e constrói as
   * webs.
   *
   * @details Executa as três fases em sequência:
   * 1. @ref parseRangesFile, produz `data.rawRanges`.
   * 2. @ref parseConfigFile, produz `data.config`.
   * 3. @ref buildWebs      , produz `data.webs`.
   *
   * Repõe `data` a um estado vazio no início, garantindo que chamadas
   * repetidas não acumulam dados de execuções anteriores.
   * Define `data.loaded = true` apenas se todas as fases terminarem sem erro.
   *
   * @param rangesFile Caminho para o ficheiro de live ranges.
   * @param configFile Caminho para o ficheiro de configuração.
   * @param data       Estrutura de saída; é reposta a zero antes do parsing.
   *
   * @throws std::runtime_error Se qualquer um dos ficheiros não puder ser
   *         aberto ou contiver erros de formato.
   *
   * @par Complexity
   * O(L·P·log P + V·R²·P), dominado por @ref buildWebs, onde L = número
   * de linhas nos ficheiros, P = pontos por range, V = variáveis, R = ranges
   * por variável.
   */
  static void parse(const std::string &rangesFile,
                    const std::string &configFile, AllocationData &data);

private:
  /**
   * @brief Lê o ficheiro de live ranges e preenche `data.rawRanges`.
   *
   * @details Cada linha não comentada tem o formato:
   * @code
   *   varName: ponto1[+], ponto2, ..., pontoN[-]
   * @endcode
   * O sufixo `+` indica ponto de definição; o sufixo `-` indica último uso.
   * Linhas começadas por `#` são ignoradas. Erros são acumulados e lançados
   * no final como uma única `std::runtime_error`.
   *
   * @param filename Caminho para o ficheiro de live ranges.
   * @param data     Estrutura onde os ranges são armazenados em `rawRanges`.
   *
   * @throws std::runtime_error Com a lista completa de erros encontrados.
   *
   * @par Complexity
   * O(L·P·log P) onde L = número de linhas no ficheiro,
   * P = número de pontos de programa por range (inserção em `std::set`).
   */
  static void parseRangesFile(const std::string &filename,
                              AllocationData &data);

  /**
   * @brief Lê o ficheiro de configuração e preenche `data.config`.
   *
   * @details Formato esperado:
   * @code
   *   registers: N
   *   algorithm: basic | free | spilling, K | splitting, K
   * @endcode
   * Linhas começadas por `#` são ignoradas. Ambas as chaves são obrigatórias.
   * O parâmetro K é obrigatório para "spilling" e "splitting", e deve ser
   * um inteiro positivo.
   *
   * @param filename Caminho para o ficheiro de configuração.
   * @param data     Estrutura onde a configuração é escrita em `config`.
   *
   * @throws std::runtime_error Com a lista completa de erros encontrados.
   *
   * @par Complexity
   * O(L) onde L = número de linhas no ficheiro (parsing puramente linear).
   */
  static void parseConfigFile(const std::string &filename,
                              AllocationData &data);

  /**
   * @brief Funde os live ranges brutos em webs e preenche `data.webs`.
   *
   * @details Algoritmo greedy de fusão por variável:
   *
   * Para cada variável, percorre os seus live ranges. Para cada range:
   * - Procura webs existentes dessa variável que devam ser fundidas com o
   *   range (via @ref Web::shouldMerge).
   * - Se não existir nenhuma, cria uma nova web com esse range como semente.
   * - Se existir uma ou mais, funde todas no primeiro candidato encontrado.
   * - Após cada fusão, repete a procura para garantir o fecho transitivo
   *   (duas webs que não eram candidatas entre si podem sê-lo após absorverem
   *   um range comum).
   *
   * No final, os IDs das webs são reatribuídos sequencialmente para garantir
   * que coincidem com o índice em `data.webs`.
   *
   * @param data Estrutura com `rawRanges` já preenchido; `webs` é escrito aqui.
   *
   * @par Complexity
   * O(V·R²·P) no pior caso, onde V = número de variáveis, R = número de
   * live ranges por variável, P = número de pontos por range. Para entradas
   * típicas de compiladores, R e P são pequenos, tornando isto praticamente
   * linear em V.
   */
  static void buildWebs(AllocationData &data);

  /**
   * @brief Remove espaços e caracteres de controlo do início e fim de uma
   * string.
   *
   * @param s String a limpar.
   * @return Cópia da string sem espaços iniciais nem finais.
   *
   * @par Complexity
   * O(|s|).
   */
  static std::string trim(const std::string &s);

  /**
   * @brief Interpreta um token de ponto de programa como "12+", "7-" ou "8".
   *
   * @details Remove o sufixo `+` ou `-` (se presente), define as flags
   * correspondentes e converte o restante para inteiro. Lança exceção se
   * o token estiver malformado ou se o número for inválido.
   *
   * @param token  String a interpretar (ex: "12+", "7-", "8").
   * @param isDef  Saída: `true` se o token terminar em '+'.
   * @param isUse  Saída: `true` se o token terminar em '-'.
   * @return O número de linha como inteiro positivo.
   *
   * @throws std::runtime_error Se o token estiver vazio, malformado ou
   *         contiver caracteres não numéricos após remoção do sufixo.
   *
   * @par Complexity
   * O(|token|).
   */
  static int parsePoint(const std::string &token, bool &isDef, bool &isUse);
};
