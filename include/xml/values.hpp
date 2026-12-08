#pragma once
#include "xml/errors.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace xml
{
// Положение в исходном потоке.
struct Position
{
    long long byte = 0;
    std::uint64_t line = 1;
    std::uint64_t column = 1;

    std::string label() const
    {
        return std::to_string(line) + ":" + std::to_string(column);
    }

    bool precedes(const Position &other) const
    {
        return byte < other.byte;
    }
};

// Место появления объекта.
struct SourceMark
{
    std::string file = "<stream>";
    Position start{};
    std::uint64_t bytes = 0;

    std::string describe() const
    {
        return file + ":" + start.label();
    }

    bool contains(long long offset) const
    {
        return offset >= start.byte && static_cast<std::uint64_t>(offset - start.byte) < bytes;
    }
};

// Бюджет разбора.
struct Limits
{
    std::size_t depth = 128;
    std::size_t nodes = 100000;
    std::size_t bytes = 8388608;
    std::size_t attributes = 256;

    void checkDepth(std::size_t level) const
    {
        if (level > depth)
            throw DepthError("Превышена глубина дерева");
    }

    void checkAttributes(std::size_t count) const
    {
        if (count > attributes)
            throw LimitError("Слишком много атрибутов");
    }
};

// Учёт ресурсов одного чтения.
struct InputBudget
{
    Limits limits{};
    std::size_t bytesRead = 0;
    std::size_t nodesBuilt = 0;

    void consume(std::size_t count)
    {
        if (count > limits.bytes - bytesRead)
            throw LimitError("Слишком большой документ");

        bytesRead += count;
    }

    void reserveNode()
    {
        if (nodesBuilt >= limits.nodes)
            throw LimitError("Слишком много узлов");
        
        ++nodesBuilt;
    }
};

// Лексическое имя XML.
struct QualifiedName
{
    std::string spelling;

    std::string prefix() const
    {
        auto pos = spelling.find(':');
        return pos == std::string::npos ? "" : spelling.substr(0, pos);
    }

    std::string local() const
    {
        auto pos = spelling.find(':');
        return pos == std::string::npos ? spelling : spelling.substr(pos + 1);
    }

    bool isNamespaceDeclaration() const
    {
        return spelling == "xmlns" || prefix() == "xmlns";
    }
};

// Правила XML-пробелов.
struct Whitespace
{
    std::string characters = " \t\r\n";

    bool blank(const std::string &value) const
    {
        return value.find_first_not_of(characters) == std::string::npos;
    }

    std::string trim(const std::string &value) const
    {
        auto first = value.find_first_not_of(characters);

        if (first == std::string::npos)
            return {};
        
        return value.substr(first, value.find_last_not_of(characters) - first + 1);
    }
};

// Атрибут открывающего тега.
struct Attribute
{
    QualifiedName name;
    std::string value;
    SourceMark origin;

    bool declaresPrefix(const std::string &prefix) const
    {
        return name.spelling == (prefix.empty() ? "xmlns" : "xmlns:" + prefix);
    }
    bool preservesSpace() const
    {
        return name.spelling == "xml:space" && value == "preserve";
    }
};

// Упорядоченный набор атрибутов.
struct AttributeList
{
    std::vector<Attribute> entries;

    const Attribute *find(const std::string &name) const
    {
        for (const auto &entry : entries)
        {
            if (entry.name.spelling == name)
                return &entry;
        }

        return nullptr;
    }

    void insert(Attribute attribute)
    {
        if (find(attribute.name.spelling))
            throw AttributeError("Повторный атрибут: " + attribute.name.spelling);
        
        entries.push_back(std::move(attribute));
    }

    bool preserve(bool inherited) const
    {
        auto a = find("xml:space");
        return a ? a->preservesSpace() : inherited;
    }
};

// Декларация входного документа.
struct Declaration
{
    std::string version = "1.0";
    std::string encoding;
    int standalone = -1;
    SourceMark origin{};

    void validate() const
    {
        if (version != "1.0")
            throw DeclarationError("Поддерживается версия XML 1.0");
    }

    std::string serialize() const
    {
        std::string result = "<?xml version=\"1.0\" encoding=\"UTF-8\"";
        
        if (standalone >= 0)
            result += standalone ? " standalone=\"yes\"" : " standalone=\"no\"";
        
        return result + "?>";
    }
};

// Экранирование значений для записи.
struct Escaper
{
    char quote = '"';

    std::string encode(const std::string &value, bool attribute) const
    {
        std::string out;
        for (char c : value)
        {
            if (c == '&')
                out += "&amp;";
            else if (c == '<')
                out += "&lt;";
            else if (c == '>')
                out += "&gt;";
            else if (attribute && c == quote)
                out += quote == '"' ? "&quot;" : "&apos;";
            else if (c == '\r')
                out += "&#13;";
            else if (attribute && c == '\n')
                out += "&#10;";
            else if (attribute && c == '\t')
                out += "&#9;";
            else
                out += c;
        }

        return out;
    }

    std::string assignment(const Attribute &a) const
    {
        return a.name.spelling + "=" + quote + encode(a.value, true) + quote;
    }
};
}