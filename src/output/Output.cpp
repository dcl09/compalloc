#include "Output.h"
#include <fstream>
#include <iostream>
#include <map>
#include <vector>

void Output::writeOutput(const AllocationData &data) {
  if (!data.config.outputFile.empty()) {
    writeToFile(data, data.config.outputFile);
  } else {
    std::map<std::string, std::vector<Web>> grouped;
    for (const Web &web : data.webs) {
      grouped[web.varName].push_back(web);
    }

    for (const auto &pair : grouped) {
      std::cout << pair.first << ":\n";
      for (const Web &web : pair.second) {
        std::cout << "  [";
        for (auto it = web.lines.begin(); it != web.lines.end(); ++it) {
          std::cout << *it << (std::next(it) != web.lines.end() ? ", " : "");
        }
        std::cout << "] -> " << web.assignment << "\n";
      }
    }
  }
}

bool Output::writeToFile(const AllocationData &data, const std::string &path) {
  std::ofstream file(path);
  if (!file.is_open()) {
    return false;
  }

  std::map<std::string, std::vector<Web>> grouped;
  for (const Web &web : data.webs) {
    grouped[web.varName].push_back(web);
  }

  for (const auto &pair : grouped) {
    file << pair.first << ":\n";
    for (const Web &web : pair.second) {
      file << "  [";
      for (auto it = web.lines.begin(); it != web.lines.end(); ++it) {
        file << *it << (std::next(it) != web.lines.end() ? ", " : "");
      }
      file << "] -> " << web.assignment << "\n";
    }
  }

  file.close();
  return true;
}