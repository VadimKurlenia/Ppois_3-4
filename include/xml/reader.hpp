#pragma once
#include "xml/nodes.hpp"
#include <exception>
#include <expat.h>
#include <fstream>

namespace xml
{
// Параметры потокового разбора.
struct ReadOptions
{
    Limits limits{};
    std::size_t blockSize = 4096;
    std::string source = "<stream>";

    void validate() const
    {
        if (!blockSize || blockSize > 1048576)
            throw InputError("Размер блока должен быть от 1 до 1048576");
    }

    SourceMark locate(XML_Parser parser) const
    {
#if XML_MAJOR_VERSION > 2 || (XML_MAJOR_VERSION == 2 && XML_MINOR_VERSION >= 9)
        return {source,
                {XML_GetCurrentByteIndex64(parser), XML_GetCurrentLineNumber64(parser),
                 XML_GetCurrentColumnNumber64(parser) + 1},
                XML_GetCurrentByteCount64(parser)};
#else
        return {source,
                {XML_GetCurrentByteIndex(parser), XML_GetCurrentLineNumber(parser),
                 XML_GetCurrentColumnNumber(parser) + 1},
                static_cast<std::uint64_t>(XML_GetCurrentByteCount(parser))};
#endif
    }
};

// Буфер потокового ввода.
struct InputBlock
{
    std::vector<char> storage;
    int used = 0;
    bool last = false;

    explicit InputBlock(std::size_t size) : storage(size) {}
    
    void read(std::istream &stream)
    {
        stream.read(storage.data(), static_cast<std::streamsize>(storage.size()));
        used = static_cast<int>(stream.gcount());
        last = stream.eof();
        
        if (stream.bad() || (stream.fail() && !last))
            throw InputError("Ошибка чтения потока");
    }

    XML_Status feed(XML_Parser parser) const
    {
        return XML_Parse(parser, storage.data(), used, last);
    }
};

// Событие начала элемента.
struct OpeningTag
{
    QualifiedName name;
    AttributeList attributes;
    SourceMark origin;

    static OpeningTag decode(const char *tag, const char **pairs, SourceMark mark,
                             const Limits &limits)
    {
        OpeningTag opening{{tag}, {}, mark};
        
        for (std::size_t i = 0; pairs[2 * i]; ++i)
        {
            limits.checkAttributes(i + 1);
            opening.attributes.insert({{pairs[2 * i]}, pairs[2 * i + 1], mark});
        }

        return opening;
    }

    std::unique_ptr<Element> materialize()
    {
        return std::make_unique<Element>(std::move(origin), std::move(name), std::move(attributes));
    }
};

// Состояние открытого элемента.
struct ElementFrame
{
    Element *element;
    std::size_t level;
    bool preserveSpace;

    ElementFrame descend(Element &child) const
    {
        return {&child, level + 1, child.attributes.preserve(preserveSpace)};
    }

    void match(const std::string &closing) const
    {
        if (element->name.spelling != closing)
            throw TagError("Несовпадающий тег: " + closing);
    }
};

// Стек незакрытых тегов.
struct ElementStack
{
    std::vector<ElementFrame> frames;
    Limits limits;

    void push(Element &element)
    {
        limits.checkDepth(frames.size() + 1);
        frames.push_back(frames.empty()
                             ? ElementFrame{&element, 1, element.attributes.preserve(false)}
                             : frames.back().descend(element));
    }

    void close(const std::string &name)
    {
        if (frames.empty())
            throw TagError("Лишний закрывающий тег");
        
        frames.back().match(name);
        frames.pop_back();
    }
};

// Склейка текстовых событий.
struct TextBuffer
{
    std::string data;
    SourceMark start;
    bool cdata = false;
    bool active = false;

    void begin(SourceMark mark, bool section)
    {
        start = std::move(mark);
        cdata = section;
        active = true;
        data.clear();
    }

    void extend(const char *chars, int size, SourceMark mark)
    {
        if (!active)
            begin(std::move(mark), false);
        
        data.append(chars, static_cast<std::size_t>(size));
    }

    std::unique_ptr<Node> take()
    {
        active = false;
        
        if (cdata)
            return std::make_unique<CData>(start, std::move(data));
        
        return std::make_unique<Text>(start, std::move(data));
    }
};

// Сборка дерева из событий.
struct TreeBuilder
{
    Document document;
    InputBudget budget;
    ElementStack stack;
    TextBuffer buffer;

    explicit TreeBuilder(Limits limits) : budget{limits}, stack{{}, limits} {}
    
