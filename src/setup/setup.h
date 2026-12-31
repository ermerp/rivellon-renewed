#pragma once

#include <filesystem>
#include <map>
#include <span>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Finds the game and puts the mod into its folder or takes it out again. Files of others are never
// changed: a file counts as ours only by its name in our own folder or by its SHA-256.
namespace ddmod::setup {

enum class Store { Other, Steam, Gog };

struct Game {
    std::filesystem::path dir;
    Store store = Store::Other;
};

bool IsGameFolder(const std::filesystem::path& dir);
Store StoreOf(const std::filesystem::path& dir);

// Installed copies of the game: Steam's libraries, then GOG's list of games.
std::vector<Game> FindGames();
// The library folders of steamapps\libraryfolders.vdf and the folder name of appmanifest_214170.acf.
std::vector<std::string> SteamLibraries(std::string_view vdf);
std::string SteamInstallDir(std::string_view manifest);

// True under Wine or Proton (Steam Deck): Direct3D works there without dgVoodoo2, which crashes.
bool OnWine();

// div.exe of this folder is running (of any folder if Windows does not tell which).
bool GameRuns(const std::filesystem::path& game);

// A file shipped by us under a name that others use too, with the SHA-256 of this release and of
// earlier ones (upper-case hex).
struct PinnedFile {
    std::string name;
    std::string sha256;
    std::vector<std::string> earlier;
    bool keepExisting = false;  // a file already in the game folder stays, whatever it holds
};
struct Pins {
    PinnedFile loader;                 // winmm.dll, Ultimate ASI Loader
    std::vector<PinnedFile> dgVoodoo;  // from RivellonRenewed\dgvoodoo2
};
const Pins& ReleasePins();

struct Status {
    bool installed = false;    // mod and loader are there
    std::string version;       // of the installed mod, empty if unknown (before v0.05)
    bool dgVoodoo = false;     // a DDraw.dll is there, ours or another program's
    bool dgVoodooOurs = false;
};
Status Inspect(const std::filesystem::path& game, const Pins& pins = ReleasePins());

enum class Outcome {
    Ok,
    NoGame,          // no div.exe
    GameRunning,
    PackageBroken,   // `detail`: a file of the download that is missing or damaged
    ForeignLoader,   // `detail`: winmm.dll belongs to another program
    CannotWrite,     // `detail`: the file; nothing was changed
    Partly,          // `detail`: the file that could not be replaced or removed
};
struct Result {
    Outcome outcome = Outcome::Ok;
    std::wstring detail;
    bool dgVoodooSkipped = false;  // another program's DirectX files are there and stay
    bool programStays = false;     // the running RivellonRenewed.exe cannot remove itself
    std::vector<std::wstring> saveCopies;  // savegames-backup-v* that stay after uninstalling
};

// The files of a download, by their path in the game folder.
struct Package {
    Package() = default;
    Package(const std::filesystem::path& unpacked);  // the unpacked zip, or a game folder with the mod
    // One block of bytes, as RivellonRenewed.exe carries it; an empty package if it is damaged.
    static Package FromBytes(std::span<const std::uint8_t> bytes);
    std::string ToBytes() const;

    const std::string* Find(const std::filesystem::path& relative) const;
    std::map<std::filesystem::path, std::string> files;
    std::filesystem::path folder;  // where they were read, empty if they came as bytes
};

struct Options {
    Package package;
    std::filesystem::path game;  // may be the package's folder
    std::string version;
    bool dgVoodoo = true;
    std::filesystem::path program;  // the running RivellonRenewed.exe: goes along if the package has none
};
Result Install(const Options& options, const Pins& pins = ReleasePins());
Result Uninstall(const std::filesystem::path& game, const std::filesystem::path& self, const Pins& pins = ReleasePins());

// Starts the game, through Steam if it lies in a Steam library.
bool Play(const std::filesystem::path& game);

bool ReadFile(const std::filesystem::path& file, std::string& out);
bool WriteFile(const std::filesystem::path& file, std::string_view data);  // whole or not at all

// "0.10" is newer than "v0.9"; false for anything that is not a version.
bool Newer(std::string_view candidate, std::string_view than);

}  // namespace ddmod::setup
