// main.cpp: starts Keep in Touch with the contacts in data/contacts.csv. The program itself is run() in
// menu.cpp, which reads from the stream in and writes to the stream out: here the keyboard and the screen.
// The check program passes its own, with files of its own. You do not need to change this file.
#include <exception>
#include <iostream>

#include "contacts.hpp"

int main() {
    try {
        return run(std::cin, std::cout, "data/contacts.csv");
    } catch (const std::exception& e) {
        std::cerr << "Keep in Touch stopped: " << e.what() << '\n';
        return 1;
    }
}
