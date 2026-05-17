#include "Output.h"
#include <fstream>
#include <iostream>
#include <set>
#include <string>

// Função auxiliar para formatar os pontos de programa de uma web
static std::string formatWebPoints(const Web &web) {
  std::string res;
  bool first = true;
  for (int l : web.lines) {
    if (!first)
      res += ",";
    
    res += std::to_string(l);
    
    bool hasDef = web.defs.count(l);
    bool hasUse = web.uses.count(l);

    if (hasDef && hasUse) {
      // Omite +- quando é ambos, mantendo coerência com o Menu
    } else {
      if (hasDef)
        res += "+";
      if (hasUse)
        res += "-";
    }
    first = false;
  }
  return res;
}

void Output::writeOutput(const AllocationData &data) {
  if (!data.config.outputFile.empty()) {
    writeToFile(data, data.config.outputFile);
  } else {
    // Escrever para consola no formato do guião
    std::cout << "webs: " << data.webs.size() << "\n";
    for (const Web &web : data.webs) {
      std::cout << "web" << web.id << ": " << formatWebPoints(web) << "\n";
    }

    std::set<std::string> usedRegs;
    for (const Web &web : data.webs) {
      if (web.assignment != "M" && !web.assignment.empty()) {
        usedRegs.insert(web.assignment);
      }
    }

    if (usedRegs.empty()) {
      std::cerr << "Warning: Assignment to the provided number of registers was not possible.\n";
    }

    std::cout << "registers: " << usedRegs.size() << "\n";
    for (const Web &web : data.webs) {
      std::cout << web.assignment << ": web" << web.id << "\n";
    }
  }
}

bool Output::writeToFile(const AllocationData &data, const std::string &path) {
  std::ofstream file(path);
  if (!file.is_open()) {
    return false;
  }

  file << "webs: " << data.webs.size() << "\n";
  for (const Web &web : data.webs) {
    file << "web" << web.id << ": " << formatWebPoints(web) << "\n";
  }

  std::set<std::string> usedRegs;
  for (const Web &web : data.webs) {
    if (web.assignment != "M" && !web.assignment.empty()) {
      usedRegs.insert(web.assignment);
    }
  }

  if (usedRegs.empty()) {
    std::cerr << "Warning: Assignment to the provided number of registers was not possible.\n";
  }

  file << "registers: " << usedRegs.size() << "\n";
  for (const Web &web : data.webs) {
    file << web.assignment << ": web" << web.id << "\n";
  }

  file.close();
  return true;
}