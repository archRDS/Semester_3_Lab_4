#include "input.h"

#include <iostream>
#include <sstream>

namespace {
std::string readLine(std::string_view prompt)
{
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) {
        throw InputClosed{};
    }
    return line;
}
}

int readInt(std::string_view prompt, int min, int max)
{
    while (true) {
        std::istringstream input(readLine(prompt));
        int value = 0;
        char extra = '\0';
        if (input >> value && !(input >> extra) && value >= min && value <= max) {
            return value;
        }
        std::cout << "Введите целое число от " << min << " до " << max << ".\n";
    }
}

std::string readText(std::string_view prompt)
{
    while (true) {
        const std::string line = readLine(prompt);
        const std::size_t first = line.find_first_not_of(" \t\r");
        if (first != std::string::npos) {
            const std::size_t last = line.find_last_not_of(" \t\r");
            return line.substr(first, last - first + 1);
        }
        std::cout << "Введите непустую строку.\n";
    }
}

std::vector<int> readInts(std::string_view prompt, std::size_t count, int max)
{
    while (true) {
        std::istringstream input(readLine(prompt));
        std::vector<int> values;
        int value = 0;
        while (values.size() < count && input >> value && value >= 0 && value <= max) {
            values.push_back(value);
        }
        char extra = '\0';
        if (values.size() == count && !(input >> extra)) {
            return values;
        }
        std::cout << "Введите " << count << " целых чисел от 0 до " << max
                  << " через пробел.\n";
    }
}
