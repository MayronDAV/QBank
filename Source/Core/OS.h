#pragma once

// std
#include <filesystem>

// lib
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>



namespace QB
{
    class OS
    {
        public:
            static std::filesystem::path GetExecutablePath();
            static void                  SetWindowIcon(GLFWwindow* p_Window);
            static bool                  RegisterTasks();
            static bool                  LoadArguments();
    };


} // namespace QB