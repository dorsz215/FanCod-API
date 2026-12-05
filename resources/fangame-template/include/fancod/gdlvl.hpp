#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace fancod::gdlvl {

struct Property {
    std::string key;
    std::string value;
};

struct Object {
    std::vector<Property> properties;
};

struct Level {
    std::string name;
    std::string plistXml;
    std::string encodedLevelData;
    std::vector<std::string> headerTokens;
    std::vector<Object> objects;
    std::optional<std::size_t> declaredObjectCount;
};

class ParseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Decodes one base64url(gzip(payload)) layer. load() invokes it for both the
// outer file and the nested k4 level-data field.
using GzipBase64UrlDecoder = std::function<std::string(std::string_view)>;

Level load(std::string_view fileText, GzipBase64UrlDecoder const& decode);

} // namespace fancod::gdlvl
