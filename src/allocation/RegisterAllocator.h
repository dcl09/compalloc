/**
 * @file RegisterAllocator.h
 * @brief Declaração da classe @ref RegisterAllocator, que implementa os
 *        algoritmos de alocação de registos por coloração de grafos.
 *
 * @details O RegisterAllocator recebe um @ref AllocationData já preenchido
 * pelo @ref Parser e executa o seguinte pipeline:
 *
 * ### Pipeline geral
 * 1. **Construção do grafo** (@ref buildInterferenceGraph): cria um nó por
 *    web e uma aresta entre cada par de webs que interferem.
 * 2. **Simplificação** (@ref simplifyGraph): remove logicamente (soft delete)
 *    nós com grau dinâmico < N para uma pilha (`simplifyStack`), deixando
 *    apenas os nós "difíceis" (grau ≥ N) no grafo.
 * 3. **Coloração** (@ref assignColors): repõe os nós da pilha um a um,
 *    atribuindo a cada um a primeira cor não usada pelos seus vizinhos.
 *
 * ### Soft delete
 * Em vez de remover fisicamente os vértices do grafo (o que invalidaria
 * ponteiros e seria custoso), usa-se a flag `active` de @ref Vertex. O grau
 * dinâmico de um nó é calculado contando apenas os vizinhos ativos
 * (@ref getActiveDegree). Esta técnica mantém a integridade da memória do
 * grafo original e permite reativá-lo em múltiplas tentativas de coloração.
 *
 * ### Algoritmos disponíveis
 * | Algoritmo | Método                    | Descrição |
 * |-----------|---------------------------|----------------------------------------|
 * | basic     | @ref runBasicAllocation   | Coloração greedy pura, sem
 * spilling.   | | spilling  | @ref runSpillingAllocation| Derrama webs para
 * memória se necessário.| | splitting | @ref runSplittingAllocation| Divide
 * webs no gap mais longo.        | | free      | @ref runHybridAllocation  |
 * Híbrido: split+spill+backtracking.     |
 */

#pragma once
#include "../datastructures/AllocationData.h"
#include "../datastructures/Graph.h"
#include <set>
#include <stack>
#include <unordered_map>

/**
 * @brief Implementa a alocação de registos por coloração do grafo de
 *        interferências.
 *
 * @details O ponto de entrada para o utilizador é @ref execute, que delega
 * para o algoritmo indicado em `data.config.algorithm`.
 *
 * O grafo é uma instância de `Graph<int>`, onde o `int` é o ID da web.
 * Isto permite aceder diretamente à web correspondente em `data.webs[id]`
 * sem mapeamentos adicionais.
 *
 * Todos os métodos privados operam sobre `originalGraph` e `simplifyStack`,
 * que são membros de instância. O objeto é criado para cada execução do
 * alocador (@ref Menu::doRunAllocator / `main`), garantindo um estado limpo.
 */
class RegisterAllocator {
private:
  AllocationData &data; ///< Referência para os dados partilhados (webs,
                        ///< config). Escrito durante @ref assignColors (campo
                        ///< `Web::assignment`).

  Graph<int> originalGraph; ///< Grafo de interferências principal.
                            ///< Manipulado via estado lógico (soft delete)
                            ///< para evitar cópias. Reconstruído por
                            ///< @ref buildInterferenceGraph sempre que as
                            ///< webs mudam (ex: após splitting).

  std::stack<int> simplifyStack; ///< Pilha de IDs de webs removidas
                                 ///< logicamente durante @ref simplifyGraph,
                                 ///< por ordem de remoção (LIFO). Usada em
                                 ///< @ref assignColors para coloração inversa.

  // Métodos auxiliares internos

