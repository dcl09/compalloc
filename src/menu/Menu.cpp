// menu/Menu.cpp
#include "Menu.h"
#include "../allocation/RegisterAllocator.h"
#include "../output/Output.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>

Menu::Menu(AllocationData &data) : data(data) {}

//  Box drawing  (same aesthetic as project I)

void Menu::boxTop() const {
  std::cout << " ╔";
  for (int i = 0; i < W + 2; ++i)
    std::cout << "═";
  std::cout << "╗\n";
}
void Menu::boxBot() const {
  std::cout << " ╚";
  for (int i = 0; i < W + 2; ++i)
    std::cout << "═";
  std::cout << "╝\n";
}
void Menu::boxSep() const {
  std::cout << " ╠";
  for (int i = 0; i < W + 2; ++i)
    std::cout << "═";
  std::cout << "╣\n";
}
void Menu::boxDiv() const {
  std::cout << " ╠";
  for (int i = 0; i < W + 2; ++i)
    std::cout << "═";
  std::cout << "╣\n";
}
void Menu::boxRow(const std::string &t) const {
  int pad = W - static_cast<int>(t.size());
  if (pad < 0)
    pad = 0;
  std::cout << " ║ " << t << std::string(pad, ' ') << " ║\n";
}
void Menu::boxCenter(const std::string &t) const {
  int total = W - static_cast<int>(t.size());
  int l = total / 2, r = total - l;
  if (l < 0)
    l = 0;
  if (r < 0)
    r = 0;
  std::cout << " ║ " << std::string(l, ' ') << t << std::string(r, ' ')
            << " ║\n";
}
void Menu::boxBlank() const { boxRow(""); }

//  Helpers

std::string Menu::algDesc(const std::string &alg, int param) {
  if (alg == "basic")
    return "Basic greedy graph colouring";
  if (alg == "spilling")
    return "Graph colouring with web spilling (K=" + std::to_string(param) +
           ")";
  if (alg == "splitting")
    return "Graph colouring with web splitting (K=" + std::to_string(param) +
           ")";
  if (alg == "free")
    return "Custom allocation algorithm";
  return "Unknown";
}

int Menu::getChoice() {
  std::cout << "\n >> ";
  std::string line;
  if (!std::getline(std::cin, line))
    return 0;
  try {
    return std::stoi(line);
  } catch (...) {
    return -1;
  }
}

void Menu::pause() {
  std::cout << "\n Press Enter to continue...";
  std::string d;
  std::getline(std::cin, d);
}

//  Main menu display

void Menu::run() {
  int choice = -1;
  while (choice != 0) {
    // Clear screen
    std::cout << "\n\033[2J\033[H";

    boxTop();
    boxCenter("Register Allocation Tool");
    boxSep();

    if (data.isLoaded()) {
      std::string rf = "Ranges : " + data.rangesFilePath;
      std::string cf = "Config : " + data.configFilePath;
      if ((int)rf.size() > W)
        rf = rf.substr(0, W - 3) + "...";
      if ((int)cf.size() > W)
        cf = cf.substr(0, W - 3) + "...";
      boxRow(rf);
      boxRow(cf);

      std::ostringstream oss;
      oss << "Variables: " << data.rawRanges.size()
          << "  |  Webs: " << data.webs.size()
          << "  |  Registers: " << data.config.numRegisters;
      boxRow(oss.str());
    } else {
      boxRow("No files loaded");
    }

    boxDiv();
    boxBlank();
    boxRow("[1]  Load input files & Set output path");
    boxRow("[2]  View webs");
    boxRow("[3]  View interference graph");
    boxRow("[4]  View configuration");
    boxRow("[5]  Run register allocator (Auto-save)");
    boxRow("[6]  View allocation results"); 
    boxRow("[0]  Exit");
    boxBlank();
    boxBot();

    choice = getChoice();
    switch (choice) {
    case 1:
      doLoad();
      break;
    case 2:
      doShowWebs();
      break;
    case 3:
      doShowInterference();
      break;
    case 4:
      doShowConfig();
      break;
    case 5:
      doRunAllocator();
      break;
    case 6:         
      displayResults();
      break;
    case 0:
      break;
    default:
      std::cerr << "\n  [Error] Invalid option. Enter 0-6.\n";
      pause();
      break;
    }
  }
  std::cout << "\n  Goodbye!\n\n";
}

//  Handler: Load files

