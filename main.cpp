#include "./menu/Menu.h"
#include "./parser/Parser.h"

int main() {
    AllocationData allocationData;
    Menu menu(allocationData);
    menu.run();
}