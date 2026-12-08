#pragma once
#include "xml/output.hpp"
#include <memory>
#include <optional>

namespace xml
{
// Абстрактный узел дерева.
struct Node
{
    SourceMark origin;
    explicit Node(SourceMark mark) : origin(std::move(mark)) {}

    virtual ~Node() = default;
    virtual void write(XmlWriter &writer) const = 0;
    virtual void print(TreePrinter printer) const = 0;
};

// Общие данные текстовых узлов.
struct CharacterNode : Node
{
    std::string value;
    CharacterNode(SourceMark mark, std::string data)
        : Node(std::move(mark)), value(std::move(data)) {}

    bool blank() const
    {
        return Whitespace{}.blank(value);
    }

    std::size_t characters() const
    {
        return std::count_if(value.begin(), value.end(),
                             [](unsigned char c) { return (c & 0xc0) != 0x80; });
    }
};

// Обычный текст элемента.
struct Text : CharacterNode
{
    using CharacterNode::CharacterNode;
    
    void write(XmlWriter &writer) const override
    {
        writer.text(value);
    }

    void print(TreePrinter printer) const override
    {
        if (!blank() || printer.style.blankText)
            printer.line("Text " + printer.style.preview.format(value), origin);
    }
};

// Секция символьных данных.
struct CData : CharacterNode
{
    using CharacterNode::CharacterNode;
    
    void write(XmlWriter &writer) const override
    {
        std::string data = value;
        std::size_t pos = 0;
        
        while ((pos = data.find("]]>", pos)) != std::string::npos)
        {
            data.replace(pos, 3, "]]]]><![CDATA[>");
            pos += 15;
        }

        writer.raw("<![CDATA[" + data + "]]>");
    }

    void print(TreePrinter printer) const override
    {
        printer.line("CDATA " + printer.style.preview.format(value), origin);
    }
};

// Комментарий.
struct Comment : CharacterNode
{
    using CharacterNode::CharacterNode;
    
    void write(XmlWriter &writer) const override
    {
        if (value.find("--") != std::string::npos || (!value.empty() && value.back() == '-'))
            throw CommentError("Недопустимый дефис в комментарии");

        writer.raw("<!--" + value + "-->");
    }

    void print(TreePrinter printer) const override
    {
        printer.line("Comment " + printer.style.preview.format(value), origin);
    }
};

// Инструкция обработки.
struct Instruction : Node
{
    QualifiedName target;
    std::string data;

    Instruction(SourceMark mark, QualifiedName name, std::string args)
        : Node(std::move(mark)), target(std::move(name)), data(std::move(args)) {}

    void write(XmlWriter &writer) const override
    {
        if (data.find("?>") != std::string::npos)
            throw InstructionError("Разделитель внутри инструкции");

        writer.raw("<?" + target.spelling + (data.empty() ? "" : " " + data) + "?>");
    }

    void print(TreePrinter printer) const override
    {
        printer.line("PI " + target.spelling + " " + printer.style.preview.format(data), origin);
    }
};

// Последовательность узлов с единственным владельцем.
struct NodeList
{
    std::vector<std::unique_ptr<Node>> items;

    void append(std::unique_ptr<Node> node)
    {
        if (!node)
            throw StructureError("Пустая ссылка на узел");

        items.push_back(std::move(node));
    }

    void serialize(XmlWriter &writer) const
    {
        for (const auto &item : items)
            item->write(writer);
    }

    void display(TreePrinter printer) const
    {
        for (const auto &item : items)
            item->print(printer);
    }
};

// Элемент XML.
struct Element : Node
{
    QualifiedName name;
    AttributeList attributes;
    NodeList children;

    Element(SourceMark mark, QualifiedName tag, AttributeList attrs = {})
        : Node(std::move(mark)), name(std::move(tag)), attributes(std::move(attrs)) {}

    void write(XmlWriter &writer) const override
    {
        auto tag = writer.options.start(name, attributes);
        
        if (children.items.empty() && writer.options.compactEmpty)
        {
            writer.raw(tag + "/>");
            return;
        }

        writer.raw(tag + ">");
        children.serialize(writer);
        writer.raw(writer.options.end(name));
    }

    void print(TreePrinter printer) const override
    {
        printer.line("Element " + name.spelling, origin);
        auto child = printer.nested();

        for (const auto &a : attributes.entries)
            child.showAttribute(a);
        
        children.display(child);
    }

    std::string directText() const
    {
        std::string result;
        
        for (const auto &n : children.items)
        {
            if (auto t = dynamic_cast<const Text *>(n.get()))
                result += t->value;
            else if (auto c = dynamic_cast<const CData *>(n.get()))
                result += c->value;
        }

        return result;
    }
};

// Документ с одним корнем.
struct Document
{
    std::optional<Declaration> declaration;
    NodeList before;
    
    std::unique_ptr<Element> root;
    NodeList after;

    void save(std::ostream &stream, WriteOptions options = {}) const
    {
        if (!root)
            throw StructureError("Нет корневого элемента");

        XmlWriter writer{stream, options};

        if (declaration && options.emitDeclaration)
            writer.raw(declaration->serialize());
        
        before.serialize(writer);
        root->write(writer);
        after.serialize(writer);
    }

    void dump(std::ostream &stream, TreeStyle style = {}) const
    {
        if (!root)
            throw StructureError("Нет корневого элемента");

        TreePrinter p{stream, style};
        p.line("Document", root->origin);
        auto child = p.nested();

        if (declaration)
        {
            auto label = "Declaration version=" + declaration->version;

            if (!declaration->encoding.empty())
                label += " encoding=" + declaration->encoding;
            if (declaration->standalone >= 0)
                label += declaration->standalone ? " standalone=yes" : " standalone=no";
            
            child.line(label, declaration->origin);
        }

        before.display(child);
        root->print(child);
        after.display(child);
    }
};
}