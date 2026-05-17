#pragma once
#include "../datastructures/AllocationData.h"
#include <string>

class Output {
public:
  static void writeOutput(const AllocationData &data);
  static bool writeToFile(const AllocationData &data, const std::string &path);
};