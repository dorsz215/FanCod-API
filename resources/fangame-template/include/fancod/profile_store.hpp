#pragma once

#include <Geode/Result.hpp>
#include <asp/fs/Path.hpp>
#include <matjson.hpp>

#include <string>
#include <string_view>

namespace fancod::runtime {

class ProfileStore {
public:
    static geode::Result<ProfileStore> open(std::string_view profileId);

    geode::Result<matjson::Value> read() const;
    geode::Result<> write(matjson::Value const& data) const;
    asp::fs::Path const& path() const;

private:
    explicit ProfileStore(asp::fs::Path path);
    asp::fs::Path m_path;
};

} // namespace fancod::runtime
