#include "setup/setup.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <optional>
#include <system_error>

#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include "core/sha256.h"
#include "core/update.h"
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

// Beside a target: its new content, and what was there before until everything is in place.
constexpr const wchar_t* kNew = L".rrnew";
constexpr const wchar_t* kOld = L".rrold";
fs::path Beside(const fs::path& target, const wchar_t* extension) { return fs::path(target.native() + extension); }

// Takes a write protection away; what the attributes were, or INVALID_FILE_ATTRIBUTES if there is no file.
DWORD Unprotect(const fs::path& file) {
    const DWORD attributes = GetFileAttributesW(file.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY)) SetFileAttributesW(file.c_str(), attributes & ~FILE_ATTRIBUTE_READONLY);
    return attributes;
}

void Remove(const fs::path& file) {
    Unprotect(file);
    DeleteFileW(file.c_str());
}

// Runs `act` until it works. A file that another program holds, often a virus scanner for a moment, is
// tried again for `patience` milliseconds. Returns Windows' error, 0 if it worked.
template <typename F>
DWORD Patiently(unsigned patience, F act) {
    for (const ULONGLONG start = GetTickCount64();; Sleep(100)) {
        if (act()) return 0;
        const DWORD error = GetLastError();
        const bool held = error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION || error == ERROR_USER_MAPPED_FILE;
        if (!held || GetTickCount64() - start >= patience) return error ? error : ERROR_GEN_FAILURE;
    }
}

// `there`: the folder is known to be writable, so "access denied" means that a program holds the file.
Reason ReasonOf(DWORD error, bool there) {
    switch (error) {
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL:
    case ERROR_DISK_QUOTA_EXCEEDED: return Reason::NoSpace;
    case ERROR_ACCESS_DENIED: return there ? Reason::InUse : Reason::NoAccess;
    case ERROR_WRITE_PROTECT:
    case ERROR_PRIVILEGE_NOT_HELD: return Reason::NoAccess;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
    case ERROR_USER_MAPPED_FILE: return Reason::InUse;
    default: return Reason::Unknown;
    }
}

DWORD WriteNew(const fs::path& file, std::string_view data) {
    Remove(file);
    const HANDLE out = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) return GetLastError();
    DWORD written = 0;
    const bool good = ::WriteFile(out, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) && written == data.size();
    const DWORD error = good ? 0 : GetLastError();
    CloseHandle(out);
    return good ? 0 : error ? error : ERROR_DISK_FULL;
}

// Writes all files beside their targets first, then swaps them in; what was there is kept meanwhile and
// put back if one of them cannot be replaced. So a failure leaves the old state.
Result WriteAll(std::vector<Copy> files, unsigned patience) {
    std::error_code ec;
    std::string there;
    std::erase_if(files, [&](const Copy& f) { return ReadFile(f.target, there) && there == f.data; });

    std::vector<fs::path> folders;  // made here, outermost first
    std::size_t swapped = 0;
    std::vector<bool> kept(files.size());
    const auto failed = [&](const Copy& at, DWORD error, bool known) {
        Result result{Outcome::CannotWrite, at.target.filename().native()};
        result.reason = ReasonOf(error, known);
        result.error = error;
        while (swapped-- > 0) {
            const fs::path& target = files[swapped].target;
            const DWORD left = Patiently(patience, [&] {
                return kept[swapped] ? MoveFileExW(Beside(target, kOld).c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
                                     : DeleteFileW(target.c_str());
            });
            if (left == 0 || result.outcome == Outcome::Partly) continue;
            result.outcome = Outcome::Partly;
            result.detail = target.filename().native();
            result.reason = ReasonOf(left, true);
            result.error = left;
        }
        for (const Copy& f : files) {
            Remove(Beside(f.target, kNew));
            Remove(Beside(f.target, kOld));
        }
        for (auto folder = folders.rbegin(); folder != folders.rend(); ++folder) RemoveDirectoryW(folder->c_str());  // only if empty
        return result;
    };

    for (const Copy& f : files) {
        std::vector<fs::path> missing;
        for (fs::path p = f.target.parent_path(); !p.empty() && p != p.parent_path() && !Exists(p); p = p.parent_path()) missing.push_back(p);
        folders.insert(folders.end(), missing.rbegin(), missing.rend());
        fs::create_directories(f.target.parent_path(), ec);
        if (const DWORD error = WriteNew(Beside(f.target, kNew), f.data)) return failed(f, error, false);
    }
    // One file alone is replaced in one step, there is nothing to put back.
    for (std::size_t i = 0; files.size() > 1 && i < files.size(); ++i) {
        const fs::path& target = files[i].target;
        if (!Exists(target)) continue;
        Remove(Beside(target, kOld));
        if (const DWORD error = Patiently(patience, [&] { return CopyFileW(target.c_str(), Beside(target, kOld).c_str(), FALSE); })) return failed(files[i], error, true);
        kept[i] = true;
    }
    for (; swapped < files.size(); ++swapped) {
        const fs::path& target = files[swapped].target;
        const DWORD attributes = Unprotect(target);
        const DWORD error = Patiently(patience, [&] { return MoveFileExW(Beside(target, kNew).c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); });
        if (!error) continue;
        if (attributes != INVALID_FILE_ATTRIBUTES) SetFileAttributesW(target.c_str(), attributes);
        return failed(files[swapped], error, true);
    }
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (kept[i]) Remove(Beside(files[i].target, kOld));
    }
    return {};
}

