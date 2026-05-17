/**
 * @file RegisterAllocator.h
 * @brief Declaração da classe @ref RegisterAllocator, que implementa os
 *        algoritmos de alocação de registos por coloração de grafos.
 *
 * @details O RegisterAllocator recebe um @ref AllocationData já preenchido
 * pelo @ref Parser e executa o seguinte pipeline:
 *
 * 1. **Construção do grafo de interferências** (@ref buildInterferenceGraph)
 *    cria um nó por web e uma aresta entre cada par de webs que interferem.
 * 2. **Simplificação do grafo** (@ref simplifyGraph)
 *    remove iterativamente nós com grau < N para uma pilha, deixando apenas
 *    os nós "difíceis" (grau ≥ N) no grafo de trabalho.
 * 3. **Coloração** (dentro de @ref runBasicAllocation)
 *    repõe os nós da pilha um a um, atribuindo a cada um a primeira cor não
 *    usada pelos seus vizinhos já coloridos.
 *
 * O grafo original (`originalGraph`) nunca é modificado; as operações de
 * simplificação são feitas sobre uma cópia (`workGraph`), o que permite
 * reiniciar o algoritmo sem reconstruir o grafo.
 */

#pragma once
#include "../datastructures/AllocationData.h"
#include "../datastructures/Graph.h"
#include <stack>
#include <unordered_map>

/**
 * @brief Implementa a alocação de registos por coloração do grafo de
 *        interferências.
 *
 * @details A classe encapsula o grafo de interferências e os algoritmos que
 * operam sobre ele. O ponto de entrada para o utilizador é @ref execute,
 * que delega para o algoritmo adequado com base em `data.config.algorithm`.
 *
 * Os grafos são instâncias de `Graph<int>`, onde o `int` é o ID da web.
 * Esta escolha permite aceder rapidamente à web correspondente em
 * `data.webs[id]` sem manter mapeamentos adicionais.
 */
class RegisterAllocator {
private:
  AllocationData
      &data; ///< Referência para os dados partilhados (webs, config).
  Graph<int> originalGraph; ///< Grafo de interferências original; nunca
                            ///< modificado após construção.
  Graph<int> workGraph; ///< Cópia de trabalho usada durante a simplificação;
                        ///< restaurada em cada execução.
  std::stack<int> simplifyStack; ///< Pilha de IDs de webs removidas durante a
                                 ///< simplificação, por ordem de remoção.

  /**
   * @brief Constrói o grafo de interferências a partir das webs em `data`.
   *
   * @details Cria um vértice por web e percorre todos os pares (i, j) com
   * i < j. Para cada par, chama @ref Web::interferesWidth; se o resultado
   * for `true`, adiciona uma aresta bidirecional entre os vértices i e j.
   *
   * O resultado é armazenado em `originalGraph` e copiado para `workGraph`.
   *
   * @par Complexity
   * O(W² · min(P_i, P_j)) onde W = número de webs e P_i = número de pontos
   * da web i. O fator min(P_i, P_j) vem do merge scan em @ref
   * Web::interferesWidth. Para W pequeno (típico em compiladores) este custo é
   * aceitável.
   */
  void buildInterferenceGraph();

  /**
   * @brief Fase de simplificação do algoritmo de coloração greedy.
   *
   * @details Remove iterativamente de `workGraph` todos os nós com grau
   * estritamente menor que N, empilhando os seus IDs em `simplifyStack`.
   * Repete até não existir nenhum nó com grau < N ou até o grafo ficar vazio.
   *
   * Se, após a remoção de todos os nós "fáceis", ainda restarem nós no
   * `workGraph`, esses nós têm todos grau ≥ N e o grafo não é N-colorível
   * sem spilling. O algoritmo básico retorna falso neste caso; algoritmos
   * mais avançados podem selecionar nós para spilling/splitting aqui.
   *
   * A pilha é limpa no início de cada chamada, permitindo reutilizar o método
   * em múltiplas tentativas com diferentes valores de N.
   *
   * @param N Número de cores (registos) alvo.
   *
   * @par Complexity
   * O(W² · E/W) = O(W · E) no pior caso, onde W = número de nós e E = número
   * de arestas, pois cada iteração percorre todos os nós restantes. Na
   * prática, para grafos esparsos, converge muito mais rapidamente.
   */
  void simplifyGraph(int N);

  /**
   * @brief Executa o algoritmo básico de coloração greedy (T2.1).
   *
   * @details Implementa o algoritmo descrito no enunciado:
   *
   * **Fase 1 Simplificação:** chama @ref simplifyGraph(N). Se o
   * `workGraph` não ficar vazio, o grafo não é N-colorível e o método
   * retorna `false` imediatamente (sem spilling nem splitting).
   *
   * **Fase 2 Coloração:** desempilha os nós um a um. Para cada nó,
   * consulta os vizinhos *no grafo original* (para ter em conta todas as
   * arestas, incluindo as dos nós ainda não desempilhados) e determina a
   * primeira cor não usada por nenhum vizinho já colorido. Como o nó foi
   * removido por ter grau < N, existe sempre pelo menos uma cor livre.
   *
   * Após coloração bem-sucedida, atualiza `web.assignment` para "r{cor}".
   *
   * @return `true` se a coloração com N cores foi bem-sucedida;
   *         `false` se o grafo não é N-colorível.
   *
   * @par Complexity
   * O(W · N + W · D) onde W = número de webs, N = número de registos e
   * D = grau máximo do grafo. A fase de simplificação domina; a coloração
   * é O(W · D) pois para cada nó percorre os seus vizinhos.
   */
  bool runBasicAllocation();

