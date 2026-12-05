#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace fancod::runtime {

std::optional<std::string> normalizeGdpsUrl(std::string_view value);

} // namespace fancod::runtime
