#include "allocation/RegisterAllocator.h"
#include "menu/Menu.h"
#include "parser/Parser.h"

int main(int argc, char *argv[]) {
  AllocationData data;

  if (argc >= 5 && std::string(argv[1]) == "-b") {
    std::string rangesFile = argv[2];
    std::string registersFile = argv[3];
    std::string outputFile = argv[4];

    Parser::parse(rangesFile, registersFile, data);

    RegisterAllocator allocator(data);
    allocator.execute();

    // TODO: Add output
    return 0;
  }

  // Command Line Menu Mode
  Menu menu(data);
  menu.run();
  return 0;
}