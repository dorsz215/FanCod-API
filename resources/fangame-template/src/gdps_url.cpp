#include "fancod/gdps_url.hpp"

namespace fancod::runtime {

std::optional<std::string> normalizeGdpsUrl(std::string_view value) {
    auto const first = value.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return std::nullopt;
    auto const last = value.find_last_not_of(" \t\r\n");
    auto url = std::string(value.substr(first, last - first + 1));

    auto const schemeEnd = url.find("://");
    if (schemeEnd == std::string::npos) return std::nullopt;
    auto const scheme = url.substr(0, schemeEnd);
    if (scheme != "http" && scheme != "https") return std::nullopt;

    auto const authorityStart = schemeEnd + 3;
    auto const authorityEnd = url.find_first_of("/?#", authorityStart);
    auto const authority = url.substr(
        authorityStart,
        authorityEnd == std::string::npos ? std::string::npos : authorityEnd - authorityStart
    );
    if (authority.empty() || authority.find('@') != std::string::npos ||
        url.find_first_of(" \t\r\n?#") != std::string::npos) {
        return std::nullopt;
    }

    if (url.back() != '/') url.push_back('/');
    return url;
}

} // namespace fancod::runtime
