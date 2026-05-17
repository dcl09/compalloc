/**
 * @file Output.h
 * @brief Declaração da classe @ref Output, responsável por formatar e
 *        escrever os resultados da alocação de registos.
 *
 * @details A classe Output é o último passo do pipeline do programa. Recebe
 * um @ref AllocationData completamente preenchido (incluindo os campos
 * `Web::assignment` atualizados pelo @ref RegisterAllocator) e produz a saída
 * no formato especificado no enunciado.
 *
 * ### Formato de saída
 * O formato de saída segue o especificado nas Figuras 11 e 12 do enunciado:
 * @code
 *   # Total de webs seguido da listagem dos pontos de programa de cada uma
 *   webs: 3
 *   web0: 1+,2,3,4,5,6-
 *   web1: 9+,10,11,12,13,14-,20+
 *   web2: 7+,8,9,10-
 *
 *   # Total de registos usados, seguido da atribuição a webs
 *   registers: 2
 *   r0: web0
 *   r0: web1
 *   r1: web2
 * @endcode
 *
 * Se a alocação falhou (nenhuma web foi atribuída a registo), o número de
 * registos na saída é 0 e todas as webs aparecem com "M":
 * @code
 *   registers: 0
 *   M: web0
 *   M: web1
 * @endcode
 * Neste caso, é também emitido um aviso em `stderr`.
 *
 * @note A classe é puramente utilitária (apenas métodos estáticos) e não
 * mantém estado próprio.
 */

#pragma once
#include "../datastructures/AllocationData.h"
#include <string>

/**
 * @brief Classe utilitária para formatar e escrever os resultados da alocação.
 *
 * @details Todos os métodos são estáticos. A classe é usada tanto por
 * @ref Menu::doRunAllocator (modo interativo) como por `main` no modo batch.
 */
class Output {
public:
  /**
   * @brief Escreve os resultados para o destino configurado.
   *
   * @details Se `data.config.outputFile` não estiver vazio, chama
   * @ref writeToFile. Caso contrário, escreve para `stdout`.
   *
   * Em ambos os casos, se nenhuma web foi atribuída a registo, emite um
   * aviso em `stderr`: `"Warning: Assignment to the provided number of
   * registers was not possible."`.
   *
   * @param data Dados de alocação completamente preenchidos.
   *
   * @par Complexity
   * O(W · log W) onde W = número de webs. O log W vem da construção
   * do conjunto de registos usados (`std::set`).
   */
  static void writeOutput(const AllocationData &data);

  /**
   * @brief Escreve os resultados diretamente num ficheiro de texto.
   *
   * @details Cria ou sobrescreve o ficheiro em `path` e escreve o conteúdo
   * no formato do enunciado. O ficheiro é fechado no final.
   *
   * Se nenhuma web foi atribuída a registo, emite um aviso em `stderr` e
   * escreve `registers: 0` no ficheiro, seguido de `M: webN` para cada web.
   *
   * @param data Dados de alocação completamente preenchidos.
   * @param path Caminho do ficheiro de saída.
   * @return `true` se o ficheiro foi criado/escrito com sucesso;
   *         `false` se não foi possível abrir o ficheiro.
   *
   * @par Complexity
   * O(W · P · log W) onde W = número de webs e P = pontos por web.
   * O P vem de @ref formatWebPoints; o log W vem da construção do conjunto
   * de registos usados.
   */
  static bool writeToFile(const AllocationData &data, const std::string &path);
};