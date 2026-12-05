#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <urlmon.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace {

const wchar_t* kVersion = L"0.1.1";
const wchar_t* kDownloadUrls[] = {
    L"https://raw.githubusercontent.com/ShorkAlartim/Aethryn-engine/main/"
    L"Aethryn-engine-Windows-x64.zip",
    L"https://github.com/ShorkAlartim/Aethryn-engine/raw/main/"
    L"Aethryn-engine-Windows-x64.zip",
};
const wchar_t* kLogName = L"AethrynEngineSetup.log";

bool gSilent = false;

void Log(const wchar_t* line) {
    wchar_t path[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, path) == 0) return;
    wcscat(path, kLogName);
    HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, line, static_cast<DWORD>(wcslen(line) * sizeof(wchar_t)), &written, nullptr);
    const wchar_t* newline = L"\r\n";
    WriteFile(file, newline, static_cast<DWORD>(wcslen(newline) * sizeof(wchar_t)), &written,
              nullptr);
    CloseHandle(file);
}

void Logf(const wchar_t* format, ...) {
    wchar_t buffer[2048] = {};
    va_list args;
    va_start(args, format);
    vswprintf(buffer, 2048, format, args);
    va_end(args);
    Log(buffer);
}

void Info(const wchar_t* text) {
    if (!gSilent) {
        MessageBoxW(nullptr, text, L"Aethryn Engine Setup", MB_OK | MB_ICONINFORMATION);
    }
}

void Fail(const wchar_t* text) {
    Log(text);
    if (!gSilent) {
        MessageBoxW(nullptr, text, L"Aethryn Engine Setup", MB_OK | MB_ICONERROR);
    }
}

bool DefaultInstallDir(wchar_t* out, size_t count) {
    wchar_t base[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, base))) {
        return false;
    }
    swprintf(out, count, L"%ls\\Aethryn\\Engine-%ls", base, kVersion);
    return true;
}

bool SafeRelativePath(const wchar_t* path) {
    if (!path || !*path) return false;
    if (path[0] == L'\\' || path[0] == L'/') return false;
    if (wcschr(path, L':')) return false;
    const wchar_t* cursor = path;
    while (*cursor) {
        const wchar_t* end = wcschr(cursor, L'\\');
        if (!end) end = cursor + wcslen(cursor);
        const size_t length = static_cast<size_t>(end - cursor);
        if (length == 2 && cursor[0] == L'.' && cursor[1] == L'.') return false;
        if (length == 0) return false;
        cursor = (*end) ? end + 1 : end;
    }
    return true;
}

bool FileMatches(const wchar_t* fullPath, const unsigned char* data, uint64_t size) {
    HANDLE file = CreateFileW(fullPath, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER actualSize = {};
    if (!GetFileSizeEx(file, &actualSize) ||
        static_cast<uint64_t>(actualSize.QuadPart) != size) {
        CloseHandle(file);
        return false;
    }
    const DWORD chunkSize = 1u << 20;
    unsigned char* buffer =
        static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), 0, chunkSize));
    if (!buffer) {
        CloseHandle(file);
        return false;
    }
    bool same = true;
    uint64_t remaining = size;
    const unsigned char* cursor = data;
    while (remaining > 0) {
        const DWORD chunk = remaining > chunkSize ? chunkSize : static_cast<DWORD>(remaining);
        DWORD read = 0;
        if (!ReadFile(file, buffer, chunk, &read, nullptr) || read != chunk ||
            std::memcmp(buffer, cursor, chunk) != 0) {
            same = false;
            break;
        }
        cursor += chunk;
        remaining -= chunk;
    }
    HeapFree(GetProcessHeap(), 0, buffer);
    CloseHandle(file);
    return same;
}

