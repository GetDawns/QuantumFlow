#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include "engine/VulkanEngine.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

int main(int argc, char** argv)
{
    try
    {
        VulkanEngine engine;
        for (int i = 1; i + 1 < argc; ++i)
        {
            const std::string arg = argv[i];
            if (arg == "--demo")
                engine.demo = argv[i + 1];
            else if (arg == "--qubits")
                engine.qubits = std::atoi(argv[i + 1]);
        }
        engine.init();
        engine.run();
        engine.cleanup();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << "\n";
#ifdef _WIN32
        // release builds have no console, so a message box is the only way to see this
        MessageBoxA(nullptr, e.what(), "QuantumFlow", MB_OK | MB_ICONERROR);
#endif
        return 1;
    }
    return 0;
}
