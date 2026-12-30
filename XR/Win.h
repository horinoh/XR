#pragma once

#include <Windows.h>
#ifdef _DEBUG
#define LOG(_X) OutputDebugString(_X)
#define LOGA(_X) OutputDebugStringA(_X)
#define LOGW(_X) OutputDebugStringW(_X)
#define PERFORMANCE_COUNTER
#else
#define LOG(_X)
#define LOGA(_X)
#define LOGW(_X)
#endif

#include <array>
#include <vector>

template<typename T> static constexpr size_t TotalSizeOf(const std::vector<T>& rhs) { return sizeof(T) * size(rhs); }
template<typename T, size_t U> static constexpr size_t TotalSizeOf(const std::array<T, U>& rhs) { return sizeof(rhs); }
template<typename T> [[nodiscard]] static size_t IndexOf(const std::vector<T>& Vector, const T& rhs) { return static_cast<size_t>(&rhs - &*std::begin(Vector)); }