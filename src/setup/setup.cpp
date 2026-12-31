#include "setup/setup.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>

#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include "core/sha256.h"
#include "setup/inifile.h"

namespace ddmod::setup {

namespace fs = std::filesystem;

namespace {

constexpr const wchar_t* kStem = L"" DDMOD_FILE_STEM;
constexpr const char* kSteamAppId = "214170";

std::wstring Name(const wchar_t* extension) { return std::wstring(kStem) + extension; }

std::wstring Wide(std::string_view utf8) {
    std::wstring out(MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), static_cast<int>(out.size()));
    return out;
}

bool Exists(const fs::path& p) {
    std::error_code ec;
    return fs::exists(p, ec);
}

bool SameFolder(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    return fs::equivalent(a, b, ec);
}

std::string Hash(const std::string* data) {
    if (!data) return {};
    std::string hex = sha256::ToHex(sha256::Of({reinterpret_cast<const std::uint8_t*>(data->data()), data->size()}));
    std::transform(hex.begin(), hex.end(), hex.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return hex;
}

std::string Hash(const fs::path& file) {
    const auto digest = sha256::OfFile(file);
    std::string hex = digest ? sha256::ToHex(*digest) : std::string();
    std::transform(hex.begin(), hex.end(), hex.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return hex;
}

bool IsOurs(const PinnedFile& pin, const std::string& hash) {
    return !hash.empty() && (hash == pin.sha256 || std::find(pin.earlier.begin(), pin.earlier.end(), hash) != pin.earlier.end());
}

// The quoted strings of one line of Valve's text format, with \\ and \" resolved.
std::vector<std::string> Quoted(std::string_view line) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] != '"') continue;
        std::string word;
        for (++i; i < line.size() && line[i] != '"'; ++i) {
            if (line[i] == '\\' && i + 1 < line.size()) ++i;
            word += line[i];
        }
        out.push_back(word);
    }
    return out;
}

std::vector<std::string> ValuesOf(std::string_view vdf, std::string_view key) {
    std::vector<std::string> out;
    while (!vdf.empty()) {
        const std::size_t lf = std::min(vdf.find('\n'), vdf.size());
        const std::vector<std::string> words = Quoted(vdf.substr(0, lf));
        if (words.size() == 2 && words[0] == key) out.push_back(words[1]);
        vdf.remove_prefix(std::min(lf + 1, vdf.size()));
    }
    return out;
}

std::wstring RegString(HKEY root, const std::wstring& key, const wchar_t* value) {
    wchar_t buffer[1024];
    DWORD size = sizeof(buffer);
    if (RegGetValueW(root, key.c_str(), value, RRF_RT_REG_SZ, nullptr, buffer, &size) != ERROR_SUCCESS) return {};
    return buffer;
}

// Names in the list of DirectX files a setup put into the game folder (one per line; the earlier
// PowerShell setup wrote a byte order mark).
fs::path MarkerFile(const fs::path& game) { return game / kStem / L"dgvoodoo-installed.txt"; }
std::vector<std::string> InstalledDgVoodoo(const fs::path& game) {
    std::string text;
    ReadFile(MarkerFile(game), text);
    if (text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3);
    std::vector<std::string> names;
    std::string word;
    for (const char c : text + "\n") {
        if (c != '\n' && c != '\r') {
            word += c;
        } else if (!word.empty()) {
            if (std::find(names.begin(), names.end(), word) == names.end()) names.push_back(word);
            word.clear();
        }
    }
    return names;
}

struct Copy {
    fs::path target;
    std::string data;
};

