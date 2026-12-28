#include "sudco.hpp"
#include "tm.hpp"
#include <thread>
#include <iostream>

int main(){
    const unsigned int cores {std::thread::hardware_concurrency()};
    std::cout << cores << std::endl;
    std::cout << TM::SystemTime::getcurrenttime() << std::endl;
    std::cout << TM::SystemTime::getcurrenttime(true) << std::endl;
    std::cout << sizeof(TM_PRIVATE_DETAILS::DATETIME);
    return 0;
}