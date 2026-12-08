#pragma once
#include "xml/reader.hpp"
#include "xml/report.hpp"

namespace xml
{
// Запрошенный вывод.
struct DisplayRequest
{
    bool xml = false;
    bool stats = false;
    TreeStyle treeStyle{};
    WriteOptions xmlStyle{};

    void validate() const
    {
        if (xml && stats)
            throw UsageError("Выберите один режим: --xml или --stats");
        if ((xml || stats) && (treeStyle.blankText || treeStyle.positions))
            throw UsageError("--all и --positions применимы к дереву");
    }

    void render(const Document &doc, std::ostream &out) const
    {
        if (xml)
            doc.save(out, xmlStyle);
        else if (stats)
            TreeSurvey::analyze(doc).print(out);
        else
            doc.dump(out, treeStyle);
    }
};

// Аргументы командной строки.
struct CommandLine
{
    std::string filename;
    DisplayRequest display;
    bool help = false;

    static CommandLine parse(int argc, char **argv)
    {
        CommandLine cmd;
        bool positional = false;
        for (int i = 1; i < argc; ++i)
        {
            std::string arg = argv[i];

            if (!positional && arg == "--")
                positional = true;
            else if (!positional && arg == "--help")
                cmd.help = true;
            else if (!positional && arg == "--xml")
                cmd.display.xml = true;
            else if (!positional && arg == "--stats")
                cmd.display.stats = true;
            else if (!positional && arg == "--positions")
                cmd.display.treeStyle.positions = true;
            else if (!positional && arg == "--all")
                cmd.display.treeStyle.blankText = true;
            else if (!positional && arg.size() > 1 && arg.front() == '-')
                throw UsageError("Неизвестный ключ: " + arg);
            else if (cmd.filename.empty())
                cmd.filename = arg;
            else
                throw UsageError("Ожидался один файл");
        }

        if (!cmd.help && cmd.filename.empty())
            throw UsageError("Укажите входной XML-файл");

        cmd.display.validate();
        return cmd;
    }

    Document read(const XmlReader &reader, std::istream &input) const
    {
        return filename == "-" ? reader.load(input) : reader.loadFile(filename);
    }
};

// Консольная программа.
struct Application
{
    std::istream &input;
    std::ostream &output;
    std::ostream &errors;
    XmlReader reader{};

    int run(int argc, char **argv) const
    {
        try
        {
            auto cmd = CommandLine::parse(argc, argv);

            if (cmd.help)
            {
                usage(output);
                return 0;
            }

            auto doc = cmd.read(reader, input);
            cmd.display.render(doc, output);

            return 0;
        }
        catch (const UsageError &error)
        {
            errors << error.what() << '\n';
            usage(errors);
            return 2;
        }
        catch (const std::exception &error)
        {
            errors << error.what() << '\n';
            return 1;
        }
    }

    static void usage(std::ostream &out)
    {
        out << "xml_lab [--xml | --stats | --all --positions] FILE\nFILE = - для чтения из stdin\n";
    }
};
}