/**
 * @file LiveRange.h
 * @brief Definição da estrutura LiveRange, que representa um intervalo de vida
 *        de uma variável num programa.
 *
 * @details Um live range descreve o conjunto de pontos de programa (números de
 * linha) em que um determinado valor de uma variável está "vivo", ou seja,
 * pode ainda ser lido no futuro. Cada live range regista também quais os
 * pontos onde o valor é definido (escrita) e onde é usado pela última vez
 * (leitura final).
 *
 * Esta estrutura é a unidade mínima de informação de liveness. Vários live
 * ranges da mesma variável podem ser fundidos numa @ref Web quando se
 * sobrepõem ou se tocam (ver @ref Parser::buildWebs).
 */

#pragma once
#include <set>
#include <string>

/**
 * @brief Representa um único intervalo de vida de uma variável.
 *
 * @details Contém três conjuntos de inteiros ordenados:
 * - `lines`, todos os pontos de programa em que a variável está viva.
 * - `defs` , subconjunto de `lines` onde a variável é definida (marcados
 *              com '+' no ficheiro de entrada).
 * - `uses` , subconjunto de `lines` onde a variável é usada pela última vez
 *              (marcados com '-' no ficheiro de entrada).
 *
 * Usar `std::set` garante que os pontos ficam sempre ordenados, o que permite
 * o algoritmo de interseção em tempo linear (ver @ref intersects).
 */
struct LiveRange {
  std::set<int>
      lines; ///< Conjunto ordenado de todos os pontos de programa do intervalo.
  std::set<int> defs; ///< Pontos de programa onde a variável é definida (LHS de
                      ///< atribuição).
  std::set<int>
      uses; ///< Pontos de programa onde o valor é usado pela última vez.

  /**
   * @brief Verifica se este live range partilha pelo menos um ponto de
   *        programa com outro live range.
   *
   * @details Executa um percurso paralelo ("merge scan") sobre os dois
   * conjuntos ordenados `lines`. Avança o iterador do conjunto com o
   * elemento menor, parando imediatamente ao encontrar um elemento igual
   * nos dois. Desta forma não é necessário construir a interseção completa.
   *
   * Este método é usado em @ref Web::shouldMerge para decidir se dois live
   * ranges devem ser fundidos numa mesma web.
   *
   * @param other O live range com o qual comparar.
   * @return `true` se existir pelo menos um ponto de programa em comum;
   *         `false` caso contrário.
   *
   * @par Complexity
   * O(min(|lines|, |other.lines|), percurso com dois iteradores sobre
   * conjuntos ordenados, sem cópias auxiliares.
   */
  bool intersects(const LiveRange &other) const {
    auto it1 = lines.begin();
    auto it2 = other.lines.begin();
    while (it1 != lines.end() && it2 != other.lines.end()) {
      if (*it1 == *it2)
        return true;
      else if (*it1 < *it2)
        ++it1;
      else
        ++it2;
    }
    return false;
  }
};
