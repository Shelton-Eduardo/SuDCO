#include "sudco.hpp"
#include "tm.hpp"
#include "os.hpp"
#include <thread>
#include <iostream>

int main(){
    os::Ofstream file(L"file.txt", os::OpenMode::append);
    const unsigned int cores {std::thread::hardware_concurrency()};
    auto t1 = TM::SystemTime::getcurrenttime(); 
    auto t2 = TM::SystemTime::getcurrenttime(true); 
    std::cout << cores << std::endl;
    std::cout << t1 << std::endl;
    std::cout << t2 << std::endl;
    file << "Cores: " << cores << "\n";
    file << "System Time:";
    t1.serialize(file);
    t2.serialize(file);
    std::cout << "Tested" << std::endl << DELIMITER_CHAR;
    return 0;
}