void Menu::doLoad() {
  auto strip = [](std::string s) {
    size_t a = s.find_first_not_of(" \t\"");
    size_t b = s.find_last_not_of(" \t\"");
    return (a == std::string::npos) ? std::string{} : s.substr(a, b - a + 1);
  };

  std::cout << "\n Enter path to live ranges file: ";
  std::string rangesPath;
  std::getline(std::cin, rangesPath);

  std::cout << " Enter path to config file: ";
  std::string configPath;
  std::getline(std::cin, configPath);

  rangesPath = strip(rangesPath);
  configPath = strip(configPath);

  if (rangesPath.empty() || configPath.empty()) {
    std::cerr << "\n  [Error] Both input file paths are required.\n";
    pause();
    return;
  }

  std::string outPath;
  while (true) {
    std::cout << " Enter path to save output file: ";
    std::getline(std::cin, outPath);
    outPath = strip(outPath);

    if (outPath.empty()) {
      std::cerr << "  [Error] Output path cannot be empty. Please try again.\n";
      continue;
    }

    // Verificar se o ficheiro tem permissões de escrita/pode ser criado
    std::ofstream testFile(outPath, std::ios::app);
    if (!testFile.is_open()) {
      std::cerr << "  [Error] Cannot write to '" << outPath << "'. Check permissions or path.\n";
      continue;
    }
    testFile.close();
    break;
  }

  try {
    Parser::parse(rangesPath, configPath, data);
    data.config.outputFile = outPath; // Guardar o caminho validado

    // se carregarmos novos ficheiros os resultados da alocação anterior já não são válidos
    allocationDone = false;

    std::cout << "\n  [OK] Files loaded successfully!\n"
              << "       Variables : " << data.rawRanges.size() << "\n"
              << "       Webs      : " << data.webs.size() << "\n"
              << "       Registers : " << data.config.numRegisters << "\n"
              << "       Algorithm : "
              << algDesc(data.config.algorithm, data.config.algorithmParam)
              << "\n"
              << "       Output to : " << data.config.outputFile << "\n";
  } catch (const std::exception &e) {
    std::cerr << "\n  [Error] " << e.what() << "\n";
  }
  pause();
}

//  Handler: Show webs

void Menu::doShowWebs() {
  if (!data.isLoaded()) {
    std::cerr << "\n  [Error] No files loaded. Use option [1] first.\n";
    pause();
    return;
  }

  std::cout << "\n   Webs (" << data.webs.size() << ") " << std::string(47, '-')
            << "\n\n";

  std::cout << "  " << std::left << std::setw(8) << "Web" << std::setw(12)
            << "Variable" << "Program points\n";
  std::cout << "  " << std::string(70, '-') << "\n";

  for (const Web &w : data.webs) {
    std::ostringstream pts;
    bool first = true;
    for (int l : w.lines) {
      if (!first)
        pts << ",";
      pts << l;

      bool hasDef = w.defs.count(l);
      bool hasUse = w.uses.count(l);

      if (hasDef && hasUse) {
        // Se tiver uma defininição e uso, então segundo o exemplo do ouput do
        // guião posso remover o +- Foi escolhido apenas não mostrar o +- em vez
        // de alterar o algoritmo de juntar LiveRanges, porque esses dados de
        // def e use podem ser importantes para o splitting
      } else {
        if (hasDef)
          pts << "+";
        if (hasUse)
          pts << "-";
      }

      first = false;
    }
    std::string ptsStr = pts.str();

    if ((int)ptsStr.size() > 50)
      ptsStr = ptsStr.substr(0, 47) + "...";

    std::cout << "  " << std::left << std::setw(8)
              << ("web" + std::to_string(w.id)) << std::setw(12) << w.varName
              << ptsStr << "\n";
  }
  std::cout << "\n  Total: " << data.webs.size() << " web(s)\n";
  pause();
}

//  Handler: Show interference graph

void Menu::doShowInterference() {
  if (!data.isLoaded()) {
    std::cerr << "\n  [Error] No files loaded. Use option [1] first.\n";
    pause();
    return;
  }

  std::cout << "\n   Interference Graph " << std::string(36, '-') << "\n\n";

  const auto &webs = data.webs;
  int edgeCount = 0;

  std::cout << "  Interfering pairs:\n\n";
  for (int i = 0; i < (int)webs.size(); ++i) {
    for (int j = i + 1; j < (int)webs.size(); ++j) {
      if (webs[i].interferesWidth(webs[j])) {
        std::cout << "    web" << webs[i].id << " (" << webs[i].varName << ")"
                  << "   "
                  << "web" << webs[j].id << " (" << webs[j].varName << ")\n";
        ++edgeCount;
      }
    }
  }

  if (edgeCount == 0)
    std::cout << "  (no interference — all webs can share registers freely)\n";

  std::cout << "\n  Nodes: " << webs.size() << "  |  Edges: " << edgeCount
            << "\n";
  pause();
}

