// menu/Menu.h
/**
 * @file Menu.h
 * @brief Declaração da classe @ref Menu, que implementa a interface interativa
 *        de linha de comandos do programa.
 *
 * @details O Menu é tudo o que engloba a interface de Command Line.
 * Apresenta uma caixa de texto desenhada com caracteres Unicode e expõe as
 * seguintes operações ao utilizador:
 *
 * - Carregar ficheiros de entrada (@ref doLoad).
 * - Visualizar as webs construídas (@ref doShowWebs).
 * - Visualizar o grafo de interferências (@ref doShowInterference).
 * - Visualizar a configuração atual (@ref doShowConfig).
 * - Executar o alocador de registos (@ref doRunAllocator).
 * - Visualizar os resultados da última alocação (@ref displayResults).
 *
 * O Menu mantém uma referência para @ref AllocationData, que é partilhada
 * com o @ref RegisterAllocator e o @ref Parser. Todas as operações de escrita
 * em `data` passam pelo @ref Parser; o Menu apenas lê `data` para apresentação.
 */

#pragma once
#include "../datastructures/AllocationData.h"
#include "../parser/Parser.h"
#include <string>

/**
 * @brief Interface interativa de linha de comandos para o programa de alocação
 *        de registos.
 *
 * @details Implementa um ciclo de menu com desenho em caixa usando caracteres
 * de linha Unicode. A largura interna da caixa é fixa em @ref W
 * caracteres, o que simplifica o alinhamento do texto.
 *
 * Todos os handlers de opções seguem o mesmo padrão:
 * 1. Verificam se `data.isLoaded()` (exceto doLoad).
 * 2. Executam a operação.
 * 3. Chamam @ref pause para aguardar confirmação antes de redesenhar o menu.
 */
class Menu {
public:
  /**
   * @brief Constrói o Menu com referência para os dados partilhados.
   *
   * @param data Referência para a estrutura de dados central. Deve existir
   *             durante toda a vida do Menu.
   */
  explicit Menu(AllocationData &data);

  /**
   * @brief Inicia o ciclo interativo do menu.
   *
   * @details Limpa o ecrã, desenha a caixa com as opções disponíveis e
   * aguarda a escolha do utilizador. Repete até o utilizador escolher a
   * opção 0 (Sair). Cada opção inválida emite uma mensagem de erro e
   * aguarda confirmação sem redesenhar imediatamente.
   *
   * @par Complexity
   * O(iterações × custo_da_opção_escolhida). O ciclo em si é O(1) por
   * iteração; o custo total depende das operações executadas.
   */
  void run();

private:
  static constexpr int W =
      56; ///< Largura interna da caixa em caracteres (excluindo bordas).

  AllocationData &data; ///< Referência para os dados partilhados entre todos os
                        ///< subsistemas.

  bool allocationDone = false; ///< True depois de @ref doRunAllocator completar pelo
                               ///< menos uma chamada execute() com sucesso.
                               ///< Guarda @ref displayResults de mostrar
                               ///< valores de atribuição não inicializados.

  // Funções de desenho da caixa

  void boxTop() const; ///< Desenha a linha superior da caixa (╔═…═╗).
  void boxBot() const; ///< Desenha a linha inferior da caixa (╚═…═╝).
  void boxSep() const; ///< Desenha um separador intermédio (╠═…═╣).
  void boxDiv() const; ///< Desenha um divisor (idêntico a boxSep, reservado
                       ///< para uso semântico distinto).
  /**
   * @brief Desenha uma linha de conteúdo alinhada à esquerda.
   * @param t Texto a apresentar; truncado com '…' se exceder @ref W.
   */
  void boxRow(const std::string &t) const;
  /**
   * @brief Desenha uma linha de conteúdo centrada na caixa.
   * @param t Texto a centrar.
   */
  void boxCenter(const std::string &t) const;
  void boxBlank() const; ///< Desenha uma linha vazia dentro da caixa.

  // Funções auxiliares

  /**
   * @brief Gera uma descrição legível do algoritmo e parâmetro selecionados.
   *
   * @param alg   Nome do algoritmo ("basic", "spilling", "splitting", "free").
   * @param param Parâmetro K (ignorado para "basic" e "free").
   * @return String descritiva para apresentação ao utilizador.
   *
   * @par Complexity
   * O(1).
   */
  static std::string algDesc(const std::string &alg, int param);

