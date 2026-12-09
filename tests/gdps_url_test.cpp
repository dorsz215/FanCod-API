#include "fancod/gdps_url.hpp"

#include <cstdlib>
#include <iostream>

namespace {

void require(bool condition, char const* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

} // namespace

int main() {
    using fancod::runtime::normalizeGdpsUrl;

    require(!normalizeGdpsUrl("").has_value(), "blank GDPS address must stay unset");
    require(!normalizeGdpsUrl(" \t\r\n").has_value(), "whitespace GDPS address must stay unset");
    require(!normalizeGdpsUrl("ftp://server.example").has_value(), "unsupported scheme must be rejected");
    require(!normalizeGdpsUrl("https://user:pass@server.example").has_value(), "credentials in URL must be rejected");
    require(!normalizeGdpsUrl("https://server.example/?secret=value").has_value(), "query strings must be rejected");

    auto const https = normalizeGdpsUrl("  https://server.example/gdps  ");
    require(https && *https == "https://server.example/gdps/", "valid HTTPS URL should be normalized");
    auto const http = normalizeGdpsUrl("http://localhost:8080/");
    require(http && *http == "http://localhost:8080/", "valid local HTTP URL should be preserved");

    return 0;
}
