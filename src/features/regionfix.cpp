#include "features/regionfix.h"

#include <cstring>
#include <exception>
#include <optional>
#include <string>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/tempcopy.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

// The file: a line with NUL, the kind of regions (length, text), their number; then for each region 16
// bytes, name (length, text), a mark, the number of corners, and the corners.
constexpr std::string_view kMagic{"Divinity RegionsV1.0\0", 21};
constexpr std::string_view kKind{"StoryV1.0\0", 10};
constexpr std::string_view kRegion{"Thief_House_Main_Region\0", 24};
constexpr std::size_t kCornerSize = 24;  // x and y as double, 8 bytes without meaning in the file
constexpr std::uint32_t kCornersExpected = 12;

struct Corner {
    double x, y;
    bool operator==(const Corner&) const = default;
};
// The two corners on the hill, by which the faulty region is recognized.
constexpr Corner kOnHill[] = {{8675, 30781}, {8599, 30311}};

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data) : data_(data) {}
    std::size_t At() const { return at_; }
    bool Skip(std::size_t size) {
        if (size > data_.size() - at_) return false;
        at_ += size;
        return true;
    }
    bool Number(std::uint32_t& value) {
        if (!Skip(4)) return false;
        std::memcpy(&value, data_.data() + at_ - 4, 4);
        return true;
    }
    bool Text(std::size_t size, std::string_view& text) {
        if (!Skip(size)) return false;
        text = {reinterpret_cast<const char*>(data_.data()) + at_ - size, size};
        return true;
    }

private:
    std::span<const std::uint8_t> data_;
    std::size_t at_ = 0;
};

using ReadFn = void(__thiscall*)(void* regions, const char* path);
ReadFn g_read = nullptr;
const std::wstring kPrefix = std::wstring(paths::kFileStem) + L"-regions-";
constexpr std::string_view kFile = "region.000";

bool IsStoryRegions(const char* path) {
    const std::string_view name = path ? path : "";
    return name.size() >= kFile.size() && _stricmp(name.data() + name.size() - kFile.size(), kFile.data()) == 0;
}

void __fastcall ReadDetour(void* regions, void* /*edx*/, const char* path) {
    std::optional<tempcopy::Copy> copy;
    try {
        if (IsStoryRegions(path)) {
            const RegionResult result = FixRegions(tempcopy::ReadAll(path));
            const std::string name = tempcopy::ForLog(path);
            if (result.state == RegionState::Fixed) {
                copy.emplace(kPrefix, result.data);
                if (copy->GamePath()) log::Info("Regions {}: fixed: Timmy", name);
                else log::Warn("Regions: no temporary copy possible - read without fixes");
            } else {
                log::Warn("Regions {}: {} - read without fixes", name,
                          result.state == RegionState::Unknown ? "Timmy's region is not as expected" : "not readable");
            }
        }
    } catch (const std::exception&) {
        copy.reset();
        log::Warn("Regions: error in the mod - read without fixes");
    }
    g_read(regions, copy && copy->GamePath() ? copy->GamePath() : path);
}

}  // namespace

RegionResult FixRegions(std::span<const std::uint8_t> data) {
    RegionResult result;
    Reader in(data);
    std::string_view text;
    std::uint32_t size = 0, regions = 0;
    if (!in.Text(kMagic.size(), text) || text != kMagic || !in.Number(size) || !in.Text(size, text) || text != kKind ||
        !in.Number(regions)) {
        return result;
    }
    std::size_t count = 0, corners = 0;  // places of the region looked for
    std::uint32_t found = 0, number = 0;
    for (std::uint32_t i = 0; i < regions; ++i) {
        std::uint32_t here = 0;
        if (!in.Skip(16) || !in.Number(size) || !in.Text(size, text) || !in.Skip(1) || !in.Number(here)) return result;
        const std::size_t first = in.At();
        if (here > data.size() / kCornerSize || !in.Skip(here * kCornerSize)) return result;
        if (text != kRegion) continue;
        ++found;
        number = here;
        count = first - 4;
        corners = first;
    }
    if (in.At() != data.size()) return result;
    result.state = RegionState::Unknown;
    if (found != 1 || number != kCornersExpected) return result;

    std::vector<std::uint8_t> kept(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(corners));
    std::uint32_t dropped = 0;
    for (std::uint32_t i = 0; i < number; ++i) {
        const auto bytes = data.subspan(corners + i * kCornerSize, kCornerSize);
        Corner corner{};
        std::memcpy(&corner, bytes.data(), sizeof(corner));
        if (corner == kOnHill[0] || corner == kOnHill[1]) ++dropped;
        else kept.insert(kept.end(), bytes.begin(), bytes.end());
    }
    if (dropped != std::size(kOnHill)) return result;
    number -= dropped;
    std::memcpy(kept.data() + count, &number, sizeof(number));
    const auto rest = data.subspan(corners + kCornersExpected * kCornerSize);
    kept.insert(kept.end(), rest.begin(), rest.end());
    result.state = RegionState::Fixed;
    result.data = std::move(kept);
    return result;
}

bool InstallRegionFixAt(void* readRegions) {
    return hooks::CreateRaw("ReadRegions", readRegions, reinterpret_cast<void*>(&ReadDetour),
                            reinterpret_cast<void**>(&g_read)) &&
           hooks::Enable("ReadRegions");
}

bool InstallRegionFix() {
    if (!config::GetBool("Fixes", "RegionTimmy", true)) {
        log::Info("Regions, Timmy: as in the original ([Fixes] RegionTimmy=0)");
        return false;
    }
    tempcopy::RemoveOld(kPrefix);
    const std::uintptr_t read = game::Resolve({"ReadRegions", kReadRegionsPattern, 0, kReadRegionsRva});
    if (!read || !InstallRegionFixAt(reinterpret_cast<void*>(read))) {
        log::Warn("Regions: game code not found - as in the original");
        return false;
    }
    log::Info("Regions: Timmy's scene no longer starts on the hill beside the house ([Fixes] RegionTimmy=1)");
    return true;
}

}  // namespace ddmod::features