  /**
   * @brief Constrói (ou reconstrói) o grafo de interferências.
   *
   * @details Limpa os vértices existentes em `originalGraph`, cria um vértice
   * por web e percorre todos os pares (i, j) com i < j. Para cada par, chama
   * @ref Web::interferesWidth; se `true`, adiciona uma aresta bidirecional
   * entre os vértices i e j.
   *
   * É chamado no construtor e após cada operação de splitting que altera o
   * conjunto de webs.
   *
   * @par Complexity
   * O(W² · min(P_i, P_j)) onde W = número de webs e P_i = número de pontos
   * da web i. O fator vem do merge scan em @ref Web::interferesWidth.
   */
  void buildInterferenceGraph();

  /**
   * @brief Calcula o grau dinâmico de um vértice (conta apenas vizinhos
   * ativos).
   *
   * @details O grau dinâmico difere do grau real do grafo porque ignora os
   * vértices que foram removidos logicamente (via soft delete). Este valor é
   * o que importa para a condição de simplificação (grau < N).
   *
   * @param v Ponteiro para o vértice a avaliar.
   * @return Número de vizinhos com `active == true`.
   *
   * @par Complexity
   * O(|adj(v)|), percurso linear sobre as arestas de saída.
   */
  int getActiveDegree(Vertex<int> *v);

  /**
   * @brief Conta o número de nós atualmente ativos no grafo.
   *
   * @details Percorre todos os vértices de `originalGraph` e conta os que
   * têm `active == true`. Usado para verificar se o grafo ficou vazio após
   * a simplificação (condição de sucesso da coloração básica).
   *
   * @return Número de vértices ativos.
   *
   * @par Complexity
   * O(W) onde W = número total de vértices (webs).
   */
  int countActiveNodes();

  /**
   * @brief Repõe o estado de atividade de todos os nós.
   *
   * @details Marca como ativos (`active = true`) todos os vértices que **não**
   * estejam no conjunto `spilledWebs`. Os vértices de webs derramadas ficam
   * inativas (`active = false`) para que o grafo reflita o estado após o
   * spilling já decidido.
   *
   * Deve ser chamado antes de cada nova tentativa de simplificação/coloração
   * para garantir um estado limpo, preservando apenas as decisões de spilling
   * já tomadas.
   *
   * @param spilledWebs Conjunto de IDs de webs que devem permanecer inativas.
   *                    Vazio por omissão (todos os nós ficam ativos).
   *
   * @par Complexity
   * O(W · log K) onde W = número de vértices e K = |spilledWebs|.
   */
  void resetGraphState(const std::set<int> &spilledWebs = {});

  /**
   * @brief Fase de coloração: desempilha nós e atribui cores.
   *
   * @details Para cada nó na `simplifyStack` (do topo para a base):
   * 1. Reativa o nó (`setActive(true)`).
   * 2. Consulta as cores dos vizinhos ativos e já coloridos.
   * 3. Atribui a primeira cor livre (inteiro de 0 a N-1) ao nó.
   * 4. Se não existir cor livre, retorna `false` (coloração falhou).
   *
   * Após coloração bem-sucedida, atualiza `Web::assignment`:
   * - "r{cor}" para as webs coloridas.
   * - "M" para as webs em `spilledWebs`.
   * - Webs com cores pré-definidas em `precolored` são respeitadas (usadas
   *   pelo backtracking em @ref runHybridAllocation).
   *
   * @param N          Número de cores/registos disponíveis.
   * @param spilledWebs Conjunto de IDs de webs já enviadas para memória.
   * @param precolored  Mapa de ID, cor para nós pré-coloridos (backtracking).
   * @return `true` se todos os nós da pilha foram coloridos com sucesso;
   *         `false` se algum nó não tem cor disponível.
   *
   * @par Complexity
   * O(W · (N + D)) onde W = número de nós na pilha, N = número de registos
   * e D = grau máximo do grafo. A verificação de cores usadas percorre as
   * arestas de cada nó.
   */
  bool assignColors(int N, const std::set<int> &spilledWebs = {},
                    std::unordered_map<int, int> precolored = {});

