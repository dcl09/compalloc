/**
 * @file Web.h
 * @brief Definição da classe Web, que representa uma "teia" de live ranges
 *        fundidos de uma mesma variável.
 *
 * @details Uma Web é a unidade central do algoritmo de alocação de registos.
 * Resulta da fusão de um ou mais @ref LiveRange da mesma variável cujos
 * conjuntos de pontos de programa se sobrepõem ou se tocam. Cada Web é
 * um nó no grafo de interferências (@ref
 * RegisterAllocator::buildInterferenceGraph) e, no final do algoritmo, é
 * mapeada a um registo físico (ex: "r0") ou à memória ("M").
 *
 * O conceito de Web garante que dois valores distintos da mesma variável
 * (gerados em definições separadas) só são fundidos se os seus intervalos de
 * vida se tocam, o que obrigaria ao uso do mesmo registo no mesmo instante.
 */

#pragma once
#include "LiveRange.h"
#include <set>
#include <string>
#include <vector>

/**
 * @brief Representa uma teia (web) de live ranges fundidos de uma variável.
 *
 * @details A classe agrega os pontos de programa, definições e usos de todos
 * os live ranges que lhe pertencem. Implementa a lógica de:
 * - Decidir se um novo live range deve ser absorvido (@ref shouldMerge).
 * - Absorver efetivamente esse live range (@ref mergeFrom).
 * - Determinar se interfere com outra Web (@ref interferesWidth).
 *
 * O campo `assignment` regista o resultado da alocação: "r0", "r1", …, ou
 * "M" (memória).
 */
class Web {
public:
  int id; ///< Identificador numérico único, igual ao índice em @ref
          ///< AllocationData::webs.
  std::string varName; ///< Nome da variável de origem (ex: "i", "sum").
  std::set<int>
      lines; ///< União de todos os pontos de programa dos live ranges fundidos.
  std::set<int>
      defs; ///< União de todos os pontos de definição dos live ranges fundidos.
  std::set<int> uses;     ///< União de todos os pontos de último uso dos live
                          ///< ranges fundidos.
  std::string assignment; ///< Registo atribuído ("r0"…"rN-1") ou "M" se enviado
                          ///< para memória.

  /**
   * @brief Constrói uma Web a partir de um único live range inicial.
   *
   * @details O live range fornecido serve de semente. Os campos `lines`,
   * `defs` e `uses` são copiados diretamente do live range. O campo
   * `assignment` é inicializado a "M" (memória) por omissão; será atualizado
   * pelo @ref RegisterAllocator após a coloração do grafo.
   *
   * @param id   Identificador numérico único desta web.
   * @param name Nome da variável de origem.
   * @param lr   Live range inicial que forma a semente desta web.
   *
   * @par Complexity
   * O(P log P) onde P é o número de pontos de programa em `lr`, devido à
   * inserção em `std::set`.
   */
  Web(int id, const std::string &name, const LiveRange &lr)
      : id(id), varName(name), lines(lr.lines), defs(lr.defs), uses(lr.uses),
        assignment("M") {}

  /**
   * @brief Absorve um live range adicional nesta web.
   *
   * @details Insere todos os pontos de programa, definições e usos do live
   * range fornecido nos conjuntos desta web. Após a fusão, a web passa a
   * cobrir a união dos intervalos anteriores com o novo.
   *
   * Este método deve ser chamado apenas depois de @ref shouldMerge confirmar
   * que o live range é compatível com esta web.
   *
   * @param lr Live range a absorver.
   *
   * @par Complexity
   * O(P log(|lines| + P)) onde P = |lr.lines|, devido às inserções em
   * `std::set`.
   */
  void mergeFrom(const LiveRange &lr) {
    lines.insert(lr.lines.begin(), lr.lines.end());
    defs.insert(lr.defs.begin(), lr.defs.end());
    uses.insert(lr.uses.begin(), lr.uses.end());
  }