//  Handler: Show configuration

void Menu::doShowConfig() {
  if (!data.isLoaded()) {
    std::cerr << "\n  [Error] No files loaded. Use option [1] first.\n";
    pause();
    return;
  }

  const Config &c = data.config;
  auto row = [](const std::string &k, const std::string &v) {
    std::cout << "  " << std::left << std::setw(20) << k << v << "\n";
  };

  std::cout << "\n   Configuration " << std::string(41, '-') << "\n\n";
  row("Registers:", std::to_string(c.numRegisters));
  row("Algorithm:", algDesc(c.algorithm, c.algorithmParam));

  if (!c.outputFile.empty())
    row("Output file:", c.outputFile);
  std::cout << "\n";

  std::cout << "   Raw live ranges per variable " << std::string(27, '-')
            << "\n\n";
  for (const auto &[var, ranges] : data.rawRanges) {
    std::cout << "  " << var << " (" << ranges.size() << " range(s))\n";
    for (const LiveRange &lr : ranges) {
      std::cout << "    ";
      bool first = true;
      for (int l : lr.lines) {
        if (!first)
          std::cout << ",";
        std::cout << l;

        if (lr.defs.count(l))
          std::cout << "+";
        if (lr.uses.count(l))
          std::cout << "-";

        first = false;
      }
      std::cout << "\n";
    }
  }
  pause();
}

// correr alocador

void Menu::doRunAllocator() {
  if (!data.isLoaded()) {
    std::cerr << "\n  [Error] No files loaded. Use option [1] first.\n";
    pause();
    return;
  }

  const Config &c = data.config;
  std::cout << "\n   Running Register Allocator " << std::string(29, '-')
            << "\n\n"
            << "  Algorithm : " << algDesc(c.algorithm, c.algorithmParam)
            << "\n"
            << "  Registers : " << c.numRegisters << "\n"
            << "  Webs      : " << data.webs.size() << "\n\n";

  RegisterAllocator allocator(data);
  allocator.execute();

  // marcar alocação como concluída
  allocationDone = true;

  // guardar automaticamente no output configurado
  if (Output::writeToFile(data, data.config.outputFile)) {
    std::cout << "  [OK] Results automatically saved to: " << data.config.outputFile << "\n";
  } else {
    std::cerr << "  [Error] Failed to save results to: " << data.config.outputFile << "\n";
  }

  // mostrar resultados imediatamente
  displayResults();
}

// mostrar resultados da alocação

void Menu::displayResults() {
  if (!data.isLoaded()) {
    std::cerr << "\n  [Error] No files loaded. Use option [1] first.\n";
    pause();
    return;
  }

  // a alaocação tem de ser executada pelo menos uma vez
  if (!allocationDone) {
    std::cerr << "\n  [Error] Allocator not yet run. Use option [5] first.\n";
    pause();
    return;
  }

  std::cout << "\n   Allocation Results " << std::string(37, '-') << "\n\n";

  std::cout << "  " << std::left << std::setw(8) << "Web" << std::setw(12)
            << "Variable" << std::setw(10) << "Register" << "\n";
  std::cout << "  " << std::string(56, '-') << "\n";

  // assignment de cada web
  int inReg = 0;
  int inMem = 0;
  std::set<std::string> usedRegs;

  for (const Web &w : data.webs) {
    std::string label = "web" + std::to_string(w.id);
    std::cout << "  " << std::left << std::setw(8) << label << std::setw(12)
              << w.varName << std::setw(10) << w.assignment << "\n";

    if (w.assignment == "M") {
      ++inMem;
    } else {
      ++inReg;
      usedRegs.insert(w.assignment);
    }
  }

  // bloco de resumo dos resultados
  std::cout << "\n  " << std::string(56, '-') << "\n";
  std::cout << "  Webs in registers : " << inReg << "\n";
  std::cout << "  Webs spilled (M)  : " << inMem << "\n";

  // lista de registos usados
  if (!usedRegs.empty()) {
    std::cout << "  Physical registers: ";
    bool first = true;
    for (const std::string &r : usedRegs) {
      if (!first)
        std::cout << ", ";
      std::cout << r;
      first = false;
    }
    std::cout << "\n";
  }

  if (inMem == 0) {
    std::cout << "\n  [OK] All webs allocated to registers.\n";
  } else if (inReg == 0) {
    std::cout << "\n  [FAIL] No webs could be allocated. All spilled to memory.\n";
  } else {
    std::cout << "\n  [PARTIAL] " << inMem
              << " web(s) could not be allocated to registers.\n";
  }

  pause();
}