  /**
   * @brief Procura o nó ativo com maior grau dinâmico (com desempate por gap).
   *
   * @details Percorre todos os vértices ativos e encontra o de maior grau
   * dinâmico. Em caso de empate, e se `useGapTiebreaker == true`, prefere
   * o nó com o maior intervalo morto interno (via @ref
   * Web::longest_dead_interval). Isto maximiza a probabilidade de o splitting
   * ser eficaz.
   *
   * Usado por @ref runSplittingAllocation e @ref runHybridAllocation para
   * escolher qual web dividir ou derramar.
   *
   * @param useGapTiebreaker Se `true`, usa o gap como critério de desempate.
   * @param maxGapOut        Saída: tamanho do maior gap no nó selecionado.
   * @param gapItOut         Saída: iterador para o ponto à esquerda do gap.
   * @return ID do nó selecionado, ou -1 se não houver nós ativos.
   *
   * @par Complexity
   * O(W · P) onde W = número de nós ativos e P = pontos por web (custo
   * do @ref Web::longest_dead_interval por nó).
   */
  int getHighestDegreeNode(bool useGapTiebreaker, int &maxGapOut,
                           std::set<int>::const_iterator &gapItOut);

  /**
   * @brief Divide a web com ID `webId` no ponto de maior gap.
   *
   * @details Cria uma nova @ref Web com os pontos de programa à direita do
   * corte (a partir de `pointR = *std::next(gapIt)`). Os pontos à esquerda
   * permanecem na web original. Na fronteira:
   * - Adiciona um uso (`uses`) ao último ponto da metade esquerda.
   * - Adiciona uma definição (`defs`) ao primeiro ponto da metade direita.
   *
   * Isto modela a inserção de instruções de spill/reload na fronteira: a
   * metade esquerda "guarda" o valor em memória e a metade direita
   * "restaura-o" antes de continuar.
   *
   * Após a divisão, reconstrói o grafo de interferências via
   * @ref buildInterferenceGraph, pois o conjunto de webs mudou.
   *
   * @param webId  Índice da web a dividir em `data.webs`.
   * @param gapIt  Iterador para o ponto à esquerda do corte (resultado de
   *               @ref Web::longest_dead_interval).
   * @return `true` se a divisão foi realizada; `false` se o iterador for
   *         inválido ou a web tiver menos de 2 pontos.
   *
   * @par Complexity
   * O(P + W²·P') onde P = pontos na web original e W²·P' = custo de
   * reconstrução do grafo (@ref buildInterferenceGraph).
   */
  bool performSplit(int webId, std::set<int>::const_iterator gapIt);

  /**
   * @brief Fase de simplificação do algoritmo de coloração greedy.
   *
   * @details Remove logicamente de `originalGraph` todos os nós ativos com
   * grau dinâmico estritamente menor que N, empilhando os seus IDs em
   * `simplifyStack`. Repete até não existir nenhum nó ativo com grau < N
   * ou até o grafo ficar sem nós ativos.
   *
   * Em cada iteração, remove **um** nó de cada vez (o primeiro que encontrar
   * com grau < N) e reinicia o percurso, porque a remoção de um nó pode
   * reduzir o grau dos seus vizinhos.
   *
   * Se, após a remoção de todos os nós "fáceis", ainda restarem nós ativos,
   * esses têm todos grau ≥ N e o grafo não é N-colorível sem
   * spilling/splitting.
   *
   * @param N          Número de cores/registos alvo.
   * @param clearStack Se `true` (padrão), limpa a pilha antes de começar.
   *                   Passar `false` é usado por @ref runSpillingAllocation
   *                   para continuar a simplificação após um spill.
   *
   * @par Complexity
   * O(W² · D) no pior caso, onde W = número de nós e D = grau máximo.
   * Para cada nó removido (até W remoções), percorre até W nós e D arestas.
   * Na prática, converge rapidamente para grafos de interferências típicos.
   */
  void simplifyGraph(int N, bool clearStack = true);