// What an installation left behind that was killed halfway: files with our two extensions beside the names
// we write, and in our own folder.
void RemoveLeftovers(const fs::path& game, const Pins& pins) {
    std::vector<fs::path> names{pins.loader.name};
    for (const PinnedFile& f : pins.dgVoodoo) names.emplace_back(f.name);
    for (const wchar_t* extension : {L".asi", L".ini", L".ini.old", L".exe"}) names.emplace_back(Name(extension));
    std::error_code ec;
    const auto remove = [&](const fs::path& file) {
        if (fs::is_regular_file(file, ec)) Remove(file);
    };
    for (const fs::path& name : names) {
        remove(Beside(game / name, kNew));
        remove(Beside(game / name, kOld));
    }
    std::vector<fs::path> ours;
    for (auto it = fs::recursive_directory_iterator(game / kStem, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it.depth() == 0 && it->path().filename() == L"update") it.disable_recursion_pending();  // a download may be on its way
        if (it->path().extension() == kNew || it->path().extension() == kOld) ours.push_back(it->path());
    }
    for (const fs::path& file : ours) remove(file);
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
    out.clear();
    const HANDLE in = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (in == INVALID_HANDLE_VALUE) return false;
    char block[65536];
    DWORD got = 0;
    bool good = true;
    while ((good = ::ReadFile(in, block, sizeof(block), &got, nullptr) != FALSE) && got > 0) out.append(block, got);
    CloseHandle(in);
    if (!good) out.clear();  // never a part of it
    return good;
}

Result Put(const fs::path& file, std::string_view data) { return WriteAll({{file, std::string(data)}}, 1000); }

bool WriteFile(const fs::path& file, std::string_view data) { return Put(file, data).outcome == Outcome::Ok; }

