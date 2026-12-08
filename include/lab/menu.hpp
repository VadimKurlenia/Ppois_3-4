#pragma once
#include <iosfwd>
#include <string>

namespace lab
{
class Student
{
private:
    std::string name_;
    int score_;
public:
    Student(std::string name, int score);
    const std::string &name() const;
    int score() const;
};

void menu(std::istream &input, std::ostream &out);
}