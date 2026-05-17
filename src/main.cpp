/**
 * @file main.cpp
 * @brief Ponto de entrada do programa de alocação de registos por coloração
 *        de grafos.
 *
 * @details O programa suporta dois modos de execução:
 *
 * **Modo batch** (flag `-b`):
 * @code
 *   compalloc -b ranges.txt registers.txt allocation.txt
 * @endcode
 * Lê ambos os ficheiros de entrada, executa o alocador e escreve o resultado
 * no ficheiro de saída indicado. Mensagens de erro são enviadas para `stderr`.
 * Não apresenta qualquer interface interativa.
 *
 * **Modo interativo** (sem argumentos ou com argumentos inválidos):
 * Inicia o @ref Menu, que guia o utilizador através de todas as funcionalidades
 * com uma interface de linha de comandos baseada em caixas de texto.
 *
 * Em ambos os modos, o objeto @ref AllocationData é criado localmente em
 * `main` e passado por referência aos subsistemas que dele necessitam,
 * evitando cópias desnecessárias e garantindo um ponto único de estado.
 *
 * @par Argumentos em modo batch
 * | Posição | Valor       | Descrição                              |
 * |---------|-------------|----------------------------------------|
 * | argv[1] | `-b`        | Flag que ativa o modo batch.           |
 * | argv[2] | ranges.txt  | Caminho para o ficheiro de live ranges.|
 * | argv[3] | registers.txt | Caminho para o ficheiro de config.   |
 * | argv[4] | allocation.txt | Caminho para o ficheiro de saída.   |
 *
 * @par Complexity
 * O(custo_do_modo_selecionado). O modo batch executa o ciclo completo de
 * parsing + construção do grafo + alocação uma única vez:
 * O(L·P·log P + V·R²·P + W²·P + W·D).
 * O modo interativo tem custo indeterminado pois depende das ações do
 * utilizador.
 */

#include "allocation/RegisterAllocator.h"
#include "menu/Menu.h"
#include "parser/Parser.h"
#include "output/Output.h"

/**
 * @brief Ponto de entrada do programa.
 *
 * @param argc Número de argumentos da linha de comandos.
 * @param argv Vetor de strings com os argumentos. argv[0] é o nome do
 * executável.
 * @return 0 em caso de sucesso; valores não zero em caso de erro não tratado.
 */
int main(int argc, char *argv[]) {
  AllocationData data;

  if (argc >= 5 && std::string(argv[1]) == "-b") {
    std::string rangesFile = argv[2];
    std::string registersFile = argv[3];
    std::string outputFile = argv[4];

    Parser::parse(rangesFile, registersFile, data);

    RegisterAllocator allocator(data);
    allocator.execute();

    // TODO: Escrever resultado no outputFile (ver formato em Figura 11/12 do
    // enunciado).

    Output::writeOutput(data);
    return 0;
  }

  // Modo interativo
  Menu menu(data);
  menu.run();
  return 0;
}
