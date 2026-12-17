#include "Application.h"

#if defined(QB_WINDOWS)

#elif defined(QB_DIST) && defined(QB_LINUX)
#   include <cstdio>
#endif

// std
#include <iostream>


namespace QB
{
    int Main(int p_Argc, char** p_Argv)
    {
    #if defined(QB_WINDOWS)
        const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(comResult))
        {
            std::cerr << "Failed to initialize COM library. Error code: " << std::hex << comResult << "\n";
            return -1;
        }
    #endif

        ApplicationSpec spec = {};
        spec.Argc            = p_Argc;
        spec.Argv            = p_Argv;
    #if defined(QB_WINDOWS)
        spec.CustomTitlebar  = true; // For now, it only works on Windows.
    #endif

        auto app = new QB::Application(spec);
        if (app)
        {
            app->Run();
            delete app;
        }

    #if defined(QB_WINDOWS)
        if (SUCCEEDED(comResult))
            CoUninitialize();
    #endif
        return 0;
    }

} // namespace QB

#if defined(QB_WINDOWS) && defined(QB_DIST)
    int APIENTRY WinMain(_In_ HINSTANCE p_hInst, _In_opt_ HINSTANCE p_hInstPrev, _In_ PSTR p_cmdline, _In_ int p_cmdshow)
    {
        return QB::Main(__argc, __argv);
    }
#else

int main(int p_Argc, char** p_Argv)
{
#if defined(QB_DIST) && defined(QB_LINUX)
    if (freopen("/dev/null", "w", stdout) == nullptr)
    {
        KTN_CORE_ERROR("Could not redirect stdout");
    }
    if (freopen("/dev/null", "w", stderr) == nullptr)
    {
        KTN_CORE_ERROR("Could not redirect sterr");
    }
#endif

    return QB::Main(p_Argc, p_Argv);
}
#endif