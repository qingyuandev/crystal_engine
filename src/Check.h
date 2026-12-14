#pragma once
#include <windows.h>
#include <cstdio>
#include <stdexcept>

inline void Check(HRESULT result, const char* operation)
{
    if (FAILED(result))
    {
        char message[256];
        sprintf_s(message, "%s failed (HRESULT 0x%08lX)", operation, static_cast<unsigned long>(result));
        throw std::runtime_error(message);
    }
}
