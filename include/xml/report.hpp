#pragma once
#include "xml/nodes.hpp"
#include <map>
#include <set>

namespace xml
{
// Шаг пути в дереве.
struct PathStep
{
    std::string tag;
    std::size_t ordinal;
    std::size_t sibling;

    std::string label() const
    {
        return tag + "[" + std::to_string(ordinal) + "]";
    }

    bool firstOfName() const
    {
        return ordinal == 1;
    }
};

// Путь от корня к текущему элементу.
struct TreePath
{
    std::vector<PathStep> steps;

    std::string format() const
    {
        std::string result;
        
        for (const auto &step : steps)
            result += "/" + step.label();
        
        return result;
    }

    void enter(PathStep step)
    {
        if (!step.ordinal || step.ordinal > step.sibling)
            throw StructureError("Неверный номер элемента");
        
        steps.push_back(std::move(step));
    }
};

// Экстремум с привязкой к месту.
struct Maximum
{
    std::size_t value = 0;
    std::size_t ties = 0;
    std::string path;
    Position location{};

    void observe(std::size_t n, const TreePath &p, const SourceMark &mark)
    {
        if (ties == 0 || n > value)
        {
            value = n;
            path = p.format();
            location = mark.start;
            ties = 1;
        }
        else if(n == value)
            ++ties;
    }
    std::string describe() const
    {
        if (!ties)
            return "нет данных";
        return std::to_string(value) + " (" + path + ", " + location.label() +
               ", совпадений: " + std::to_string(ties) + ")";
    }
};

// Частоты имён элементов.
struct NameIndex
{
    std::map<std::string, std::size_t> counts;
    std::set<std::string> prefixes;
    std::size_t qualified = 0;
    std::size_t repeatedSiblings = 0;

    void record(const QualifiedName &name, const PathStep &step)
    {
        ++counts[name.spelling];
        auto prefix = name.prefix();

        if (!prefix.empty()) {
            ++qualified;
            prefixes.insert(prefix);
        }

        if (!step.firstOfName())
            ++repeatedSiblings;
    }
    std::string mostCommon() const 
    {
        if (counts.empty())
            return {};
        
        auto best = counts.begin();
        
        for (auto it = counts.begin(); it != counts.end(); ++it)
            if (it->second > best->second)
                best = it;
        
        return best->first;
    }
};

// Геометрия дерева.
struct ShapeStats
{
    std::size_t elements = 0;
    std::size_t leaves = 0;
    std::size_t edges = 0;
    Maximum depth;
    Maximum width;

    void record(const Element &e, const TreePath &path, std::size_t children)
    {
        ++elements;
        if (!children)
            ++leaves;

        edges += children;
        depth.observe(path.steps.size(), path, e.origin);
        width.observe(children, path, e.origin);
    }

    double branching() const
    {
        auto parents = elements - leaves;
        return parents ? static_cast<double>(edges) / parents : 0.0;
    }
};

// Объём символьного содержимого.
struct TextStats
{
    std::size_t bytes = 0;
    std::size_t characters = 0;
    std::size_t runs = 0;
    std::size_t blanks = 0;
    std::size_t sections = 0;
    std::size_t emptySections = 0;

    void record(const CharacterNode &node, bool section)
    {
        bytes += node.value.size();
        characters += node.characters();
        ++runs;

        if (node.blank())
            ++blanks;
        if (section)
        {
            ++sections;

            if (node.value.empty())
                ++emptySections;
        }
    }

    double averageLength() const
    {
        return runs ? static_cast<double>(characters) / runs : 0.0;
    }
};

// Сводка по атрибутам.
struct AttributeStats
{
    std::size_t total = 0;
    std::size_t empty = 0;
    std::size_t annotated = 0;
    std::size_t namespaceBindings = 0;
    std::set<std::string> names;
    Maximum widest;

    void record(const Element &element, const TreePath &path)
    {
        const auto &entries = element.attributes.entries;
        widest.observe(entries.size(), path, element.origin);

        if (!entries.empty())
            ++annotated;

        total += entries.size();

        for (const auto &a : entries)
        {
            names.insert(a.name.spelling);

            if (a.value.empty())
                ++empty;
            if (a.name.isNamespaceDeclaration())
                ++namespaceBindings;
        }
    }

    double meanPerAnnotated() const
    {
        return annotated ? static_cast<double>(total) / annotated : 0.0;
    }
};

// Служебная разметка документа.
struct MiscStats
{
    std::size_t comments = 0;
    std::size_t instructions = 0;
    std::size_t beforeRoot = 0;
    std::size_t afterRoot = 0;
    std::map<std::string, std::size_t> targets;

    void inspect(const Node &n)
    {
        if (dynamic_cast<const Comment *>(&n))
            ++comments;
        if (auto pi = dynamic_cast<const Instruction *>(&n))
        {
            ++instructions;
            ++targets[pi->target.spelling];
        }
    }

    void outside(const Document &doc)
    {
        beforeRoot += doc.before.items.size();
        afterRoot += doc.after.items.size();

        for (const auto &n : doc.before.items)
            inspect(*n);
        for (const auto &n : doc.after.items)
            inspect(*n);
    }
};

// Состав непосредственных потомков.
struct ContentProfile
{
    std::size_t elements = 0;
    std::size_t text = 0;
    std::size_t sections = 0;
    std::size_t other = 0;
    bool significant = false;

