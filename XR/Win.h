#pragma once

#include <Windows.h>
#ifdef _DEBUG
#define LOG(_X) OutputDebugString(_X)
#define LOGA(_X) OutputDebugStringA(_X)
#define LOGW(_X) OutputDebugStringW(_X)
#else
#define LOG(_X)
#define LOGA(_X)
#define LOGW(_X)
#endif