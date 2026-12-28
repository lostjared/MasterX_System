#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <wchar.h>

int main(int argc, char **argv);

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show)
{
    (void)instance;
    (void)previous;
    (void)command_line;
    (void)show;

    // Resolve the game's data directory from the executable.
    wchar_t path[32768];
    const DWORD capacity = sizeof(path) / sizeof(path[0]);
    const DWORD length = GetModuleFileNameW(NULL, path, capacity);
    wchar_t *separator = (length > 0 && length < capacity) ? wcsrchr(path, L'\\') : NULL;
    if (separator) {
        separator[1] = L'\0';
        if (SetCurrentDirectoryW(path)) {
            const int status = main(__argc, __argv);
            if (status != 0)
                MessageBoxW(NULL, L"LostMasterPiece2 could not run. Check the Vulkan runtime and the data folder.",
                            L"LostMasterPiece2", MB_OK | MB_ICONERROR);
            return status;
        }
    }
    return EXIT_FAILURE;
}