IniRead ReadIni(const fs::path& file, std::string& out) {
    out.clear();
    if (!Exists(file)) return IniRead::Missing;
    std::string bytes;
    if (!ReadFile(file, bytes)) return IniRead::Unreadable;
    std::optional<std::string> text = IniText(std::move(bytes));
    if (!text) return IniRead::Unreadable;
    out = std::move(*text);
    return IniRead::Ok;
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

std::string VersionIn(std::string_view asi) {
    // The version stands in it as a text of its own, digits and dots between two zero bytes; every release
    // and build so far has exactly one such text.
    std::string version;
    for (std::size_t dot = asi.find('.'); dot != std::string_view::npos; dot = asi.find('.', dot + 1)) {
        const auto part = [&](std::size_t i) { return i < asi.size() && ((asi[i] >= '0' && asi[i] <= '9') || asi[i] == '.'); };
        std::size_t from = dot, to = dot + 1;
        while (from > 0 && part(from - 1)) --from;
        while (part(to)) ++to;
        if (from == 0 || to >= asi.size() || asi[from - 1] != '\0' || asi[to] != '\0' || to - from > 12) continue;
        const std::string text(asi.substr(from, to - from));
        if (text == version || !update::Newer(text, "0")) continue;
        if (!version.empty()) return {};
        version = text;
    }
    return version;
}

Status Inspect(const fs::path& game, const Pins& pins) {
    Status s;
    s.installed = Exists(game / Name(L".asi")) && Exists(game / pins.loader.name);
    std::string text;
    // The mod itself cannot be wrong about it; version.txt is missing before v0.05.
    if (s.installed && ReadFile(game / Name(L".asi"), text)) s.version = VersionIn(text);
    if (s.installed && s.version.empty() && ReadFile(game / kStem / L"version.txt", text)) {
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
        s.version = text;
    }
    const fs::path ddraw = game / L"DDraw.dll";
    s.dgVoodoo = Exists(ddraw);
    for (const PinnedFile& f : pins.dgVoodoo) {
        if (s.dgVoodoo && f.name == "DDraw.dll") s.dgVoodooOurs = IsOurs(f, Hash(ddraw));
    }
    for (const std::string& name : InstalledDgVoodoo(game)) {
        for (const PinnedFile& f : pins.dgVoodoo) {
            if (f.name != name || f.keepExisting || s.dgVoodooOld) continue;
            const std::string hash = Hash(game / f.name);
            s.dgVoodooOld = hash != f.sha256 && IsOurs(f, hash);
        }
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
            if (it.depth() == 0 && (relative.filename() == L"logs" || relative.filename() == L"update")) it.disable_recursion_pending();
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
    std::string old, oldDefault, data;
    const IniRead oldIni = ReadIni(game / ini, old);
    if (!inPlace && oldIni == IniRead::Unreadable) return Failed(Outcome::IniUnreadable, ini.native());

    RemoveLeftovers(game, pins);
    std::vector<Copy> files;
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
        ReadFile(game / untouched, oldDefault);
        files.push_back({game / untouched, ours});
        files.push_back({game / ini, oldIni == IniRead::Ok ? MergeIni(ours, old, oldDefault) : *from.Find(ini)});
        if (ReadFile(game / ini, data) && data != files.back().data) files.push_back({game / Name(L".ini.old"), data});
    } else {
        // Unpacked here: everything is there, unless it was uninstalled since this program started.
        for (const auto& [relative, content] : from.files) {
            if (!content.empty() && relative != ini && !Exists(game / relative)) files.push_back({game / relative, content});
        }
        if (oldIni == IniRead::Missing) files.push_back({game / ini, from.Find(untouched) ? *from.Find(untouched) : *from.Find(ini)});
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
    // The mod itself last: as long as the old one is there, the program offers the update again.
    std::stable_partition(files.begin(), files.end(), [&](const Copy& f) { return f.target.filename() != asi; });
    const bool skipped = result.dgVoodooSkipped;
    result = WriteAll(std::move(files), options.patience);
    result.dgVoodooSkipped = skipped;
    return result;
}

Result Uninstall(const fs::path& game, const fs::path& self, const Pins& pins, unsigned patience) {
    if (!IsGameFolder(game)) return Failed(Outcome::NoGame);
    if (GameRuns(game)) return Failed(Outcome::GameRunning);
    Result result;
    std::error_code ec;
    const auto remove = [&](const fs::path& name) {
        if (!Exists(game / name)) return;
        const DWORD error = Patiently(patience, [&] {
            Unprotect(game / name);
            for (auto it = fs::recursive_directory_iterator(game / name, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) Unprotect(it->path());
            fs::remove_all(game / name, ec);
            SetLastError(static_cast<DWORD>(ec.value()));
            return !ec;
        });
        if (!error || result.outcome != Outcome::Ok) return;
        result = {Outcome::Partly, name.native()};
        result.reason = ReasonOf(error, true);
        result.error = error;
    };
    RemoveLeftovers(game, pins);
    // First what the marker names, because the marker lies in our folder.
    for (const std::string& name : InstalledDgVoodoo(game)) {
        for (const PinnedFile& f : pins.dgVoodoo) {
            if (f.name == name && (f.keepExisting || IsOurs(f, Hash(game / f.name)))) remove(f.name);
        }
    }
    if (IsOurs(pins.loader, Hash(game / pins.loader.name))) remove(pins.loader.name);
    for (const wchar_t* extension : {L".asi", L".ini", L".ini.old", L".log", L".prev.log", L"-Setup.cmd"}) remove(Name(extension));
    // A downloaded program that runs from RivellonRenewed\update cannot remove that folder.
    const fs::path updates = fs::path(kStem) / L"update";
    if (!self.empty() && SameFolder(self.parent_path(), game / updates)) {
        result.programStays = true;
        std::vector<fs::path> rest;
        for (const auto& entry : fs::directory_iterator(game / kStem, ec)) {
            if (entry.path().filename() != updates.filename()) rest.push_back(entry.path().lexically_relative(game));
        }
        for (const fs::path& name : rest) remove(name);
    } else {
        remove(kStem);
    }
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
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, game.c_str(), &startup, &process)) {
        if (GetLastError() != ERROR_ELEVATION_REQUIRED) return false;
        // Set to run as administrator: only the shell can ask for that.
        const fs::path file = game / L"div.exe";
        SHELLEXECUTEINFOW ask{sizeof(ask)};
        ask.fMask = SEE_MASK_FLAG_NO_UI;
        ask.lpFile = file.c_str();
        ask.lpDirectory = game.c_str();
        ask.nShow = SW_SHOWNORMAL;
        return ShellExecuteExW(&ask) != FALSE;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

}  // namespace ddmod::setup
