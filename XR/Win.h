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
#include <string>
#include <format>

#ifdef PERFORMANCE_COUNTER
class PerformanceCounter
{
public:
	PerformanceCounter(const char* Pre) : Prefix(Pre) { OnStart(); }
	virtual ~PerformanceCounter() { OnEnd(); }

	void OnStart() {
		QueryPerformanceFrequency(&Freq);
		QueryPerformanceCounter(&Start);
	}
	double OnEnd() {
		QueryPerformanceCounter(&End);
		const auto MSec = 1000.0 * static_cast<double>(End.QuadPart - Start.QuadPart) / static_cast<double>(Freq.QuadPart);
		OutputDebugStringA(std::data(std::format("{} {:.2f} ms\n", Prefix, MSec)));
		return MSec;
	}
protected:
	std::string Prefix;
	LARGE_INTEGER Freq, Start, End;
};
#endif

template<typename T> static constexpr size_t TotalSizeOf(const std::vector<T>& rhs) { return sizeof(T) * size(rhs); }
template<typename T, size_t U> static constexpr size_t TotalSizeOf(const std::array<T, U>& rhs) { return sizeof(rhs); }
template<typename T> [[nodiscard]] static size_t IndexOf(const std::vector<T>& Vector, const T& rhs) { return static_cast<size_t>(&rhs - &*std::begin(Vector)); }