  /**
  * @brief Executa o algoritmo de coloração com web spilling (T2.2).
  *
  * @details Extensão do algoritmo basic para lidar com grafos que não são N-coloráveis através de uma estratégia de
  * spilling iterativo. O método tenta simplificar o grafo de trabalho; caso este não fique vazio (o que indicaria a
  * impossibilidade de coloração com N resgistos), seleciona a web de maior grau no subgrafo atual, marca-a para
  * ser guardada na memória ("M") e remove o seu vértice do grafo original. Este processo repete-se até um máximo de
  * K vezes ou até o grafo se tornar totalmente N-colorable. No final, invoca o algoritmo básico para colorir as webs
  * restantes.
  *
  * @param K Número máximo de tentativas de spilling (remoções de webs para a memória) permitidas.
  * @return `true` se a coloração foi bem-sucedida para as webs restantes após as remoções;
  *         `false` caso contrário.
  *
  * @par Complexity
  * O(K · W · E) no pior caso, onde K é o parâmetro de spilling, W é o número de webs (vértices)
  * e E é o número de arestas (interferências). Em cada uma das K iterações, o algoritmo invoca @ref simplifyGraph
  * (cujo custo é O(W · E)), percorre os vértices para encontrar o de maior grau (O(W)) e remove-o do grafo original
  * (O(W + E)).
  */
  bool runSpillingAllocation(int K);


  /**
   * @brief Executa o algoritmo de coloração com divisão de webs (T2.3).
   *
   * @details Tenta colorir o grafo e, caso falhe, divide iterativamente a web
   * que causa mais contenção no grafo, até um máximo de K vezes.
   *
   * **Fluxo do Algoritmo:**
   * 1. Executa @ref simplifyGraph. Se falhar, procura no `workGraph` residual
   * pela web com o maior grau.
   * 2. Se houver empate, escolhe a web que possui o maior intervalo morto
   * (gap sem definições ou usos) utilizando `longest_dead_interval`.
   * 3. Divide a web original no ponto do gap. Os blocos de memória (`lines`,
   * `defs`, `uses`) à direita do corte são movidos para uma nova Web
   * (utilizando `std::set::lower_bound` para eficiência O(log N)).
   * 4. Adiciona uma instrução de Spill (`-`) no fim da primeira metade e
   * de Reload (`+`) no início da segunda.
   * 5. Reconstrói o grafo de interferências global e reinicia a coloração.
   *
   * O ciclo é interrompido precocemente se a coloração for bem-sucedida ou
   * se as webs irredutíveis não contiverem intervalos mortos para dividir.
   *
   * @param K Número máximo de tentativas permitidas.
   *
   * @return `true` se a coloração foi bem-sucedida (com ou sem divisões);
   * `false` se o grafo não for N-colorível após K splits.
   *
   * @par Complexity
   * O(K · (W² · P + W · E)). No pior caso, o algoritmo reconstrói o grafo de
   * interferências (O(W² · P)) e tenta simplificar o grafo (O(W · E)) em
   * cada uma das K iterações.
   */

  bool runSplittingAllocation(int K);

  /**
   * @brief Pipeline Híbrido Recomendado (Backtracking + Heurística Split/Spill)
   */
  bool runHybridAllocation(int N);

  /**
   * @brief Backtracking (Força Bruta Otimizada) para grafos/resíduos <= 20 nós
   */
  bool solveBacktracking(const std::vector<int>& nodes, int idx, int N, std::unordered_map<int, int>& colors);

  /**
   * @brief Função auxiliar para unificar a coloração após simplificação/backtracking
   */
  bool assignColorsWithPrecolored(int N, const std::set<int>& spilledWebs, std::unordered_map<int, int> colorMap);

public:
  /**
   * @brief Constrói o alocador e inicializa o grafo de interferências.
   *
   * @details Chama @ref buildInterferenceGraph imediatamente, pelo que
   * `data` deve já ter as webs preenchidas pelo @ref Parser antes desta
   * chamada.
   *
   * @param parsedData Dados de entrada já parseados; mantidos por referência
   *                   durante toda a vida do objeto.
   *
   * @par Complexity
   * O(W² · P) custo de @ref buildInterferenceGraph.
   */
  explicit RegisterAllocator(AllocationData &parsedData);

  /**
   * @brief Executa o algoritmo de alocação indicado em `data.config.algorithm`.
   *
   * @details Seleciona o algoritmo com base no campo `algorithm` da
   * configuração:
   * - **"basic"** chama @ref runBasicAllocation. Se falhar, marca todas
   *   as webs com "M" e emite aviso para `stderr`.
   *
   * Outros algoritmos ("spilling", "splitting", "free") estão previstos mas
   * ainda não implementados nesta versão.
   *
   * Os resultados são escritos em `data.webs[i].assignment` para cada web i.
   *
   * @par Complexity
   * Depende do algoritmo selecionado. Para "basic": O(W² · P + W · D).
   */
  void execute();
};