    static ContentProfile inspect(const Element &e)
    {
        ContentProfile p;
        for (const auto &n : e.children.items) {
            if (dynamic_cast<const Element *>(n.get()))
                ++p.elements;
            else if (auto t = dynamic_cast<const Text *>(n.get()))
            {
                ++p.text;
                p.significant |= !t->blank();
            }
            else if (auto c = dynamic_cast<const CData *>(n.get()))
            {
                ++p.sections;
                p.significant |= !c->value.empty();
            }
            else
                ++p.other;
        }
        return p;
    }
    
    bool mixed() const
    {
        return elements && significant;
    }

    bool empty() const
    {
        return elements + text + sections + other == 0;
    }
};

// Классификация элементов по содержимому.
struct ContentStats
{
    std::size_t empty = 0;
    std::size_t mixed = 0;
    std::size_t simple = 0;
    std::size_t structured = 0;
    std::size_t incidental = 0;

    void classify(const ContentProfile &p)
    {
        if (p.empty())
            ++empty;
        else if (p.mixed())
            ++mixed;
        else if (p.elements)
            ++structured;
        else if (p.significant)
            ++simple;
        else
            ++incidental;
    }

    std::size_t nonempty() const
    {
        return mixed + simple + structured + incidental;
    }
};

// Статистика режима xml:space.
struct SpaceStats
{
    std::size_t preserve = 0;
    std::size_t inherited = 0;
    std::size_t resets = 0;
    std::size_t protectedBlanks = 0;

    bool visit(const Element &e, bool parent)
    {
        bool active = e.attributes.preserve(parent);
        auto a = e.attributes.find("xml:space");

        if (active)
        {
            ++preserve;

            if (!a)
                ++inherited;
        }

        if (parent && a && a->value == "default")
            ++resets;

        return active;
    }

    void countText(const Text &t, bool active)
    {
        if (active && t.blank())
            ++protectedBlanks;
    }
};

// Нумерация детей одного элемента.
struct SiblingCursor
{
    std::size_t ordinal = 0;
    std::map<std::string, std::size_t> byName;

    PathStep next(const Element &e)
    {
        ++ordinal;
        return {e.name.spelling, ++byName[e.name.spelling], ordinal};
    }

    std::size_t distinct() const
    {
        return byName.size();
    }
};

// Сводка обхода документа.
struct DocumentReport
{
    ShapeStats shape;
    NameIndex names;
    AttributeStats attributes;
    TextStats text;
    MiscStats misc;
    ContentStats content;
    SpaceStats spaces;
    Maximum diversity;

    std::size_t nodes() const
    {
        return shape.elements + text.runs + misc.comments + misc.instructions;
    }

    void print(std::ostream &out) const
    {
        out << "Узлы: " << nodes() << "\nЭлементы: " << shape.elements
            << "\nГлубина: " << shape.depth.describe()
            << "\nНаибольшее ветвление: " << shape.width.describe()
            << "\nРазных имён детей (максимум): " << diversity.describe()
            << "\nСамое частое имя: " << names.mostCommon() << "\nАтрибуты: " << attributes.total
            << "\nТекст (символов): " << text.characters << "\nCDATA: " << text.sections
            << "\nКомментарии: " << misc.comments << "\nИнструкции: " << misc.instructions
            << "\nСмешанное содержимое: " << content.mixed
            << "\nЭлементы в режиме preserve: " << spaces.preserve << '\n';

        if (!out)
            throw OutputError("Ошибка вывода статистики");
    }
};

// Обход для отчёта.
struct TreeSurvey
{
    TreePath path;
    DocumentReport report;

    void visit(const Element &e, PathStep step, bool parentSpace)
    {
        path.enter(std::move(step));
        
        auto profile = ContentProfile::inspect(e);
        report.shape.record(e, path, profile.elements);
        report.names.record(e.name, path.steps.back());
        report.attributes.record(e, path);
        report.content.classify(profile);
        
        bool preserve = report.spaces.visit(e, parentSpace);
        SiblingCursor cursor;
        
        for (const auto &n : e.children.items)
        {
            if (auto child = dynamic_cast<const Element *>(n.get()))
                visit(*child, cursor.next(*child), preserve);
            else if (auto text = dynamic_cast<const Text *>(n.get()))
            {
                report.text.record(*text, false);
                report.spaces.countText(*text, preserve);
            }
            else if (auto data = dynamic_cast<const CData *>(n.get()))
                report.text.record(*data, true);
            else
                report.misc.inspect(*n);
        }

        report.diversity.observe(cursor.distinct(), path, e.origin);
        path.steps.pop_back();
    }

    static DocumentReport analyze(const Document &doc)
    {
        if (!doc.root)
            throw StructureError("Нет корня для анализа");

        TreeSurvey survey;
        
        survey.report.misc.outside(doc);
        survey.visit(*doc.root, {doc.root->name.spelling, 1, 1}, false);

        return std::move(survey.report);
    }
};
}