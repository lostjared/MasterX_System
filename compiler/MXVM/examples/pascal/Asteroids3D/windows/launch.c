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

    // Pascal loads data/ relative to the working directory.
    wchar_t path[32768];
    const DWORD capacity = sizeof(path) / sizeof(path[0]);
    const DWORD length = GetModuleFileNameW(NULL, path, capacity);
    wchar_t *separator = (length > 0 && length < capacity) ? wcsrchr(path, L'\\') : NULL;
    if (separator != NULL) {
        separator[1] = L'\0';
        if (SetCurrentDirectoryW(path)) {
            const int status = main(__argc, __argv);
            if (status != 0) {
                const wchar_t *message = L"Asteroids 3D ended with an error.";
                if (status == 1)
                    message = L"Could not open the Vulkan window. Check that the MXVK runtime is available.";
                else if (status == 2)
                    message = L"Could not load the game assets. Check that the data folder is beside Asteroids3D.exe.";
                else if (status == 3)
                    message = L"Asteroids 3D could not render a frame.";
                MessageBoxW(NULL, message, L"Asteroids 3D", MB_OK | MB_ICONERROR);
            }
            return status;
        }
    }

    MessageBoxW(NULL, L"Could not open the game's folder.", L"Asteroids 3D", MB_OK | MB_ICONERROR);
    return EXIT_FAILURE;
}
