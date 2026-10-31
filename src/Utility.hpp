#pragma once
#include <cassert>
#include <cstddef>
#include <concepts>

template <std::integral T>
constexpr size_t toSizeT(T intgr)
{
    assert(intgr >= 0 && "Trying to cast negative size");
    return static_cast<size_t>(intgr);
};