// Writes all files beside their targets first, then swaps them in. A full disk or missing rights
// show up in the first half, when nothing is changed yet.
Result WriteAll(const std::vector<Copy>& files) {
    Result result;
    std::vector<fs::path> staged;
    std::error_code ec;
    const auto part = [](const fs::path& p) { return fs::path(p.native() + L".rrnew"); };
    for (const Copy& f : files) {
        fs::create_directories(f.target.parent_path(), ec);
        const fs::path file = part(f.target);
        staged.push_back(file);
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out.write(f.data.data(), static_cast<std::streamsize>(f.data.size()));
        out.close();
        if (!out) {
            for (const fs::path& s : staged) fs::remove(s, ec);
            result.outcome = Outcome::CannotWrite;
            result.detail = f.target.filename().native();
            return result;
        }
    }
    for (const Copy& f : files) {
        if (MoveFileExW(part(f.target).c_str(), f.target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) continue;
        fs::remove(part(f.target), ec);
        if (result.outcome == Outcome::Ok) result = {Outcome::Partly, f.target.filename().native()};
    }
    return result;
}

Result Failed(Outcome outcome, std::wstring detail = {}) { return {outcome, std::move(detail)}; }

}  // namespace

const Pins& ReleasePins() {
    // The same values as in setup/setup.ps1 (a unit test compares them).
    static const Pins pins{
        {"winmm.dll", "EC2F4824ECA58DD40F425756A4A7CEC77B8E381F21D11D7C846EC4B339B617AB", {}},
        {{"DDraw.dll", "3CA5E2EA7CBCB9565D9D6A4BB4030C83C06170052A9B4F3552274C5360024AB7",
          {"612A24408A090A3C6F3886557FA18034EE742E94AD0A40EBDF854D2816176C2E",
           "F68CD82BFB585C9B6676C6282B0FAC713C9567EAE624BC991C5BCFE5881C7BEF"}},
         {"D3DImm.dll", "930E9061F3A476B9A7B33ED80DF44AE8A9A9A712D05A3E3E2F07A4B22E9C8B74",
          {"93C534F2D17419EA78F15551F7E0AAC78B3C503733A840914FA063708A5AFE8E",
           "85AA1D15D6880DBE927458F6A045A631264BA128528010B7296EC5C3A640E0AC"}},
         {"dgVoodooCpl.exe", "43073AA81F42631ED876CD0D6BE21E64E2AF186AA3980B634240AD535CCCFDD3",
          {"87FB878166DCAEF3E75FF170DE030527C73F5C9B164C5943DA13F8A97B0B75C6",
           "DB43FD68878DE5A088897CC2DBABC4B2254CFC32BB29A3D2C2DC60E5512EB9A1"}},
         {"dgVoodoo.conf", "45CC0EB8E6ED4F067ACA1B2E4AC1268DFBD164BBBD06D264C53E8A60642C4DBF", {}, true}},
    };
    return pins;
}

bool ReadFile(const fs::path& file, std::string& out) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return !in.bad();
}

bool WriteFile(const fs::path& file, std::string_view data) {
    return WriteAll({{file, std::string(data)}}).outcome == Outcome::Ok;
}

bool Newer(std::string_view candidate, std::string_view than) {
    const auto parse = [](std::string_view s) -> std::optional<std::vector<int>> {
        if (!s.empty() && (s.front() == 'v' || s.front() == 'V')) s.remove_prefix(1);
        std::vector<int> parts{0};
        bool digit = false;
        for (const char c : s) {
            if (c >= '0' && c <= '9') {
                if (parts.back() > 99999) return std::nullopt;
                parts.back() = parts.back() * 10 + (c - '0');
                digit = true;
            } else if (c == '.' && digit) {
                parts.push_back(0);
                digit = false;
            } else {
                return std::nullopt;
            }
        }
        if (!digit) return std::nullopt;
        parts.resize(4);
        return parts;
    };
    const auto a = parse(candidate), b = parse(than);
    return a && b && *a > *b;
}

bool IsGameFolder(const fs::path& dir) {
    std::error_code ec;
    return !dir.empty() && fs::is_regular_file(dir / L"div.exe", ec);
}

Store StoreOf(const fs::path& dir) {
    std::error_code ec;
    const fs::path steamapps = dir.parent_path().parent_path();
    if (_wcsicmp(dir.parent_path().filename().c_str(), L"common") == 0 &&
        fs::exists(steamapps / (std::wstring(L"appmanifest_") + Wide(kSteamAppId) + L".acf"), ec)) {
        return Store::Steam;
    }
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (_wcsnicmp(entry.path().filename().c_str(), L"goggame", 7) == 0) return Store::Gog;
    }
    return Store::Other;
}

