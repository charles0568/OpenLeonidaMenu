#include "check.hpp"

#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace {

int failures;

/* Made on first use, as the tests of other files are added before main starts. */
std::vector<void (*)()> &tests() {
    static std::vector<void (*)()> all;
    return all;
}

std::map<std::string, void (*)()> &commands() {
    static std::map<std::string, void (*)()> all;
    return all;
}

} // namespace

bool check::addCommand(const std::string &word, void (*run)()) {
    commands()[word] = run;
    return true;
}

bool check::add(void (*test)()) {
    tests().push_back(test);
    return true;
}

void check::fail(const char *file, int line, const std::string &message) {
    std::cout << file << ':' << line << ": " << message << '\n';
    failures++;
}

int main(int count, char **arguments) {
    if (count > 1) {
        const auto command = commands().find(arguments[1]);
        if (command == commands().end()) {
            std::cout << arguments[0] << ": " << arguments[1] << " is not known\n";
            return 1;
        }
        command->second();
        return 0;
    }
    for (void (*test)() : tests()) {
        test();
    }
    if (failures != 0) {
        std::cout << arguments[0] << ": " << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << arguments[0] << ": " << tests().size() << " tests passed\n";
    return 0;
}
