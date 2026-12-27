#pragma once

#include <windows.h>

void WinterfallLog(const wchar_t* message) noexcept;
void WinterfallLogHresult(const wchar_t* operation, HRESULT result) noexcept;
LONG WINAPI WinterfallUnhandledExceptionFilter(EXCEPTION_POINTERS* exceptionInfo) noexcept;
