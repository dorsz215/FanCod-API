#include "fancod/profile_store.hpp"

#include <Geode/loader/Mod.hpp>
#include <Geode/utils/file.hpp>

#include <filesystem>
#include <system_error>

namespace fancod::runtime {
namespace {

bool validProfileId(std::string_view id) {
    if (id.empty() || id.size() > 64 || id == "." || id == "..") return false;
    for (unsigned char ch : id) {
        const bool valid =
            (ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.';
        if (!valid) return false;
    }
    return true;
}

} // namespace

ProfileStore::ProfileStore(asp::fs::Path path) : m_path(std::move(path)) {}

geode::Result<ProfileStore> ProfileStore::open(std::string_view profileId) {
    if (!validProfileId(profileId)) {
        return geode::Err("profile ID must be 1-64 ASCII letters, numbers, dots, underscores, or hyphens");
    }
    if (!geode::Mod::get()) {
        return geode::Err("FanCod API is not running inside a Geode mod");
    }

    auto directory = geode::Mod::get()->getSaveDir() / "profiles" / std::string(profileId);
    GEODE_UNWRAP(geode::utils::file::createDirectoryAll(directory));
    auto dataPath = directory / "save.json";

    std::error_code error;
    const bool exists = std::filesystem::exists(dataPath.string(), error);
    if (error) {
        return geode::Err("could not inspect profile save file: " + error.message());
    }
    if (!exists) {
        GEODE_UNWRAP(geode::utils::file::writeStringSafe(dataPath, "{}"));
    }
    else {
        GEODE_UNWRAP_INTO(auto savedData, geode::utils::file::readJson(dataPath));
        if (!savedData.isObject()) {
            return geode::Err("profile save file must contain a JSON object");
        }
    }

    return geode::Ok(ProfileStore(std::move(dataPath)));
}

geode::Result<matjson::Value> ProfileStore::read() const {
    GEODE_UNWRAP_INTO(auto data, geode::utils::file::readJson(m_path));
    if (!data.isObject()) {
        return geode::Err("profile save file must contain a JSON object");
    }
    return geode::Ok(std::move(data));
}

geode::Result<> ProfileStore::write(matjson::Value const& data) const {
    if (!data.isObject()) {
        return geode::Err("profile data must be a JSON object");
    }
    GEODE_UNWRAP(geode::utils::file::writeStringSafe(m_path, data.dump()));
    return geode::Ok();
}

asp::fs::Path const& ProfileStore::path() const {
    return m_path;
}

} // namespace fancod::runtime
