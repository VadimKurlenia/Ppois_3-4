#include "xml/console.hpp"
#include <iostream>

int main(int argc, char **argv)
{
    return xml::Application{std::cin, std::cout, std::cerr}.run(argc, argv);
}
