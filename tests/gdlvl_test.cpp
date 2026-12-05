#include "fancod/gdlvl.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

template <class Function>
void requireParseError(Function&& function, std::string_view message) {
    try {
        function();
    }
    catch (fancod::gdlvl::ParseError const&) {
        return;
    }
    throw std::runtime_error(std::string(message));
}

std::string xmlFor(std::string_view count = "2") {
    return
        "<?xml version=\"1.0\"?><plist version=\"1.0\" gjver=\"2.0\"><dict>"
        "<k>k2</k><s>Fish &amp; Chips &#x1F41F;</s>"
        "<k>k4</k><s>inner-data</s>"
        "<k>k48</k><i>" + std::string(count) + "</i>"
        "<k>kI6</k><d><k>0</k><s>0</s></d>"
        "</dict></plist>";
}

fancod::gdlvl::Level loadWith(std::string const& xml, std::string const& levelData) {
    std::vector<std::string> calls;
    auto decode = [&](std::string_view value) -> std::string {
        calls.emplace_back(value);
        if (value == "outer-data") return xml;
        if (value == "inner-data") return levelData;
        throw std::runtime_error("unexpected encoded data");
    };

    auto level = fancod::gdlvl::load("outer-data", decode);
    require(calls == std::vector<std::string>{"outer-data", "inner-data"},
            "decoder must be called for outer and nested payloads");
    return level;
}

void parsesNestedPayloadAndPreservesRawPlist() {
    auto const level = loadWith(
        xmlFor(),
        "kS38,|,kA13,0;1,8,2,90,3,15,57,1.2;1,901,2,120,3,20;"
    );

    require(level.name == "Fish & Chips \xF0\x9F\x90\x9F", "plist entities should be decoded");
    require(level.headerTokens.size() == 4, "header tokens should be split by commas");
    require(level.headerTokens[0] == "kS38" && level.headerTokens[1] == "|",
            "header tokens should retain their source values");
    require(level.objects.size() == 2, "both objects should be read");
    require(level.objects[0].properties.size() == 4, "object properties should be retained");
    require(level.objects[1].properties[0].key == "1" &&
            level.objects[1].properties[0].value == "901",
            "object ID should remain available as a raw property");
    require(level.declaredObjectCount && *level.declaredObjectCount == 2,
            "k48 should be exposed as the declared object count");
    require(level.plistXml.find("<k>kI6</k>") != std::string::npos,
            "the original plist should be retained, including nested unknown fields");
}

void acceptsMissingOptionalCount() {
    const std::string xml =
        "<plist><dict><k>k4</k><s>inner-data</s></dict></plist>";
    auto const level = loadWith(xml, ";1,8,2,0,3,0;");
    require(!level.declaredObjectCount, "k48 should remain optional");
    require(level.objects.size() == 1, "level object should be parsed without k48");
}

void rejectsCountMismatchAndMalformedObjects() {
    requireParseError(
        [] { loadWith(xmlFor("1"), ";1,8,2,0,3,0;1,8,2,1,3,1;"); },
        "mismatched k48 should fail"
    );
    requireParseError(
        [] { loadWith(xmlFor("1"), ";1,8,2,0;"); },
        "objects missing y should fail"
    );
    requireParseError(
        [] { loadWith(xmlFor("1"), ";1,8,2,0,3;"); },
        "odd object key/value lists should fail"
    );
}

void rejectsMalformedPlistAndMissingLevelData() {
    requireParseError(
        [] { loadWith("<plist><dict><k>k4</k><s>inner-data</dict></plist>", ";"); },
        "mismatched XML tags should fail"
    );
    requireParseError(
        [] { loadWith("<plist><dict><k>k2</k><s>name</s></dict></plist>", ";"); },
        "missing k4 should fail"
    );
}

void rejectsMissingDecoderAndEmptyInput() {
    requireParseError(
        [] { fancod::gdlvl::load("", [](std::string_view) { return std::string{}; }); },
        "empty file should fail"
    );
    requireParseError(
        [] { fancod::gdlvl::load("encoded", {}); },
        "missing decoder should fail"
    );
}

std::string readFile(char const* path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error(std::string("could not read fixture: ") + path);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void parsesDecodedFixture(char const* plistPath, char const* levelDataPath) {
    auto const xml = readFile(plistPath);
    auto const levelData = readFile(levelDataPath);
    int decodeCalls = 0;
    auto decode = [&](std::string_view) {
        return decodeCalls++ == 0 ? xml : levelData;
    };
    auto const level = fancod::gdlvl::load("fixture", decode);
    require(decodeCalls == 2, "both encoded layers should be requested");
    require(level.name == "fly and die", "supplied fixture name should parse");
    require(level.objects.size() == 15, "all supplied fixture objects should parse");
    require(level.declaredObjectCount && *level.declaredObjectCount == 15,
            "supplied fixture k48 should match its objects");
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 4 && std::string_view(argv[1]) == "--decoded-fixture") {
            parsesDecodedFixture(argv[2], argv[3]);
            std::cout << "decoded gdlvl fixture passed\n";
            return 0;
        }
        if (argc != 1) {
            std::cerr << "usage: gdlvl_test [--decoded-fixture plist.xml level-data.txt]\n";
            return 2;
        }
        parsesNestedPayloadAndPreservesRawPlist();
        acceptsMissingOptionalCount();
        rejectsCountMismatchAndMalformedObjects();
        rejectsMalformedPlistAndMissingLevelData();
        rejectsMissingDecoderAndEmptyInput();
    }
    catch (std::exception const& error) {
        std::cerr << "gdlvl tests failed: " << error.what() << '\n';
        return 1;
    }
    std::cout << "gdlvl tests passed\n";
    return 0;
}