  /**
   * @brief Lê uma opção numérica da entrada padrão.
   *
   * @details Lê uma linha completa e tenta convertê-la para inteiro.
   * Retorna -1 se a conversão falhar e 0 se a entrada terminar (EOF).
   *
   * @return Número inteiro introduzido pelo utilizador, ou -1/0 em caso de
   * erro.
   *
   * @par Complexity
   * O(|linha|).
   */
  int getChoice();

  /**
   * @brief Aguarda que o utilizador pressione Enter antes de continuar.
   *
   * @details Apresenta a mensagem "Press Enter to continue..." e lê uma
   * linha da entrada padrão. Usado no final de cada handler para dar tempo
   * ao utilizador de ler a saída antes de o menu ser redesenhado.
   *
   * @par Complexity
   * O(1).
   */
  void pause();

  // Handlers de opções do menu

  /**
   * @brief [Opção 1] Lê e processa os ficheiros de entrada e prepara ficheiro de saída.
   *
   * @details Solicita ao utilizador os caminhos para o ficheiro de live ranges,
   * configuração, e o caminho para onde guardar automaticamente a alocação.
   * Chama @ref Parser::parse e apresenta um resumo do resultado. Em caso
   * de erro, apresenta a mensagem de exceção sem terminar o programa.
   *
   * Também reinicia @ref allocationDone para false, pois carregar novos ficheiros
   * invalida os resultados da alocação anterior.
   *
   * @par Complexity
   * O(L·P·log P + V·R²·P), dominado por @ref Parser::parse.
   */
  void doLoad();

  /**
   * @brief [Opção 2] Apresenta a lista de webs construídas.
   *
   * @details Para cada web, mostra o ID, o nome da variável de origem e
   * a sequência ordenada de pontos de programa com os sufixos '+' (definição)
   * e '-' (último uso). Pontos que são simultaneamente definição e uso não
   * recebem sufixo (caso de instruções como `i = i + 1`).
   *
   * Requer que os dados estejam carregados (@ref AllocationData::isLoaded).
   *
   * @par Complexity
   * O(W · P), onde W = número de webs e P = pontos por web.
   */
  void doShowWebs();

  /**
   * @brief [Opção 3] Apresenta os pares de webs que interferem.
   *
   * @details Percorre todos os pares (i, j) com i < j e chama
   * @ref Web::interferesWidth. Para cada par que interfere, imprime os IDs
   * e nomes das webs envolvidas. No final apresenta o total de nós e arestas.
   *
   * Requer que os dados estejam carregados.
   *
   * @par Complexity
   * O(W² · P), mesmo custo da construção do grafo em
   * @ref RegisterAllocator::buildInterferenceGraph.
   */
  void doShowInterference();

  /**
   * @brief [Opção 4] Apresenta a configuração atual e os live ranges brutos.
   *
   * @details Mostra o número de registos, o algoritmo selecionado e o
   * ficheiro de saída (se configurado). De seguida lista os live ranges
   * brutos por variável, tal como foram lidos do ficheiro, com os sufixos
   * '+'/'-' originais.
   *
   * Requer que os dados estejam carregados.
   *
   * @par Complexity
   * O(V · R · P), onde V = variáveis, R = ranges por variável, P = pontos por
   * range.
   */
  void doShowConfig();

  /**
   * @brief [Opção 5] Executa o alocador de registos, guarda e apresenta o resultado.
   *
   * @details Constrói um @ref RegisterAllocator com os dados atuais e chama
   * @ref RegisterAllocator::execute. Define @ref allocationDone como true,
   * chama o @ref Output::writeToFile automaticamente, e
   * imediatamente chama @ref displayResults para o user ver o output.
   *
   * Requer que os dados estejam carregados.
   *
   * @par Complexity
   * O(W² · P + W · D), custo de @ref RegisterAllocator::execute para o
   * algoritmo básico.
   */
  void doRunAllocator();

  /**
   * @brief [Opção 6] Apresenta os resultados da última alocação de registos.
   *
   * @details Mostra uma tabela com cada web, o nome da variável de origem e
   * o registo físico atribuído (ex: "r0") ou "M" se enviada para memória.
   * No final apresenta um resumo: quantas webs ficaram em registo, quantas
   * em memória, e que registos físicos foram efetivamente utilizados.
   *
   * Requer que os dados estejam carregados (@ref AllocationData::isLoaded)
   * e que o alocador tenha sido executado pelo menos uma vez
   * (@ref allocationDone). Caso contrário emite mensagem de erro.
   *
   * @par Complexity
   * O(W · N), onde W = número de webs e N = número de registos (para
   * construção do conjunto de registos usados).
   */
  void displayResults();
};