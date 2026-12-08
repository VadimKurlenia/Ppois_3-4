#include "lab/menu.hpp"
#include "lab/graph.hpp"
#include "lab/sorts.hpp"

#include <iostream>
#include <sstream>

namespace lab
{
Student::Student(std::string name, int score) : name_(std::move(name)), score_(score) {}

const std::string &Student::name() const
{
    return name_;
}

int Student::score() const
{
    return score_;
}

namespace
{
int number(std::istream &in)
{
    int value;
    if (!(in >> value))
        throw std::invalid_argument("Ожидалось целое число");

    return value;
}

void finish(std::istream &in)
{
    in >> std::ws;
    if (!in.eof())
        throw std::invalid_argument("Лишние аргументы");
}

void students(std::ostream &out)
{
    Student group[] = {{"Ира", 8}, {"Лев", 5}, {"Аня", 8}};

    auto print = [&](const auto &items)
    {
        for (const auto &s : items)
            out << ' ' << s.name() << '(' << s.score() << ')';
        
        out << '\n';
    };
    
    std::vector<Student> copy(std::begin(group), std::end(group));
    insertion_sort(group, [](const Student &a, const Student &b) { return a.score() < b.score(); });
    counting_sort(copy, &Student::score); // std::invoke умеет вызвать метод-ключ у каждого объекта.
    
    out << "Вставки (массив):";
    print(group);
    
    out << "Подсчёт (vector):";
    print(copy);
}
}

void menu(std::istream &input, std::ostream &out)
{
    DirectedGraph<int> graph;

    out << "Сортировки: 1 числа… — вставки; 2 числа… — подсчёт; 3 — студенты\n"
           "Граф: 4 v — добавить вершину; 5 a b — добавить дугу; 6 v — удалить вершину;\n"
           "7 a b — удалить дугу; 8 — показать граф; 9 v — соседи и степени;\n"
           "10 a b — степень дуги; 11 — очистить граф; 0 — выход.\n";

    std::string line;

    while (out << "> " && std::getline(input, line))
    {
        try
        {
            std::istringstream args(line);
            int command = number(args);

            if (command == 1 || command == 2)
            {
                std::vector<int> values;
                while (args >> std::ws && !args.eof())
                    values.push_back(number(args));

                if (command == 1)
                    insertion_sort(values);
                else
                    counting_sort(values);
                
                out << "Результат:";
                
                for (int v : values)
                    out << ' ' << v;
                
                out << '\n';
                continue;
            }

            if (command == 0 || command == 3 || command == 8 || command == 11)
            {
                finish(args);

                if (command == 0)
                    return;
                if (command == 3)
                    students(out);
                if (command == 8)
                    out << "Вершин: " << graph.vertex_count() << ", дуг: " << graph.edge_count()
                        << '\n'
                        << graph;
                if (command == 11)
                    graph.clear();

                continue;
            }

            if(command < 4 || command > 10)
                throw std::invalid_argument("Неизвестная команда");

            int a = number(args);

            if (command == 5 || command == 7 || command == 10)
            {
                int b = number(args);
                finish(args); // Проверяем всю строку до изменения графа.

                if (command == 5)
                    graph.add_edge(a, b);
                else if (command == 7)
                    graph.remove_edge(a, b);
                else
                {
                    auto degree = graph.edge_degree(a, b);
                    out << "Степень дуги: " << degree << '\n';
                }
            }
            else
            {
                finish(args);

                if (command == 4)
                    graph.add_vertex(a);
                else if (command == 6)
                    graph.remove_vertex(a);
                else
                {
                    auto incoming = graph.in_degree(a);
                    out << "Вход: " << incoming << ", выход: " << graph.out_degree(a)
                        << "\nСоседи:";

                    for (int v : graph.adjacent(a))
                        out << ' ' << v;
                    
                    out << "\nИнцидентные дуги:";
                    
                    for (auto [from, to] : graph.incident(a))
                        out << ' ' << from << "->" << to;
                    
                    out << '\n';
                }
            }
        }
        catch (const std::exception &error)
        {
            out << "Ошибка: " << error.what() << '\n';
        }
    }
}
}