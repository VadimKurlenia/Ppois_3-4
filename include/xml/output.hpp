#pragma once
#include "xml/values.hpp"
#include <ostream>

namespace xml
{
// Представление текста в дереве.
struct Preview
{
    std::size_t maxBytes = 100;
    std::string omitted = "…";
    bool quote = true;

    std::string shorten(const std::string &s) const
    {
        if (s.size() <= maxBytes)
            return s;
        
        auto end = maxBytes;
        
        while (end && (static_cast<unsigned char>(s[end]) & 0xc0) == 0x80)
            --end;
        
        return s.substr(0, end) + omitted;
    }

    std::string format(const std::string &s) const
    {
        std::string out;
        
        for (char c : shorten(s))
        {
            if (c == '\n')
                out += "\\n";
            else if (c == '\r')
                out += "\\r";
            else if (c == '\t')
                out += "\\t";
            else
            {
                if (c == '"' || c == '\\')
                    out += '\\';
                
                out += c;
            }
        }

        return quote ? '"' + out + '"' : out;
    }
};

// Оформление дерева.
struct TreeStyle
{
    std::string indent = "  ";
    bool positions = false;
    bool blankText = false;
    Preview preview{};

    std::string margin(std::size_t level) const
    {
        std::string result;
        
        while (level--)
            result += indent;
        
        return result;
    }

    std::string location(const SourceMark &mark) const
    {
        return positions ? " @" + mark.describe() : "";
    }
};

// Вывод строк дерева.
struct TreePrinter
{
    std::ostream &out;
    TreeStyle style{};
    std::size_t level = 0;

    void line(const std::string &value, const SourceMark &origin) const
    {
        out << style.margin(level) << value << style.location(origin) << '\n';
        if (!out)
            throw OutputError("Ошибка вывода дерева");
    }

    TreePrinter nested() const
    {
        return {out, style, level + 1};
    }

    void showAttribute(const Attribute &a) const
    {
        line("Attribute " + a.name.spelling + " = " + style.preview.format(a.value), a.origin);
    }
};

// Правила записи XML.
struct WriteOptions
{
    bool compactEmpty = true;
    bool emitDeclaration = true;
    Escaper escaper{};

    std::string start(const QualifiedName &name, const AttributeList &attrs) const
    {
        std::string tag = "<" + name.spelling;

        for (const auto &a : attrs.entries)
            tag += " " + escaper.assignment(a);
        
        return tag;
    }

    std::string end(const QualifiedName &name) const
    {
        return "</" + name.spelling + ">";
    }
};

// Запись сериализованной разметки.
struct XmlWriter
{
    std::ostream &out;
    WriteOptions options{};
    std::size_t written = 0;

    void raw(const std::string &s)
    {
        out << s;
        
        if (!out)
            throw OutputError("Ошибка записи XML");
        
        written += s.size();
    }

    void text(const std::string &value)
    {
        raw(options.escaper.encode(value, false));
    }
};
}