  // Algoritmos principais

  /**
   * @brief Algoritmo básico de coloração greedy (T2.1).
   *
   * @details Tenta colorir o grafo de interferências com N cores sem qualquer
   * spilling ou splitting. Implementa o algoritmo descrito no enunciado:
   *
   * **Fase 1, Simplificação:**
   * Restaura todos os nós para `active = true` e chama @ref simplifyGraph(N).
   * Se existirem nós ativos após a simplificação, o grafo não é N-colorível
   * e o método retorna `false`.
   *
   * **Fase 2, Coloração:**
   * Chama @ref assignColors(N) para desempilhar os nós e atribuir cores.
   *
   * @return `true` se a coloração com N cores foi bem-sucedida;
   *         `false` se o grafo não é N-colorível.
   *
   * @par Complexity
   * O(W²·D + W·(N+D)) onde W = número de webs, D = grau máximo, N = registos.
   * O termo W²·D domina (simplificação); a coloração é W·(N+D).
   */
  bool runBasicAllocation();

  /**
   * @brief Algoritmo de coloração com web spilling (T2.2).
   *
   * @details Estende o algoritmo básico para grafos que não são N-coloráveis,
   * derramando webs para memória de forma iterativa até um máximo de K vezes.
   *
   * **Fluxo:**
   * 1. Simplifica o grafo. Se ficar vazio, colore e retorna.
   * 2. Dos nós ativos residuais, seleciona o de **menor custo de spilling**:
   *    `custo = (|defs| + |uses|) / grau_dinâmico`
   *    (webs raramente usadas mas muito conectadas são melhores candidatas).
   * 3. Marca o nó como derramado (`spilledWebs`) e inativo.
   * 4. Continua a simplificação sem limpar a pilha (`clearStack = false`).
   * 5. Repete até K vezes ou até o grafo ficar vazio.
   *
   * Se após K spills o grafo ainda não for colorível, retorna `false`.
   *
   * @param K Número máximo de webs a derramar para memória.
   * @return `true` se a coloração foi bem-sucedida; `false` caso contrário.
   *
   * @par Complexity
   * O(K · (W²·D + W)) onde K = parâmetro de spilling, W = webs, D = grau
   * máximo. Em cada iteração: simplificação O(W²·D) + seleção da melhor
   * web O(W).
   */
  bool runSpillingAllocation(int K);

  /**
   * @brief Algoritmo de coloração com divisão de webs (T2.3).
   *
   * @details Tenta colorir o grafo e, se falhar, divide a web mais problemática
   * no seu maior gap interno, até um máximo de K divisões.
   *
   * **Fluxo:**
   * 1. Simplifica o grafo. Se ficar vazio, colore e retorna.
   * 2. Dos nós ativos, seleciona o de **maior grau dinâmico** (com desempate
   *    pelo maior gap via @ref getHighestDegreeNode).
   * 3. Divide a web selecionada no gap (@ref performSplit). Isto recria o
   *    grafo com uma web adicional e potencialmente menos arestas.
   * 4. Repete até K vezes.
   *
   * Se após K splits o grafo ainda não for colorível, retorna `false`.
   *
   * @param K Número máximo de divisões de webs permitidas.
   * @return `true` se a coloração foi bem-sucedida; `false` caso contrário.
   *
   * @par Complexity
   * O(K · (W²·P + W²·D)) onde P = pontos por web. Cada iteração reconstrói
   * o grafo O(W²·P) e simplifica-o O(W²·D).
   */
  bool runSplittingAllocation(int K);

