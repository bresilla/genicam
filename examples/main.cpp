#include <genicam.hpp>

// Include GenICam SDK headers
#include <GenICam.h>
#include <GenTL.h>
#include <PFNC.h>

#include <iostream>

int main() {
    // Print GenICam version info
    std::cout << "GenICam SDK integrated successfully!" << std::endl;
    std::cout << "GenTL Header Version: " << GenTLMajorVersion << "." << GenTLMinorVersion << "."
              << GenTLSubMinorVersion << std::endl;

    // Example: Print some pixel format constants
    std::cout << "PFNC_Mono8: 0x" << std::hex << PFNC_Mono8 << std::endl;
    std::cout << "PFNC_RGB8: 0x" << std::hex << PFNC_RGB8 << std::endl;

    return 0;
}
