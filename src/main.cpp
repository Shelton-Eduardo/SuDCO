#include <thread>
#include <iostream>

int main(){
    const unsigned int cores {std::thread::hardware_concurrency()};
    std::cout << cores;
    return 0;
}