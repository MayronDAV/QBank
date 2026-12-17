#include "OS.h"
#include "Application.h"

// std
#include <iostream>



namespace QB
{
    // =====================================================
    // [SECTION] OS defs
    // =====================================================

    std::filesystem::path QB::OS::GetExecutablePath()
    {
        const auto& spec = Application::Get().GetSpec();
        if (spec.Argc > 0 && spec.Argv && spec.Argv[0] != nullptr)
        {
            return std::filesystem::absolute(spec.Argv[0]);
        }

        return std::filesystem::current_path();
    }

    void OS::SetWindowIcon(GLFWwindow* p_Window)
    {
        // TODO
    }

    bool OS::RegisterTasks()
    {
        // TODO
    }

    bool OS::LoadArguments()
    {
        auto& app        = Application::Get();
        const auto& spec = app.GetSpec();
        if (!spec.Argv || spec.Argc <= 0)
            return false;

        bool success = true;
        for (int i = 0; i < spec.Argc; i++)
        {
            if (strcmp(spec.Argv[i], "--help") == 0 || strcmp(spec.Argv[i], "-h") == 0)
            {
                std::cout << "Usage: \n";
                std::cout << "  --help[-h]                   | Show this message.\n";
                std::cout << "  --bank[-b] [bank_path]       | Open the QBank with the bank path!\n";
            }

            if (strcmp(spec.Argv[i], "--bank") == 0 || strcmp(spec.Argv[i], "-b") == 0)
            {
                if (i + 1 < spec.Argc)
                {
                    auto path = std::filesystem::absolute(spec.Argv[i + 1]).generic_string();
                    app.ImportBank(path);
                    app.ChangeBank(path);
                }
                else
                {
                    std::cout << "Bank path not provided after --bank or -b flag.\n";
                    success = false;
                }
            }
        }

        return success;
    }


} // namespace QB