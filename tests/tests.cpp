#include "xml/console.hpp"
#include <functional>
#include <iostream>
#include <sstream>
using namespace xml;
namespace {
void require(bool condition, const std::string &what) {
    if (!condition)
        throw std::runtime_error("Проверка: " + what);
}
template <class Error, class Action> void expect(Action action) {
    try {
        action();
    } catch (const Error &) {
        return;
    }
    throw std::runtime_error("Ожидаемое исключение не возникло");
}
Document parse(const std::string &source, ReadOptions options = {}) {
    std::istringstream input(source);
    return XmlReader{options}.load(input);
}
std::string save(const Document &doc, WriteOptions options = {}) {
    std::ostringstream out;
    doc.save(out, options);
    return out.str();
}
void model() {
    auto d = parse("<?xml version='1.0'?><!--pro--><?go x?><p "
                   "lang='ru'>до<b/>после<![CDATA[<&]]><!--end--></p><?stop?>");
    require(d.declaration && d.before.items.size() == 2 && d.after.items.size() == 1,
            "пролог и эпилог");
    const auto &p = *d.root;
    require(p.name.spelling == "p" && p.attributes.find("lang")->value == "ru", "имя и атрибут");
    require(p.children.items.size() == 5 && p.directText() == "допосле<&", "смешанное содержимое");
    require(dynamic_cast<const Element &>(*p.children.items[1]).name.spelling == "b",
            "место вложенного тега");
    require(dynamic_cast<const CData &>(*p.children.items[3]).value == "<&", "тип CDATA");
    std::ostringstream tree;
    d.dump(tree);
    require(tree.str().find("PI go") != std::string::npos &&
                tree.str().find("Comment") != std::string::npos,
            "полиморфная печать");
    Document moved = std::move(d);
    require(moved.root->children.items.size() == 5, "передача владения");
}
void streams() {
    std::string source = "<r a='a&#10;b&#9;c&#13;d'>&#13;а&amp;б<![CDATA[]]><![CDATA[в]]><e/>г</r>";
    auto reference = save(parse(source));
    for (std::size_t block : {1, 2, 5, 16, 4096}) {
        ReadOptions opts;
        opts.blockSize = block;
        auto d = parse(source, opts);
        require(save(d) == reference && save(parse(save(d))) == reference,
                "повторное чтение при разных блоках");
        require(d.root->children.items.size() == 5, "склейка текста и границы CDATA");
        require(d.root->attributes.entries[0].value == "a\nb\tc\rd",
                "ссылки на управляющие символы");
    }
    auto latin =
        parse(std::string("<?xml version='1.0' encoding='ISO-8859-1'?><r>") + char(0xe9) + "</r>");
    require(latin.root->directText() == "é" && save(latin).find("UTF-8") != std::string::npos,
            "перекодирование в UTF-8");
    std::istringstream bad("<r/>");
    bad.setstate(std::ios::badbit);
    expect<InputError>([&] { XmlReader{}.load(bad); });
}
void syntax() {
    expect<TagError>([] { parse("<a><b></a>"); });
    expect<AttributeError>([] { parse("<a x='1' x='2'/>"); });
    expect<EntityError>([] { parse("<a>&unknown;</a>"); });
    expect<EntityError>([] { parse("<a>&#0;</a>"); });
    expect<StructureError>([] { parse(""); });
    expect<StructureError>([] { parse("<a/><b/>"); });
    expect<CDataError>([] { parse("<a><![CDATA["); });
    expect<DeclarationError>([] { parse("<!--c--><?xml version='1.0'?><a/>"); });
    expect<EncodingError>([] { parse("<?xml version='1.0' encoding='no-such'?><a/>"); });
    expect<SyntaxError>([] { parse("<1/>"); });
    expect<DoctypeError>([] { parse("<!DOCTYPE a><a/>"); });
    try {
        parse("<r>\n</s>");
    } catch (const TagError &e) {
        require(std::string(e.what()).find("<stream>:2:") != std::string::npos,
                "строка в диагностике");
        return;
    }
    throw std::runtime_error("Ожидалась ошибка на второй строке");
}
void limits() {
    ReadOptions o;
    o.limits.depth = 2;
    o.limits.nodes = 2;
    o.limits.attributes = 1;
    parse("<a x='0'><b/></a>", o);
    expect<LimitError>([&] { parse("<a><b/>t</a>", o); });
    expect<LimitError>([&] { parse("<a x='1' y='2'/>", o); });
    o.limits.nodes = 20;
    expect<DepthError>([&] { parse("<a><b><c/></b></a>", o); });
    o.limits.bytes = 4;
    parse("<a/>", o);
    expect<LimitError>([&] { parse("<aa/>", o); });
    o.blockSize = 0;
    expect<InputError>([&] { parse("<r/>", o); });
}
void analysis() {
    auto d = parse("<!--x--><r xml:space='preserve'> <a/><a x=''>Я<b/>ю</a><?go?></r>");
    auto report = TreeSurvey::analyze(d);
    require(report.nodes() == 9 && report.shape.elements == 4, "число узлов и элементов");
    require(report.shape.depth.path == "/r[1]/a[2]/b[1]" && report.shape.depth.value == 3,
            "путь к самому глубокому тегу");
    require(report.names.mostCommon() == "a" && report.names.repeatedSiblings == 1, "частота имён");
    require(report.text.characters == 3 && report.text.bytes == 5, "UTF-8: байты и символы");
    require(report.content.mixed == 1 && report.content.empty == 2, "категории содержимого");
    require(report.spaces.inherited == 3 && report.spaces.protectedBlanks == 1,
            "наследование xml:space");
    require(report.attributes.total == 2 && report.attributes.empty == 1 &&
                report.misc.beforeRoot == 1,
            "атрибуты и пролог");
    require(report.shape.branching() == 1.5 && report.attributes.meanPerAnnotated() == 1,
            "средние величины");
}
void output() {
    auto d = parse("<r x='&quot;&amp;'>  </r>");
    std::ostringstream brief, full;
    d.dump(brief);
    TreeStyle style;
    style.blankText = true;
    style.positions = true;
    d.dump(full, style);
    require(brief.str().find("Text") == std::string::npos &&
                full.str().find("Text") != std::string::npos &&
                full.str().find("@<stream>:1:") != std::string::npos,
            "видимость пробелов и позиций");
    require(save(d) == "<r x=\"&quot;&amp;\">  </r>", "экранирование и пробелы");
    WriteOptions opts;
    opts.compactEmpty = false;
    require(save(parse("<a/>"), opts) == "<a></a>", "парная форма");
    Document empty;
    expect<StructureError>([&] { save(empty); });
    std::ostringstream broken;
    broken.setstate(std::ios::badbit);
    expect<OutputError>([&] { d.save(broken); });
    std::ostringstream sink;
    XmlWriter writer{sink};
    expect<CommentError>([&] { Comment({}, "oops--").write(writer); });
    expect<InstructionError>([&] { Instruction({}, {"go"}, "?>").write(writer); });
    CData({}, "x]]>]]>y").write(writer);
    require(parse("<r>" + sink.str() + "</r>").root->directText() == "x]]>]]>y",
            "деление секций CDATA");
}
} // namespace
int main(int argc, char **argv) {
    const std::map<std::string, std::function<void()>> suites{
        {"model", model},   {"streams", streams},   {"syntax", syntax},
        {"limits", limits}, {"analysis", analysis}, {"output", output}};
    try {
        if (argc != 2)
            return 2;
        suites.at(argv[1])();
    } catch (const std::exception &err) {
        std::cerr << err.what() << '\n';
        return 1;
    }
    return 0;
}
