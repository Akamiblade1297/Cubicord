#ifndef FUNCS_H
#define FUNCS_H

#include <string>

enum Substr {
    LEFT,
    RIGHT,
};
std::string split(std::string& str, std::string del, Substr ret);

#endif
