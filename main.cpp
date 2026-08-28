#include <iostream>
#include <stdexcept>
#include "engine/VulkanEngine.h"

int main()
{
    try
    {
        VulkanEngine engine;
        engine.init();
        engine.run();
        engine.cleanup();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << "\n";
        std::cin.get();
    }
    return 0;
}