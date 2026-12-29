#include "os.hpp"
#include "tm.hpp"
#include "sudco.hpp"
#include <thread>
#include <iostream>

int main(){

    auto vat = co::Status::getDimensions();
    std::cout << vat.width << ':' << vat.height;
    return 0;
}