#pragma once
#include <cstdint>
#include <concepts>

template <std::integral T>
size_t toSizeT(T intgr)
{
    assert(intgr >= 0 && "Trying to cast negative size");
    return static_cast<size_t>(intgr);
};