  /**
   * @brief Algoritmo híbrido (T2.4, algoritmo livre).
   *
   * @details Combina três técnicas para maximizar a probabilidade de alocação:
   *
   * **Ciclo principal:**
   * 1. Reinicia o grafo (preservando spills já decididos) e simplifica.
   * 2. Se o grafo ficou vazio, colore e termina.
   * 3. Se os nós residuais forem ≤ 20, tenta **backtracking exato**
   *    (@ref solveBacktracking). Se bem-sucedido, colore com as cores
   *    encontradas e termina.
   * 4. Seleciona o nó com menor custo de spilling (mesma heurística de T2.2).
   * 5. Se a web tiver um gap > 1 e ainda não foi dividida, divide-a
   *    (@ref performSplit, heurística de T2.3).
   * 6. Caso contrário, derrama-a para memória (heurística de T2.2).
   * 7. Repete indefinidamente até conseguir colorir ou ficar sem candidatos.
   *
   * A combinação split-antes-de-spill minimiza o número de webs em memória,
   * enquanto o backtracking garante a solução ótima para subgrafos pequenos.
   *
   * @param N Número de registos disponíveis.
   * @return `true` se a coloração foi bem-sucedida; `false` se não houver
   *         candidatos para spilling (situação improvável com N > 0).
   *
   * @par Complexity
   * O(iterações · (W²·P + W²·D + N^min(20,W))) no pior caso. O backtracking
   * é O(N^W) mas só é invocado para W ≤ 20, tornando-o O(N^20) no máximo
   * (na prática muito mais rápido com pruning).
   */
  bool runHybridAllocation(int N);

  /**
   * @brief Backtracking exato para coloração de subgrafos pequenos.
   *
   * @details Tenta colorir os nós da lista `nodes` (a partir do índice `idx`)
   * com N cores, usando backtracking com pruning imediato: se uma cor `c`
   * já é usada por algum vizinho já colorido, não a tenta para o nó atual.
   *
   * Usado por @ref runHybridAllocation quando o número de nós residuais ativos
   * é ≤ 20, para garantir a solução ótima nessa parte do grafo.
   *
   * @param nodes  Lista de IDs de nós a colorir.
   * @param idx    Índice atual na lista (começa em 0).
   * @param N      Número de cores disponíveis.
   * @param colors Mapa de ID, cor (preenchido durante a recursão).
   * @return `true` se encontrou uma coloração válida; `false` caso contrário.
   *
   * @par Complexity
   * O(N^K) no pior caso, onde K = |nodes|. Com pruning, muito mais rápido
   * na prática. Só é chamado com K ≤ 20.
   */
  bool solveBacktracking(const std::vector<int> &nodes, int idx, int N,
                         std::unordered_map<int, int> &colors);

public:
  /**
   * @brief Constrói o alocador e inicializa o grafo de interferências.
   *
   * @details Chama @ref buildInterferenceGraph imediatamente após a construção,
   * para que o grafo esteja pronto antes de qualquer chamada a @ref execute.
   *
   * @param parsedData Dados de entrada já parseados pelo @ref Parser.
   *                   Mantidos por referência durante toda a vida do objeto.
   *
   * @par Complexity
   * O(W² · min(P_i, P_j)), custo de @ref buildInterferenceGraph.
   */
  explicit RegisterAllocator(AllocationData &parsedData);

  /**
   * @brief Executa o algoritmo de alocação indicado em `data.config.algorithm`.
   *
   * @details Seleciona o algoritmo com base no campo `algorithm` da
   * configuração e delega para o método correspondente. Se o algoritmo falhar
   * (retornar `false`), garante que todas as webs sem assignment ficam com "M".
   *
   * Após a execução, o campo `Web::assignment` de cada web em `data.webs`
   * fica atualizado com o registo atribuído ou "M".
   *
   * @par Complexity
   * Depende do algoritmo selecionado:
   * - basic:    O(W²·D + W·(N+D))
   * - spilling: O(K·(W²·D + W))
   * - splitting: O(K·(W²·P + W²·D))
   * - free:     O(iterações · (W²·P + W²·D))
   */
  void execute();
};