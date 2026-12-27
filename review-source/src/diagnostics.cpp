#include "diagnostics.h"

#include <array>
#include <cstdio>
#include <string>

namespace {
std::wstring GetLogPath() {
    wchar_t base[MAX_PATH]{};
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        length = GetTempPathW(MAX_PATH, base);
        if (length == 0 || length >= MAX_PATH) return L"Winterfall.log";
    }

    std::wstring directory(base, length);
    while (!directory.empty() && (directory.back() == L'\\' || directory.back() == L'/')) {
        directory.pop_back();
    }
    directory += L"\\Winterfall\\Logs";
    CreateDirectoryW((directory.substr(0, directory.find_last_of(L'\\'))).c_str(), nullptr);
    CreateDirectoryW(directory.c_str(), nullptr);
    return directory + L"\\winterfall.log";
}

void AppendLine(const std::wstring& line) noexcept {
    try {
        const std::wstring path = GetLogPath();
        HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return;
        SYSTEMTIME time{};
        GetLocalTime(&time);
        wchar_t prefix[64]{};
        swprintf_s(prefix, L"[%04u-%02u-%02u %02u:%02u:%02u.%03u] ",
                   time.wYear, time.wMonth, time.wDay,
                   time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
        std::wstring output(prefix);
        output += line;
        output += L"\r\n";
        const int bytesNeeded = WideCharToMultiByte(CP_UTF8, 0, output.c_str(),
                                                     static_cast<int>(output.size()),
                                                     nullptr, 0, nullptr, nullptr);
        if (bytesNeeded > 0) {
            std::string utf8(static_cast<std::size_t>(bytesNeeded), '\0');
            WideCharToMultiByte(CP_UTF8, 0, output.c_str(), static_cast<int>(output.size()),
                                utf8.data(), bytesNeeded, nullptr, nullptr);
            DWORD written = 0;
            WriteFile(file, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
        }
        CloseHandle(file);
    } catch (...) {
        // Diagnostics must never destabilize the application.
    }
}
} // namespace

void WinterfallLog(const wchar_t* message) noexcept {
    if (!message) return;
    AppendLine(message);
}

void WinterfallLogHresult(const wchar_t* operation, HRESULT result) noexcept {
    wchar_t line[256]{};
    swprintf_s(line, L"%s failed: HRESULT=0x%08lX", operation ? operation : L"Operation",
               static_cast<unsigned long>(result));
    AppendLine(line);
}

LONG WINAPI WinterfallUnhandledExceptionFilter(EXCEPTION_POINTERS* exceptionInfo) noexcept {
    wchar_t line[256]{};
    const DWORD code = exceptionInfo && exceptionInfo->ExceptionRecord
        ? exceptionInfo->ExceptionRecord->ExceptionCode : 0;
    const void* address = exceptionInfo && exceptionInfo->ExceptionRecord
        ? exceptionInfo->ExceptionRecord->ExceptionAddress : nullptr;
    swprintf_s(line, L"FATAL: unhandled exception 0x%08lX at %p", code, address);
    AppendLine(line);
    return EXCEPTION_EXECUTE_HANDLER;
}