bool WriteFileData(const wchar_t* fullPath, const unsigned char* data, uint64_t size) {
    HANDLE file = CreateFileW(fullPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    while (size > 0) {
        const DWORD chunk = size > (1u << 20) ? (1u << 20) : static_cast<DWORD>(size);
        DWORD written = 0;
        if (!WriteFile(file, data, chunk, &written, nullptr) || written != chunk) {
            CloseHandle(file);
            return false;
        }
        data += chunk;
        size -= chunk;
    }
    CloseHandle(file);
    return true;
}

bool InstallPayload(const wchar_t* installDir) {
    HRSRC resource = FindResourceW(nullptr, MAKEINTRESOURCEW(101), RT_RCDATA);
    if (!resource) {
        Log(L"payload resource not found");
        return false;
    }
    HGLOBAL loaded = LoadResource(nullptr, resource);
    const unsigned char* data = static_cast<const unsigned char*>(LockResource(loaded));
    const DWORD size = SizeofResource(nullptr, resource);
    if (!data || size < 12 || std::memcmp(data, "AETHPAY1", 8) != 0) {
        Log(L"payload header is invalid");
        return false;
    }

    uint32_t count = 0;
    std::memcpy(&count, data + 8, sizeof(count));
    uint32_t written = 0;
    uint32_t skipped = 0;
    size_t offset = 12;
    for (uint32_t index = 0; index < count; ++index) {
        if (offset + 4 > size) return false;
        uint32_t pathLength = 0;
        std::memcpy(&pathLength, data + offset, sizeof(pathLength));
        offset += 4;
        if (pathLength == 0 || pathLength >= 500 || offset + pathLength + 8 > size) return false;

        char relativeA[512] = {};
        std::memcpy(relativeA, data + offset, pathLength);
        offset += pathLength;

        uint64_t dataLength = 0;
        std::memcpy(&dataLength, data + offset, sizeof(dataLength));
        offset += 8;
        if (offset + dataLength > size) return false;

        wchar_t relativeW[512] = {};
        if (MultiByteToWideChar(CP_UTF8, 0, relativeA, -1, relativeW, 512) <= 0) return false;
        for (wchar_t* cursor = relativeW; *cursor; ++cursor) {
            if (*cursor == L'/') *cursor = L'\\';
        }
        if (!SafeRelativePath(relativeW)) {
            Logf(L"unsafe payload path: %ls", relativeW);
            return false;
        }

        wchar_t fullPath[MAX_PATH * 2] = {};
        swprintf(fullPath, MAX_PATH * 2, L"%ls\\%ls", installDir, relativeW);

        wchar_t parent[MAX_PATH * 2] = {};
        wcscpy(parent, fullPath);
        wchar_t* slash = wcsrchr(parent, L'\\');
        if (slash) {
            *slash = 0;
            SHCreateDirectoryExW(nullptr, parent, nullptr);
        }

        if (FileMatches(fullPath, data + offset, dataLength)) {
            ++skipped;
        } else {
            if (!WriteFileData(fullPath, data + offset, dataLength)) {
                Logf(L"cannot write %ls", fullPath);
                return false;
            }
            ++written;
        }
        offset += static_cast<size_t>(dataLength);
    }

    Logf(L"payload installed to %ls (updated: %u, unchanged: %u)", installDir, written, skipped);
    return true;
}

bool FileExists(const wchar_t* path) {
    const DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool IsZipFile(const wchar_t* path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    char signature[2] = {};
    DWORD read = 0;
    const bool ok = ReadFile(file, signature, 2, &read, nullptr) && read == 2;
    CloseHandle(file);
    return ok && signature[0] == 'P' && signature[1] == 'K';
}

bool RunTar(const wchar_t* zipPath, const wchar_t* installDir) {
    wchar_t command[4096] = {};
    swprintf(command, 4096, L"tar.exe -xf \"%ls\" -C \"%ls\"", zipPath, installDir);
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(nullptr, command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        nullptr, &startup, &process)) {
        Log(L"cannot start tar.exe");
        return false;
    }
    const DWORD wait = WaitForSingleObject(process.hProcess, 120000);
    DWORD exitCode = 1;
    if (wait == WAIT_OBJECT_0) GetExitCodeProcess(process.hProcess, &exitCode);
    else TerminateProcess(process.hProcess, 1);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (exitCode != 0) Logf(L"tar.exe exited with %lu", exitCode);
    return wait == WAIT_OBJECT_0 && exitCode == 0;
}

bool TryDownload(const wchar_t* installDir) {
    wchar_t tempDir[MAX_PATH] = {};
    wchar_t zipPath[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, tempDir) == 0) return false;
    if (GetTempFileNameW(tempDir, L"aet", 0, zipPath) == 0) return false;

    for (const wchar_t* url : kDownloadUrls) {
        Logf(L"downloading %ls", url);
        const HRESULT result = URLDownloadToFileW(nullptr, url, zipPath, 0, nullptr);
        if (FAILED(result)) {
            Logf(L"download failed: 0x%08lx", static_cast<unsigned long>(result));
            DeleteFileW(zipPath);
            continue;
        }
        if (!IsZipFile(zipPath)) {
            Log(L"download is not a zip archive");
            DeleteFileW(zipPath);
            continue;
        }

        SHCreateDirectoryExW(nullptr, installDir, nullptr);
        const bool extracted = RunTar(zipPath, installDir);
        DeleteFileW(zipPath);
        wchar_t executable[MAX_PATH * 2] = {};
        swprintf(executable, MAX_PATH * 2, L"%ls\\aethryn.exe", installDir);
        if (extracted && FileExists(executable)) {
            Log(L"github download installed");
            return true;
        }
        Log(L"extraction failed, trying next release URL");
    }
    Log(L"all download URLs failed, using bundled engine");
    return false;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    wchar_t installDir[MAX_PATH * 2] = {};
    bool offline = false;
    if (argv) {
        for (int index = 1; index < argc; ++index) {
            if (!wcscmp(argv[index], L"--silent")) {
                gSilent = true;
            } else if (!wcscmp(argv[index], L"--offline")) {
                offline = true;
            } else if (!wcscmp(argv[index], L"--dir") && index + 1 < argc) {
                wcsncpy(installDir, argv[++index], MAX_PATH * 2 - 1);
            }
        }
        LocalFree(argv);
    }

    if (!installDir[0] && !DefaultInstallDir(installDir, MAX_PATH * 2)) {
        Fail(L"Не удалось определить папку установки.");
        return 1;
    }

    if (!gSilent) {
        wchar_t message[2048] = {};
        swprintf(message, 2048,
                   L"Aethryn Engine %ls\n\nУстановить в:\n%ls\n\n"
                   L"Установщик попробует скачать движок из репозитория GitHub "
                   L"(downloads/Aethryn-engine-Windows-x64.zip). "
                   L"Если файла нет или нет сети, будет установлена "
                   L"встроенная версия %ls.",
                   kVersion, installDir, kVersion);
        if (MessageBoxW(nullptr, message, L"Aethryn Engine Setup",
                        MB_OKCANCEL | MB_ICONINFORMATION) != IDOK) {
            return 2;
        }
    }

    Logf(L"Aethryn Engine %ls setup started", kVersion);
    SHCreateDirectoryExW(nullptr, installDir, nullptr);

    bool installed = false;
    if (!offline) installed = TryDownload(installDir);
    if (!installed) {
        if (!offline) {
            Info(L"Не удалось скачать Aethryn-engine-Windows-x64.zip "
                 L"из репозитория GitHub.\n\n"
                 L"Устанавливаю встроенную версию 0.1.1.");
        }
        installed = InstallPayload(installDir);
    }

    if (!installed) {
        Fail(L"Установка не удалась. Подробности: %TEMP%\\AethrynEngineSetup.log");
        return 1;
    }

    if (!gSilent) {
        wchar_t message[2048] = {};
        swprintf(message, 2048,
                   L"Aethryn Engine %ls установлен:\n%ls\n\n"
                   L"Обновлены только изменённые файлы.\n\n"
                   L"Проверка:\n  aethryn.exe --version\n\n"
                   L"Пример:\n  aethryn.exe run examples\\hello_world.ae",
                   kVersion, installDir);
        MessageBoxW(nullptr, message, L"Aethryn Engine Setup", MB_OK | MB_ICONINFORMATION);
    }
    Log(L"setup finished");
    return 0;
}