std::vector<std::string> SteamLibraries(std::string_view vdf) { return ValuesOf(vdf, "path"); }

std::string SteamInstallDir(std::string_view manifest) {
    const std::vector<std::string> dirs = ValuesOf(manifest, "installdir");
    return dirs.empty() ? std::string() : dirs.front();
}

std::vector<Game> FindGames() {
    std::vector<Game> games;
    const auto add = [&](const fs::path& dir, Store store) {
        if (!IsGameFolder(dir)) return;
        for (const Game& g : games) {
            if (SameFolder(g.dir, dir)) return;
        }
        games.push_back({fs::path(dir).make_preferred(), store});
    };
    std::wstring steam = RegString(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
    if (steam.empty()) steam = RegString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath");  // 32-bit view
    if (!steam.empty()) {
        std::string text;
        std::vector<fs::path> libraries{fs::path(steam)};
        if (ReadFile(fs::path(steam) / L"steamapps" / L"libraryfolders.vdf", text)) {
            for (const std::string& path : SteamLibraries(text)) libraries.emplace_back(Wide(path));
        }
        for (const fs::path& library : libraries) {
            const fs::path apps = library / L"steamapps";
            if (!ReadFile(apps / (std::wstring(L"appmanifest_") + Wide(kSteamAppId) + L".acf"), text)) continue;
            add(apps / L"common" / Wide(SteamInstallDir(text)), Store::Steam);
        }
    }
    // Every game of GOG's list whose folder holds a div.exe, so no product number is needed.
    HKEY list = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\GOG.com\\Games", 0, KEY_READ, &list) == ERROR_SUCCESS) {
        wchar_t id[256];
        DWORD size = static_cast<DWORD>(std::size(id));
        for (DWORD i = 0; RegEnumKeyExW(list, i, id, &size, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; ++i) {
            const std::wstring path = RegString(list, id, L"path");
            if (!path.empty()) add(path, Store::Gog);
            size = static_cast<DWORD>(std::size(id));
        }
        RegCloseKey(list);
    }
    return games;
}

bool GameRuns(const fs::path& game) {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W entry{sizeof(entry)};
    bool runs = false;
    for (BOOL more = Process32FirstW(snapshot, &entry); more && !runs; more = Process32NextW(snapshot, &entry)) {
        if (_wcsicmp(entry.szExeFile, L"div.exe") != 0) continue;
        runs = true;
        if (const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID)) {
            std::wstring path(32768, L'\0');
            DWORD size = static_cast<DWORD>(path.size());
            if (QueryFullProcessImageNameW(process, 0, path.data(), &size)) {
                path.resize(size);
                runs = SameFolder(fs::path(path).parent_path(), game);
            }
            CloseHandle(process);
        }
    }
    CloseHandle(snapshot);
    return runs;
}

bool OnWine() {
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll && GetProcAddress(ntdll, "wine_get_version") != nullptr;
}

Status Inspect(const fs::path& game, const Pins& pins) {
    Status s;
    s.installed = Exists(game / Name(L".asi")) && Exists(game / pins.loader.name);
    std::string text;
    if (s.installed && ReadFile(game / kStem / L"version.txt", text)) {
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
        s.version = text;
    }
    const fs::path ddraw = game / L"DDraw.dll";
    s.dgVoodoo = Exists(ddraw);
    for (const PinnedFile& f : pins.dgVoodoo) {
        if (s.dgVoodoo && f.name == "DDraw.dll") s.dgVoodooOurs = IsOurs(f, Hash(ddraw));
    }
    return s;
}

namespace {
constexpr std::string_view kPackageMark = "RRPACK1\n";
}

Package::Package(const fs::path& unpacked) : folder(unpacked) {
    const auto take = [&](const fs::path& relative) {
        std::string data;
        if (ReadFile(unpacked / relative, data)) files[relative] = std::move(data);
    };
    take(ReleasePins().loader.name);
    for (const wchar_t* extension : {L".asi", L".ini", L".exe"}) take(Name(extension));
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(unpacked / kStem, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const fs::path relative = it->path().lexically_relative(unpacked);
        if (it->is_directory(ec)) {
            if (it.depth() == 0 && relative.filename() == L"logs") it.disable_recursion_pending();
        } else if (it.depth() > 0 || relative.extension() != L".txt") {  // not the notes of an installed copy
            take(relative);
        }
    }
}

