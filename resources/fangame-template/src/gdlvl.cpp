#include "fancod/gdlvl.hpp"

#include <charconv>
#include <cstdint>
#include <string>
#include <utility>

namespace fancod::gdlvl {
namespace {

struct XmlNode {
    std::string name;
    std::string text;
    std::vector<XmlNode> children;
};

struct PlistField {
    std::string key;
    std::string value;
    std::string valueType;
};

void appendUtf8(std::string& out, std::uint32_t codepoint) {
    if (codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff)) {
        throw ParseError("plist XML contains an invalid character reference");
    }

    if (codepoint <= 0x7f) {
        out.push_back(static_cast<char>(codepoint));
    }
    else if (codepoint <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
    else if (codepoint <= 0xffff) {
        out.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
    else {
        out.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
}

std::string decodeEntities(std::string_view text) {
    std::string result;
    result.reserve(text.size());

    for (std::size_t i = 0; i < text.size();) {
        if (text[i] != '&') {
            result.push_back(text[i++]);
            continue;
        }

        const auto end = text.find(';', i + 1);
        if (end == std::string_view::npos) {
            throw ParseError("plist XML contains an unterminated entity");
        }
        const auto entity = text.substr(i + 1, end - i - 1);
        if (entity == "amp") result.push_back('&');
        else if (entity == "lt") result.push_back('<');
        else if (entity == "gt") result.push_back('>');
        else if (entity == "quot") result.push_back('"');
        else if (entity == "apos") result.push_back('\'');
        else if (!entity.empty() && entity.front() == '#') {
            auto digits = entity.substr(1);
            int base = 10;
            if (!digits.empty() && (digits.front() == 'x' || digits.front() == 'X')) {
                digits.remove_prefix(1);
                base = 16;
            }
            if (digits.empty()) {
                throw ParseError("plist XML contains an empty character reference");
            }
            std::uint32_t codepoint = 0;
            auto const parsed = std::from_chars(digits.data(), digits.data() + digits.size(), codepoint, base);
            if (parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size()) {
                throw ParseError("plist XML contains an invalid character reference");
            }
            appendUtf8(result, codepoint);
        }
        else {
            throw ParseError("plist XML contains an unsupported entity");
        }
        i = end + 1;
    }

    return result;
}

class XmlParser {
public:
    explicit XmlParser(std::string_view input) : m_input(input) {}

    XmlNode parse() {
        skipMisc();
        auto root = parseElement();
        skipMisc();
        if (m_pos != m_input.size()) {
            fail("unexpected content after root element");
        }
        return root;
    }

private:
    std::string_view m_input;
    std::size_t m_pos = 0;

    [[noreturn]] void fail(std::string_view message) const {
        throw ParseError("plist XML at byte " + std::to_string(m_pos) + ": " + std::string(message));
    }

    bool startsWith(std::string_view value) const {
        return m_input.substr(m_pos, value.size()) == value;
    }

    void skipWhitespace() {
        while (m_pos < m_input.size() &&
               (m_input[m_pos] == ' ' || m_input[m_pos] == '\t' ||
                m_input[m_pos] == '\r' || m_input[m_pos] == '\n')) {
            ++m_pos;
        }
    }

    void skipMisc() {
        for (;;) {
            skipWhitespace();
            if (startsWith("<?")) {
                auto const end = m_input.find("?>", m_pos + 2);
                if (end == std::string_view::npos) fail("unterminated processing instruction");
                m_pos = end + 2;
            }
            else if (startsWith("<!--")) {
                auto const end = m_input.find("-->", m_pos + 4);
                if (end == std::string_view::npos) fail("unterminated comment");
                m_pos = end + 3;
            }
            else {
                return;
            }
        }
    }

    std::string parseName() {
        auto const start = m_pos;
        while (m_pos < m_input.size()) {
            const char c = m_input[m_pos];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '_' || c == '-' || c == ':') {
                ++m_pos;
            }
            else {
                break;
            }
        }
        if (start == m_pos) fail("expected an element name");
        return std::string(m_input.substr(start, m_pos - start));
    }

    void skipAttributes() {
        char quote = '\0';
        while (m_pos < m_input.size()) {
            const char c = m_input[m_pos++];
            if (quote != '\0') {
                if (c == quote) quote = '\0';
            }
            else if (c == '"' || c == '\'') {
                quote = c;
            }
            else if (c == '>') {
                return;
            }
        }
        fail("unterminated start tag");
    }

    XmlNode parseElement() {
        if (m_pos >= m_input.size() || m_input[m_pos] != '<' || startsWith("</")) {
            fail("expected a start tag");
        }
        ++m_pos;
        XmlNode node;
        node.name = parseName();

        bool selfClosing = false;
        while (m_pos < m_input.size()) {
            skipWhitespace();
            if (startsWith("/>")) {
                m_pos += 2;
                selfClosing = true;
                break;
            }
            if (startsWith(">")) {
                ++m_pos;
                break;
            }
            skipAttributes();
            break;
        }
        if (selfClosing) return node;

        for (;;) {
            if (m_pos >= m_input.size()) fail("unterminated element");
            if (startsWith("</")) {
                m_pos += 2;
                const auto closingName = parseName();
                skipWhitespace();
                if (!startsWith(">")) fail("malformed closing tag");
                ++m_pos;
                if (closingName != node.name) fail("mismatched closing tag");
                return node;
            }
            if (startsWith("<!--")) {
                skipMisc();
                continue;
            }
            if (startsWith("<![CDATA[")) {
                auto const end = m_input.find("]]>", m_pos + 9);
                if (end == std::string_view::npos) fail("unterminated CDATA section");
                node.text.append(m_input.substr(m_pos + 9, end - m_pos - 9));
                m_pos = end + 3;
                continue;
            }
            if (m_input[m_pos] == '<') {
                node.children.push_back(parseElement());
                continue;
            }

            auto const end = m_input.find('<', m_pos);
            if (end == std::string_view::npos) fail("unterminated text node");
            node.text += decodeEntities(m_input.substr(m_pos, end - m_pos));
            m_pos = end;
        }
    }
};

std::string trim(std::string_view text) {
    auto isWhitespace = [](char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    std::size_t begin = 0;
    while (begin < text.size() && isWhitespace(text[begin])) ++begin;
    std::size_t end = text.size();
    while (end > begin && isWhitespace(text[end - 1])) --end;
    return std::string(text.substr(begin, end - begin));
}

std::vector<PlistField> readDictionary(XmlNode const& dict) {
    if (dict.name != "dict") {
        throw ParseError("plist root must contain a dictionary");
    }
    if (dict.children.size() % 2 != 0) {
        throw ParseError("plist dictionary has an unmatched key");
    }

    std::vector<PlistField> fields;
    fields.reserve(dict.children.size() / 2);
    for (std::size_t i = 0; i < dict.children.size(); i += 2) {
        auto const& key = dict.children[i];
        auto const& value = dict.children[i + 1];
        if (key.name != "k" && key.name != "key") {
            throw ParseError("plist dictionary entry does not start with a key");
        }
        if (value.children.empty()) {
            fields.push_back({key.text, value.text, value.name});
        }
    }
    return fields;
}

PlistField const& requiredField(std::vector<PlistField> const& fields, std::string_view key) {
    for (auto const& field : fields) {
        if (field.key == key) return field;
    }
    throw ParseError("required plist field is missing: " + std::string(key));
}

std::optional<std::size_t> readCount(std::vector<PlistField> const& fields) {
    for (auto const& field : fields) {
        if (field.key != "k48") continue;
        auto const value = trim(field.value);
        std::size_t count = 0;
        auto const parsed = std::from_chars(value.data(), value.data() + value.size(), count);
        if (value.empty() || parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) {
            throw ParseError("plist field k48 is not a valid object count");
        }
        return count;
    }
    return std::nullopt;
}

std::vector<std::string> split(std::string_view value, char delimiter) {
    std::vector<std::string> parts;
    std::size_t begin = 0;
    for (;;) {
        auto const end = value.find(delimiter, begin);
        if (end == std::string_view::npos) {
            parts.emplace_back(value.substr(begin));
            return parts;
        }
        parts.emplace_back(value.substr(begin, end - begin));
        begin = end + 1;
    }
}

Object parseObject(std::string_view encoded) {
    auto const parts = split(encoded, ',');
    if (parts.size() < 6 || parts.size() % 2 != 0) {
        throw ParseError("level object must contain complete key/value pairs for id, x, and y");
    }

    Object object;
    object.properties.reserve(parts.size() / 2);
    bool hasId = false;
    bool hasX = false;
    bool hasY = false;
    for (std::size_t i = 0; i < parts.size(); i += 2) {
        if (parts[i].empty()) throw ParseError("level object contains an empty property key");
        hasId = hasId || parts[i] == "1";
        hasX = hasX || parts[i] == "2";
        hasY = hasY || parts[i] == "3";
        object.properties.push_back({parts[i], parts[i + 1]});
    }
    if (!hasId || !hasX || !hasY) {
        throw ParseError("level object is missing id, x, or y");
    }
    return object;
}

} // namespace

Level load(std::string_view fileText, GzipBase64UrlDecoder const& decode) {
    if (fileText.empty()) throw ParseError("gdlvl file is empty");
    if (!decode) throw ParseError("a base64url/gzip decoder is required");

    auto const xml = decode(fileText);
    auto const root = XmlParser(xml).parse();
    if (root.name != "plist" || root.children.size() != 1) {
        throw ParseError("outer plist must contain exactly one root value");
    }
    auto const fields = readDictionary(root.children.front());
    auto const& encodedLevelData = requiredField(fields, "k4");
    if (encodedLevelData.valueType != "s" && encodedLevelData.valueType != "string") {
        throw ParseError("plist field k4 must be a string");
    }

    Level level;
    level.plistXml = xml;
    level.encodedLevelData = trim(encodedLevelData.value);
    level.name = "";
    for (auto const& field : fields) {
        if (field.key == "k2") {
            level.name = field.value;
            break;
        }
    }
    level.declaredObjectCount = readCount(fields);

    auto const levelData = decode(level.encodedLevelData);
    auto const sections = split(levelData, ';');
    if (sections.empty()) throw ParseError("k4 level data is empty");

    level.headerTokens = split(sections.front(), ',');
    for (std::size_t i = 1; i < sections.size(); ++i) {
        if (sections[i].empty()) continue;
        level.objects.push_back(parseObject(sections[i]));
    }

    if (level.declaredObjectCount && *level.declaredObjectCount != level.objects.size()) {
        throw ParseError("k48 object count does not match the number of decoded objects");
    }
    return level;
}

} // namespace fancod::gdlvl