    void attach(std::unique_ptr<Node> node)
    {
        budget.reserveNode();
        
        if (!stack.frames.empty())
            stack.frames.back().element->children.append(std::move(node));
        else if (document.root)
            document.after.append(std::move(node));
        else
            document.before.append(std::move(node));
    }

    void flush()
    {
        if (buffer.active)
            attach(buffer.take());
    }

    void open(OpeningTag tag)
    {
        flush();
        
        auto element = tag.materialize();
        auto &current = *element;
        
        if (stack.frames.empty())
        {
            if (document.root)
                throw StructureError("Несколько корней");

            budget.reserveNode();
            document.root = std::move(element);
        }
        else
            attach(std::move(element));
        
        stack.push(current);
    }

    void close(const std::string &name)
    {
        flush();
        stack.close(name);
    }

    void misc(std::unique_ptr<Node> node)
    {
        flush();
        attach(std::move(node));
    }

    Document finish()
    {
        flush();
        
        if (!document.root || !stack.frames.empty())
            throw StructureError("Незавершённый документ");
        
        return std::move(document);
    }
};

// Диагностика синтаксического разбора.
struct ParseProblem
{
    XML_Error code;
    SourceMark where;
    std::string reason;

    static ParseProblem capture(XML_Parser parser, const ReadOptions &options)
    {
        auto code = XML_GetErrorCode(parser);
        return {code, options.locate(parser), XML_ErrorString(code)};
    }

    void raise() const
    {
        auto msg = where.describe() + ": " + reason;

        switch (code)
        {
        case XML_ERROR_TAG_MISMATCH:
            throw TagError(msg);
        case XML_ERROR_DUPLICATE_ATTRIBUTE:
            throw AttributeError(msg);
        case XML_ERROR_UNDEFINED_ENTITY:
        case XML_ERROR_BAD_CHAR_REF:
            throw EntityError(msg);
        case XML_ERROR_XML_DECL:
        case XML_ERROR_MISPLACED_XML_PI:
            throw DeclarationError(msg);
        case XML_ERROR_UNCLOSED_CDATA_SECTION:
            throw CDataError(msg);
        case XML_ERROR_JUNK_AFTER_DOC_ELEMENT:
        case XML_ERROR_NO_ELEMENTS:
            throw StructureError(msg);
        case XML_ERROR_UNKNOWN_ENCODING:
        case XML_ERROR_INCORRECT_ENCODING:
            throw EncodingError(msg);
        default:
            throw SyntaxError(msg);
        }
    }
};

// Владелец анализатора и обработчиков.
class ParseSession
{
private:
    ReadOptions options;
    TreeBuilder builder;
    std::unique_ptr<XML_ParserStruct, decltype(&XML_ParserFree)> parser;
    std::exception_ptr failure;

public:
    explicit ParseSession(ReadOptions config)
        : options(std::move(config)), builder(options.limits),
          parser(XML_ParserCreate(nullptr), XML_ParserFree)
    {
        options.validate();
        
        if (!parser)
            throw InputError("Не удалось создать анализатор");
        
        installHandlers();
    }

private:
    void installHandlers();

    template <class Action> static void event(void *context, Action action) noexcept
    {
        auto &self = *static_cast<ParseSession *>(context);
        
        if (self.failure)
            return;
        
        try
        {
            action(self);
        }
        catch (...)
        {
            self.failure = std::current_exception();
            XML_StopParser(self.parser.get(), XML_FALSE);
        }
    }

    SourceMark here() const
    {
        return options.locate(parser.get());
    }

public:
    ParseSession(const ParseSession &) = delete;
    ParseSession &operator=(const ParseSession &) = delete;
    Document run(std::istream &input)
    {
        InputBlock block(options.blockSize);
        do
        {
            block.read(input);
            builder.budget.consume(block.used);
            auto status = block.feed(parser.get());
        
            if (failure)
                std::rethrow_exception(failure);
        
            if (status == XML_STATUS_ERROR)
                ParseProblem::capture(parser.get(), options).raise();
        }while (!block.last);
        
        return builder.finish();
    }
};

// Точка входа для чтения.
struct XmlReader
{
    ReadOptions options{};

    Document load(std::istream &input) const
    {
        return ParseSession(options).run(input);
    }
    Document loadFile(const std::string &path) const
    {
        std::ifstream file(path, std::ios::binary);
    
        if (!file)
            throw InputError("Не удалось открыть: " + path);
    
        auto config = options;
        config.source = path;
        return ParseSession(config).run(file);
    }
};
}