Package Package::FromBytes(std::span<const std::uint8_t> bytes) {
    std::string_view left(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (!left.starts_with(kPackageMark)) return {};
    left.remove_prefix(kPackageMark.size());
    const auto block = [&](std::string_view& out) {
        if (left.size() < 4) return false;
        std::uint32_t size = 0;
        for (int i = 3; i >= 0; --i) size = size << 8 | static_cast<std::uint8_t>(left[i]);
        left.remove_prefix(4);
        if (left.size() < size) return false;
        out = left.substr(0, size);
        left.remove_prefix(size);
        return true;
    };
    Package package;
    while (!left.empty()) {
        std::string_view name, data;
        if (!block(name) || !block(data)) return {};
        const fs::path path = Wide(name);
        if (path.is_absolute() || path.has_root_path() || name.find("..") != std::string_view::npos) return {};
        package.files[path] = data;
    }
    return package;
}

std::string Package::ToBytes() const {
    std::string out(kPackageMark);
    const auto block = [&](std::string_view data) {
        for (int i = 0; i < 4; ++i) out += static_cast<char>(data.size() >> 8 * i & 255);
        out += data;
    };
    for (const auto& [path, data] : files) {
        const std::u8string name = path.generic_u8string();
        block({reinterpret_cast<const char*>(name.data()), name.size()});
        block(data);
    }
    return out;
}

const std::string* Package::Find(const fs::path& relative) const {
    const auto it = files.find(relative);
    return it == files.end() || it->second.empty() ? nullptr : &it->second;
}

Result Install(const Options& options, const Pins& pins) {
    const Package& from = options.package;
    const fs::path& game = options.game;
    if (!IsGameFolder(game)) return Failed(Outcome::NoGame);
    if (GameRuns(game)) return Failed(Outcome::GameRunning);
    const bool inPlace = !from.folder.empty() && SameFolder(from.folder, game);

    // Everything is checked before the first file is written.
    const fs::path loader = pins.loader.name, asi = Name(L".asi"), exe = Name(L".exe"), ini = Name(L".ini");
    const fs::path folder = kStem, untouched = folder / Name(L".default.ini");
    if (Hash(from.Find(loader)) != pins.loader.sha256) {
        // In the game folder itself this is another program's file, not a damaged download.
        return Failed(inPlace && from.Find(loader) ? Outcome::ForeignLoader : Outcome::PackageBroken, loader.native());
    }
    if (!inPlace && Exists(game / loader) && !IsOurs(pins.loader, Hash(game / loader))) {
        return Failed(Outcome::ForeignLoader, loader.native());
    }
    for (const fs::path& needed : {asi, ini}) {
        if (!from.Find(needed)) return Failed(Outcome::PackageBroken, needed.native());
    }
    const fs::path fonts = folder / L"fonts";
    if (std::none_of(from.files.begin(), from.files.end(), [&](const auto& f) { return f.first.parent_path() == fonts; })) {
        return Failed(Outcome::PackageBroken, fonts.native());
    }

    std::vector<Copy> files;
    std::string data;
    std::error_code ec;
    if (!inPlace) {
        for (const auto& [relative, content] : from.files) {
            if (content.empty()) return Failed(Outcome::PackageBroken, relative.native());
            if (relative != ini && relative != untouched && relative != exe) files.push_back({game / relative, content});
        }
        // The program itself, unless it is the one that runs in the game folder.
        if (!fs::equivalent(game / exe, options.program, ec)) {
            if (const std::string* own = from.Find(exe)) files.push_back({game / exe, *own});
            else if (!options.program.empty() && ReadFile(options.program, data) && !data.empty()) files.push_back({game / exe, data});
        }
        // The INI of this version with the player's values, and an untouched copy for the next update.
        // A package that was used in a game folder has its own untouched copy.
        const std::string& ours = from.Find(untouched) ? *from.Find(untouched) : *from.Find(ini);
        std::string old, oldDefault;
        ReadFile(game / untouched, oldDefault);
        files.push_back({game / untouched, ours});
        files.push_back({game / ini, ReadFile(game / ini, old) ? MergeIni(ours, old, oldDefault) : *from.Find(ini)});
    }
    files.push_back({game / folder / L"version.txt", options.version + "\r\n"});

    // dgVoodoo2: all of its files or none. A DirectX file of another program or version stays.
    Result result;
    std::vector<std::string> installed = InstalledDgVoodoo(game);
    if (options.dgVoodoo) {
        std::vector<Copy> wrapper;
        std::vector<std::string> names;
        for (const PinnedFile& f : pins.dgVoodoo) {
            const fs::path target = game / f.name;
            if (Exists(target)) {
                if (f.keepExisting) continue;
                const std::string hash = Hash(target);
                if (hash == f.sha256) continue;
                const bool earlierOurs = std::find(installed.begin(), installed.end(), f.name) != installed.end() && IsOurs(f, hash);
                if (!earlierOurs) {
                    result.dgVoodooSkipped = true;
                    break;
                }
            }
            const fs::path source = folder / L"dgvoodoo2" / f.name;
            const std::string* content = from.Find(source);
            if (Hash(content) != f.sha256) return Failed(Outcome::PackageBroken, source.native());
            wrapper.push_back({target, *content});
            names.push_back(f.name);
        }
        if (!result.dgVoodooSkipped && !wrapper.empty()) {
            files.insert(files.end(), wrapper.begin(), wrapper.end());
            for (const std::string& n : names) {
                if (std::find(installed.begin(), installed.end(), n) == installed.end()) installed.push_back(n);
            }
            std::string marker;
            for (const std::string& n : installed) marker += n + "\r\n";
            files.push_back({MarkerFile(game), marker});
        }
    }
    const bool skipped = result.dgVoodooSkipped;
    result = WriteAll(files);
    result.dgVoodooSkipped = skipped;
    return result;
}

Result Uninstall(const fs::path& game, const fs::path& self, const Pins& pins) {
    if (!IsGameFolder(game)) return Failed(Outcome::NoGame);
    if (GameRuns(game)) return Failed(Outcome::GameRunning);
    Result result;
    std::error_code ec;
    const auto remove = [&](const fs::path& name) {
        if (!Exists(game / name)) return;
        fs::remove_all(game / name, ec);
        if (ec && result.outcome == Outcome::Ok) result = {Outcome::Partly, name.native()};
    };
    // First what the marker names, because the marker lies in our folder.
    for (const std::string& name : InstalledDgVoodoo(game)) {
        for (const PinnedFile& f : pins.dgVoodoo) {
            if (f.name == name && (f.keepExisting || IsOurs(f, Hash(game / f.name)))) remove(f.name);
        }
    }
    if (IsOurs(pins.loader, Hash(game / pins.loader.name))) remove(pins.loader.name);
    for (const wchar_t* extension : {L".asi", L".ini", L".log", L".prev.log", L"-Setup.cmd"}) remove(Name(extension));
    remove(kStem);
    const fs::path program = game / Name(L".exe");
    if (Exists(program)) {
        if (fs::equivalent(program, self, ec)) result.programStays = true;
        else remove(Name(L".exe"));
    }
    for (const auto& entry : fs::directory_iterator(game, ec)) {
        const std::wstring name = entry.path().filename().native();
        if (name.starts_with(L"savegames-backup-v") && entry.is_directory(ec)) result.saveCopies.push_back(name);
    }
    return result;
}

bool Play(const fs::path& game) {
    if (StoreOf(game) == Store::Steam && !OnWine()) {
        const std::wstring url = L"steam://rungameid/" + Wide(kSteamAppId);
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
    }
    std::wstring command = L"\"" + (game / L"div.exe").native() + L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, game.c_str(), &startup, &process)) return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

}  // namespace ddmod::setup
