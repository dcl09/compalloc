/**
 * @file Parser.h
 * @brief Declaração da classe @ref Parser, responsável por ler e interpretar
 *        os dois ficheiros de entrada e construir as webs.
 *
 * @details O Parser opera em três fases sequenciais, todas desencadeadas pela
 * chamada pública a @ref Parser::parse:
 *
 * ### parseRangesFile
 * Lê o ficheiro de live ranges linha a linha. Cada linha não comentada
 * tem o formato `varName: p1[+], p2, ..., pN[-]`. O resultado é armazenado
 * em `AllocationData::rawRanges`.
 *
 * ### parseConfigFile
 * Lê o ficheiro de configuração e extrai o número de registos e o algoritmo
 * a usar. O resultado é armazenado em `AllocationData::config`.
 *
 * ### buildWebs
 * Funde os live ranges brutos em webs usando um algoritmo greedy. O resultado
 * é armazenado em `AllocationData::webs`.
 *
 * **Tratamento de erros**: todos os erros de formato são acumulados durante
 * cada fase e lançados como uma única `std::runtime_error` no final,
 * de modo a apresentar todos os problemas de uma vez.
 *
 * @note A classe é puramente utilitária (apenas métodos estáticos) e não
 * mantém estado próprio. Todos os resultados são escritos diretamente no
 * @ref AllocationData fornecido por referência.
 */

#pragma once
#include "../datastructures/AllocationData.h"
#include "../datastructures/LiveRange.h"
#include "../datastructures/Web.h"
#include <map>
#include <string>
#include <vector>

/**
 * @brief Classe utilitária para análise dos ficheiros de entrada e construção
 *        das estruturas de dados internas.
 *
 * @details Todos os métodos são estáticos. A classe é usada tanto no modo
 * interativo (@ref Menu::doLoad) como no modo batch (em `main` com argumento
 * `-b`).
 *
 * ### Exemplo de uso
 * @code
 *   AllocationData data;
 *   Parser::parse("ranges.txt", "config.txt", data);
 *   // data.webs e data.config estão agora preenchidos
 * @endcode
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
   * O objeto `data` é reposto a um estado vazio no início, garantindo que
   * chamadas repetidas (ex: recarregar ficheiros no Menu) não acumulam dados
   * de execuções anteriores. Define `data.loaded = true` apenas se todas as
   * fases terminarem sem erro.
   *
   * @param rangesFile Caminho para o ficheiro de live ranges.
   * @param configFile Caminho para o ficheiro de configuração.
   * @param data       Estrutura de saída; é reposta a zero antes do parsing.
   *
   * @throws std::runtime_error Se qualquer ficheiro não puder ser aberto ou
   *         contiver erros de formato. A mensagem inclui a lista completa de
   *         erros encontrados.
   *
   * @par Complexity
   * O(L·P·log P + V·R²·P) onde:
   * - L = número de linhas nos ficheiros de entrada,
   * - P = número de pontos de programa por range,
   * - V = número de variáveis distintas,
   * - R = número de live ranges por variável.
   * O termo dominante é @ref buildWebs.
   */
  static void parse(const std::string &rangesFile,
                    const std::string &configFile, AllocationData &data);

private:
  /**
   * @brief Lê o ficheiro de live ranges e preenche `data.rawRanges`.
   *
   * @details Processa cada linha não comentada no formato:
   * @code
   *   varName: ponto1[+], ponto2, ..., pontoN[-]
   * @endcode
   * - O sufixo `+` indica ponto de definição (armazenado em `LiveRange::defs`).
   * - O sufixo `-` indica último uso (armazenado em `LiveRange::uses`).
   * - Linhas começadas por `#` e linhas vazias são ignoradas.
   * - Erros são acumulados e lançados em bloco no final.
   *
   * Cada linha válida acrescenta um @ref LiveRange à lista da variável
   * correspondente em `data.rawRanges`. Vários live ranges da mesma variável
   * podem existir (uma linha por range).
   *
   * @param filename Caminho para o ficheiro de live ranges.
   * @param data     Estrutura onde os ranges são armazenados em `rawRanges`.
   *
   * @throws std::runtime_error Com a lista completa de erros encontrados.
   *
   * @par Complexity
   * O(L·P·log P) onde L = número de linhas e P = pontos por range
   * (a inserção em `std::set` é O(log P) por elemento).
   */
  static void parseRangesFile(const std::string &filename,
                              AllocationData &data);

  /**
   * @brief Lê o ficheiro de configuração e preenche `data.config`.
   *
   * @details Formato esperado (comentários com `#` são ignorados):
   * @code
   *   registers: N
   *   algorithm: basic | free | spilling, K | splitting, K
   * @endcode
   * Ambas as chaves (`registers` e `algorithm`) são obrigatórias. O parâmetro
   * K é obrigatório para "spilling" e "splitting", e deve ser um inteiro
   * positivo. Chaves desconhecidas também geram erros.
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
   * @details Implementa um algoritmo greedy de fusão por variável:
   *
   * Para cada variável, e para cada live range dessa variável:
   * 1. Procura webs existentes que devam ser fundidas com o range
   *    (via @ref Web::shouldMerge).
   * 2. Se não existir nenhuma, cria uma nova web com o range como semente.
   * 3. Se existir uma ou mais, funde todas no primeiro candidato.
   * 4. Após cada fusão, repete a procura para garantir o **fecho transitivo**:
   *    duas webs que não eram candidatas entre si podem sê-lo após absorverem
   *    um range comum.
   *
   * No final, os IDs das webs são reatribuídos sequencialmente para garantir
   * que `web.id == índice em data.webs`.
   *
   * @param data Estrutura com `rawRanges` já preenchido; `webs` é escrito aqui.
   *
   * @par Complexity
   * O(V·R²·P) no pior caso, onde V = número de variáveis, R = número de
   * live ranges por variável, P = pontos por range. Para entradas típicas
   * de compiladores (R e P pequenos), é praticamente linear em V.
   */
  static void buildWebs(AllocationData &data);

  /**
   * @brief Remove espaços e caracteres de controlo do início e fim de uma
   * string.
   *
   * @param s String a limpar.
   * @return Cópia da string sem espaços/tabs/newlines iniciais ou finais.
   *
   * @par Complexity
   * O(|s|).
   */
  static std::string trim(const std::string &s);

  /**
   * @brief Interpreta um token de ponto de programa (ex: "12+", "7-", "8").
   *
   * @details Remove o sufixo `+` ou `-` (se presente) e define as flags de
   * saída correspondentes. O restante é convertido para inteiro. Lança
   * exceção se o token estiver malformado ou vazio.
   *
   *
   * @param token  String a interpretar.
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