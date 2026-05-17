#include "Output.h"
#include <fstream>
#include <iostream>
#include <ostream>
#include <vector>

void Output::writeOutput(AllocationData &data) {
  std::ofstream fout(data.config.outputFile);
  if (!fout.is_open())
    return;

  fout << "webs: " << data.webs.size() << "\n";
  for (const auto &w : data.webs) {
    fout << "web" << w.id << ": ";
    bool first = true;
    for (int l : w.lines) {
      if (!first)
        fout << ",";
      fout << l;
      if (w.defs.count(l))
        fout << "+";
      if (w.uses.count(l))
        fout << "-";
      first = false;
    }
    fout << "\n";
  }

  int usedRegs = 0;
  bool anyRegUsed = false;
  for (const auto &w : data.webs) {
    if (w.assignment != "M")
      anyRegUsed = true;
  }

  // TODO: check registers used calculation
  fout << "registers: " << (anyRegUsed ? data.config.numRegisters : 0) << "\n";
  for (const auto &w : data.webs) {
    fout << w.assignment << ": web" << w.id << "\n";
  }

  fout.close();
}
