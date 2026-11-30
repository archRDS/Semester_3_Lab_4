#ifndef INPUT_H
#define INPUT_H

#include <cstddef>
#include <exception>
#include <string>
#include <string_view>
#include <vector>

struct InputClosed : std::exception {};

int readInt(std::string_view prompt, int min, int max);
std::string readText(std::string_view prompt);
std::vector<int> readInts(std::string_view prompt, std::size_t count, int max);

#endif
