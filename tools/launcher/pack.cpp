// Puts an unpacked release into RivellonRenewed.exe, so that one file is the whole download:
//   ddmod_pack <RivellonRenewed.exe> <folder of the release> <new file.exe>
// The program finds its files as the resource IDR_PACKAGE; the original stays as it is.

#include <cstdio>
#include <filesystem>
#include <string>

#include <windows.h>

#include "launcher/resource.h"
#include "setup/setup.h"

int wmain(int count, wchar_t** args) {
    using namespace ddmod;
    if (count != 4) {
        std::puts("ddmod_pack <program.exe> <folder of the release> <new file.exe>");
        return 2;
    }
    setup::Package package{std::filesystem::path(args[2])};
    package.files.erase(DDMOD_FILE_STEM ".exe");  // the program does not carry itself
    if (!package.Find(DDMOD_FILE_STEM ".asi") || !package.Find(DDMOD_FILE_STEM ".ini") || !package.Find("winmm.dll")) {
        std::puts("the folder holds no complete release");
        return 1;
    }
    std::string bytes = package.ToBytes();
    std::error_code ec;
    std::filesystem::copy_file(args[1], args[3], std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        std::puts("the new file cannot be written");
        return 1;
    }
    // A virus scanner can hold the new file for a moment.
    const auto add = [&] {
        const HANDLE update = BeginUpdateResourceW(args[3], FALSE);
        return update && UpdateResourceW(update, MAKEINTRESOURCEW(10), MAKEINTRESOURCEW(IDR_PACKAGE), 0, bytes.data(), static_cast<DWORD>(bytes.size())) &&
               EndUpdateResourceW(update, FALSE);
    };
    for (int tries = 1; !add(); ++tries) {
        if (tries == 20) {
            std::printf("adding the files failed (%lu)\n", GetLastError());
            return 1;
        }
        Sleep(250);
    }
    std::printf("%zu files, %zu bytes\n", package.files.size(), bytes.size());
    return 0;
}