  /**
   * @brief Determina se esta web interfere com outra web.
   *
   * @details Duas webs interferem se existir pelo menos um ponto de programa
   * em que ambas estão vivas em simultâneo, com a seguinte exceção:
   *
   * Se o único ponto partilhado for aquele em que uma web termina (uso) e
   * a outra começa (definição), **não existe interferência real**. Neste
   * caso o valor da primeira web já foi lido antes de o valor da segunda
   * ser escrito, pelo que podem partilhar o mesmo registo físico.
   *
   * O algoritmo percorre a interseção dos conjuntos `lines` e, para cada
   * ponto partilhado, verifica se se trata de uma transição pura
   * (fim de uma + início da outra). Se qualquer ponto partilhado não for
   * uma transição pura, as webs interferem.
   *
   * Este método é chamado por @ref RegisterAllocator::buildInterferenceGraph
   * para cada par de webs.
   *
   * @param other A web com a qual comparar.
   * @return `true` se as webs interferirem; `false` caso contrário.
   *
   * @par Complexity
   * O(min(|lines|, |other.lines|) + S) onde S é o número de pontos
   * partilhados, devido ao merge scan inicial e à verificação de cada
   * ponto partilhado em conjuntos ordenados com `count` em O(log N).
   */
  bool interferesWidth(const Web &other) const {
    std::vector<int> shared;
    auto it1 = lines.begin();
    auto it2 = other.lines.begin();
    while (it1 != lines.end() && it2 != other.lines.end()) {
      if (*it1 == *it2) {
        shared.push_back(*it1);
        ++it1;
        ++it2;
      } else if (*it1 < *it2) {
        ++it1;
      } else {
        ++it2;
      }
    }

    if (shared.empty())
      return false;

    for (int pt : shared) {
      bool aEnds = uses.count(pt);
      bool bStarts = other.defs.count(pt);
      bool bEnds = other.uses.count(pt);
      bool aStarts = defs.count(pt);

      // Transição pura: uma web termina exatamente onde a outra começa.
      // Neste caso não há interferência neste ponto.
      bool isTransition = (aEnds && bStarts) || (bEnds && aStarts);

      if (!isTransition) {
        return true;
      }
    }
    return false;
  }

  /**
   * @brief Verifica se um live range deve ser fundido nesta web.
   *
   * @details Um live range deve ser fundido nesta web se:
   * 1. Os seus conjuntos de pontos de programa se intersectam com os da web
   *    (verificado via @ref LiveRange::intersects), **ou**
   * 2. Existe um ponto em que esta web termina (uso) e o live range começa
   *    (definição) no mesmo ponto, caso típico de instruções como `i = i + 1`,
   *    onde o mesmo número de linha é simultaneamente fim de um range e
   *    início do seguinte.
   *
   * A condição 2 implementa a fusão obrigatória descrita no enunciado para
   * live ranges que "se tocam" mas não se sobrepõem.
   *
   * @param lr O live range candidato a fusão.
   * @return `true` se o live range deve ser absorvido por esta web;
   *         `false` caso contrário.
   *
   * @par Complexity
   * O(min(|lines|, |lr.lines|) + |uses| * log|lr.defs| + |defs| * log|lr.uses|)
   *, merge scan para interseção mais pesquisa em conjuntos para o caso
   * de toque.
   */
  bool shouldMerge(const LiveRange &lr) const {
    LiveRange self;
    self.lines = lines;
    if (self.intersects(lr))
      return true;

    // Verifica toque: fim desta web coincide com início do live range
    for (int u : uses)
      if (lr.defs.count(u))
        return true;
    // Verifica toque inverso: início desta web coincide com fim do live range
    for (int d : defs)
      if (lr.uses.count(d))
        return true;

    return false;
  }

  /**
   * @brief Encontra o maior intervalo sem atividade dentro da Web.
   *
   * @details Percorre o conjunto de pontos de programa (`lines`) da Web e
   * calcula a distância (gap) entre cada par de pontos consecutivos.
   * Este método é fundamental para **Web Splitting**, pois identifica
   * a zona onde a variável passa mais tempo sem ser lida
   * ou escrita, sendo o local ideal para dividir a Web e fazer *spill*
   * temporário.
   *
   * @param[out] maxInterval Referência onde será armazenado o tamanho do
   * maior intervalo encontrado (diferença matemática
   * entre os dois pontos). Será `0` se não houver
   * intervalos válidos.
   *
   * @return Um iterador constante (`std::set<int>::const_iterator`) a apontar
   * para o ponto de programa à *esquerda* do maior corte (o início
   * do intervalo morto). Se a Web tiver menos de 2 pontos de programa,
   * retorna `lines.end()`.
   *
   * @par Complexity
   * O(P), onde P é o número de pontos de programa na Web (`lines.size()`).
   * A função realiza apenas uma travessia linear sobre os elementos do
   * `std::set`.
   */

  std::set<int>::const_iterator longest_dead_interval(int &maxInterval) const {
    maxInterval = 0;

    if (lines.size() < 2) {
      return lines.end();
    }

    auto bestIt = lines.end();
    auto it = lines.begin();
    auto nextIt = std::next(it);

    while (nextIt != lines.end()) {
      int curInterval = *nextIt - *it;
      if (curInterval > maxInterval) {
        maxInterval = curInterval;
        bestIt = it;
      }
      ++it;
      ++nextIt;
    }
    return bestIt;
  }
};
