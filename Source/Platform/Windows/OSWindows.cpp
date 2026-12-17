#include "OS.h"
#include "Application.h"

#include "Definitions.h"
#include "FileDialog.h"
#include "../Resources/resource.h"

#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <propkey.h>
#include <propvarutil.h>
#include <wrl/client.h>
#include <shellapi.h>

#ifndef GLFW_EXPOSE_NATIVE_WIN32
#    define GLFW_EXPOSE_NATIVE_WIN32
#endif // !GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>

// std
#include <iostream>


using Microsoft::WRL::ComPtr;

namespace QB
{
    // =====================================================
    // [SECTION] Static defs
    // =====================================================
    namespace
    {
        static constexpr wchar_t QBANK_APP_ID[] = L"APP_ID.QBank";

        bool RegisterQBankFileAssociation()
        {
            const std::wstring exePath = OS::GetExecutablePath().generic_wstring();
            if (exePath.empty())
                return false;

            const std::wstring keys[] =
            {
                L"Software\\Classes\\.qbank\\OpenWithProgids",
                L"Software\\Classes\\QBank.Bank",
                L"Software\\Classes\\QBank.Bank\\DefaultIcon",
                L"Software\\Classes\\QBank.Bank\\shell\\open\\command"
            };

            HKEY key = nullptr;

            // Register OpenWithProgids.
            if (RegCreateKeyExW(HKEY_CURRENT_USER, keys[0].c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
                return false;

            LONG result = RegSetValueExW(key, L"QBank.Bank", 0, REG_NONE, nullptr, 0);
            RegCloseKey(key);

            if (result != ERROR_SUCCESS)
                return false;

            // Register the ProgID.
            if (RegCreateKeyExW(HKEY_CURRENT_USER, keys[1].c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
                return false;

            const wchar_t description[] = L"QBank Bank File";
            result = RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(description), sizeof(description));

            if (result == ERROR_SUCCESS)
            {
                result = RegSetValueExW(key, L"AppUserModelID", 0, REG_SZ, reinterpret_cast<const BYTE*>(QBANK_APP_ID), sizeof(QBANK_APP_ID));
            }

            RegCloseKey(key);

            if (result != ERROR_SUCCESS)
                return false;

            // Register the icon.
            if (RegCreateKeyExW(HKEY_CURRENT_USER, keys[2].c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
                return false;

            const std::wstring iconPath = L"\"" + exePath + L"\",0";
            result = RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(iconPath.c_str()), static_cast<DWORD>((iconPath.size() + 1) * sizeof(wchar_t)));

            RegCloseKey(key);
            if (result != ERROR_SUCCESS)
                return false;

            // Register the open command.
            if (RegCreateKeyExW(HKEY_CURRENT_USER, keys[3].c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
                return false;

            const std::wstring command = L"\"" + exePath + L"\" --bank \"%1\"";
            result = RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));

            RegCloseKey(key);
            if (result != ERROR_SUCCESS)
                return false;

            // Notify Windows Shell about the association changes.
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
            return true;
        }

        void AddRecentFile(const std::wstring& p_FilePath)
        {
            ComPtr<IShellItem> item;

            HRESULT hr          = SHCreateItemFromParsingName(p_FilePath.c_str(), nullptr, IID_PPV_ARGS(&item));
            if (FAILED(hr))
                return;

            SHARDAPPIDINFO info = {};
            info.psi            = item.Get();
            info.pszAppID       = QBANK_APP_ID;

            SHAddToRecentDocs(SHARD_APPIDINFO, &info);
        }

        bool InitializeWindowsJumpList()
        {
            HRESULT hr = SetCurrentProcessExplicitAppUserModelID(QBANK_APP_ID);
            return SUCCEEDED(hr);
        }

        bool AddJumpListTask(IObjectCollection* p_Tasks, const wchar_t* p_Executable, const wchar_t* p_Title, const wchar_t* p_Arguments, const wchar_t* p_Description)
        {
            ComPtr<IShellLinkW> shortcut;

            HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shortcut));
            if (FAILED(hr))
                return false;

            hr = shortcut->SetPath(p_Executable);
            if (FAILED(hr))
                return false;

            hr = shortcut->SetArguments(p_Arguments);
            if (FAILED(hr))
                return false;

            // Use the application's icon.
            hr = shortcut->SetIconLocation(p_Executable, 0);
            if (FAILED(hr))
                return false;

            hr = shortcut->SetDescription(p_Description);
            if (FAILED(hr))
                return false;

            ComPtr<IPropertyStore> properties;

            hr = shortcut.As(&properties);
            if (FAILED(hr))
                return false;

            PROPVARIANT title;
            PropVariantInit(&title);

            hr = InitPropVariantFromString(p_Title, &title);
            if (FAILED(hr))
                return false;

            hr = properties->SetValue(PKEY_Title, title);
            PropVariantClear(&title);

            if (FAILED(hr))
                return false;

            hr = properties->Commit();
            if (FAILED(hr))
                return false;

            return SUCCEEDED(p_Tasks->AddObject(shortcut.Get()));
        }

        bool UpdateWindowsJumpList()
        {
            ComPtr<ICustomDestinationList> destinationList;

            HRESULT hr = CoCreateInstance(CLSID_DestinationList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&destinationList));
            if (FAILED(hr))
                return false;

            hr = destinationList->SetAppID(QBANK_APP_ID);
            if (FAILED(hr))
                return false;

            UINT maxSlots = 0;

            // Start building the Jump List.
            ComPtr<IObjectArray> removedItems;

            hr = destinationList->BeginList(&maxSlots, IID_PPV_ARGS(&removedItems));
            if (FAILED(hr))
                return false;

            // Add the automatic Recent category.
            hr = destinationList->AppendKnownCategory(KDC_RECENT);
            if (FAILED(hr))
            {
                destinationList->AbortList();
                return false;
            }

            wchar_t executablePath[MAX_PATH] = {};
            DWORD pathLength = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
            if (pathLength == 0 || pathLength >= MAX_PATH)
            {
                destinationList->AbortList();
                return false;
            }

            ComPtr<IObjectCollection> tasks;
            hr = CoCreateInstance(CLSID_EnumerableObjectCollection, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&tasks));
            if (FAILED(hr))
            {
                destinationList->AbortList();
                return false;
            }

            // New Window
            if (!AddJumpListTask(tasks.Get(), executablePath, L"Nova Janela", L"--new-window", L"Abre uma nova janela do QBank"))
            {
                destinationList->AbortList();
                return false;
            }

            // Open File
            if (!AddJumpListTask(tasks.Get(), executablePath, L"Abrir arquivo", L"--open-dialog", L"Abre um arquivo de banco"))
            {
                destinationList->AbortList();
                return false;
            }

            ComPtr<IObjectArray> taskArray;

            hr = tasks.As(&taskArray);
            if (FAILED(hr))
            {
                destinationList->AbortList();
                return false;
            }

            hr = destinationList->AddUserTasks(taskArray.Get());
            if (FAILED(hr))
            {
                destinationList->AbortList();
                return false;
            }

            // Commit the new Jump List.
            return SUCCEEDED(destinationList->CommitList());
        }

        std::optional<std::wstring> ParseBankArgument(int p_Argc, LPWSTR* p_Argv)
        {
            if (!p_Argv)
                return std::nullopt;

            std::optional<std::wstring> result;

            for (int i = 1; i < p_Argc; ++i)
            {
                const std::wstring argument = p_Argv[i];

                if (argument == L"--bank" || argument == L"-b")
                {
                    if (i + 1 < p_Argc)
                        result = p_Argv[++i];
                    break;
                }
            }

            return result;
        }

        bool HasOpenDialogArgument(int p_Argc, LPWSTR* p_Argv)
        {
            if (!p_Argv)
                return false;

            bool result = false;
            for (int i = 1; i < p_Argc; ++i)
            {
                if (std::wstring(p_Argv[i]) == L"--open-dialog")
                {
                    result = true;
                    break;
                }
            }
            return result;
        }

        bool HasNewWindowArgument(int p_Argc, LPWSTR* p_Argv)
        {
            if (!p_Argv)
                return false;

            bool result = false;
            for (int i = 1; i < p_Argc; ++i)
            {
                if (std::wstring(p_Argv[i]) == L"--new-window")
                {
                    result = true;
                    break;
                }
            }

            return result;
        }

        bool SetTaskbarDisplayName(HWND p_Window)
        {
            ComPtr<IPropertyStore> properties;

            HRESULT hr = SHGetPropertyStoreForWindow(p_Window, IID_PPV_ARGS(&properties));
            if (FAILED(hr))
                return false;

            PROPVARIANT value;
            PropVariantInit(&value);

            hr = InitPropVariantFromString(L"QBank", &value);
            if (FAILED(hr))
                return false;

            hr = properties->SetValue(PKEY_AppUserModel_RelaunchDisplayNameResource, value);
            PropVariantClear(&value);

            if (FAILED(hr))
                return false;

            return SUCCEEDED(properties->Commit());
        }

        std::optional<std::wstring> OpenBankFile()
        {
            std::filesystem::path outPath;
            auto ret = FileDialog::Open({ { L"Bank Files (*.qbank)", L"*.qbank" },{ L"All Files (*.*)", L"*.*" } }, "", outPath);

            if (ret != FileDialogResult::SUCCESS)
                return std::nullopt;

            return outPath.generic_wstring();
        }

    } // namespace

    // =====================================================
    // [SECTION] OS defs
    // =====================================================

    std::filesystem::path QB::OS::GetExecutablePath()
    {
        wchar_t executablePath[MAX_PATH] = {};
        DWORD length                     = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
        if (length == 0 || length >= MAX_PATH)
            return std::filesystem::path();

        return std::filesystem::path(executablePath);
    }

    void OS::SetWindowIcon(GLFWwindow* p_Window)
    {
        HWND hwnd           = glfwGetWin32Window(p_Window);
        SetTaskbarDisplayName(hwnd);

        HINSTANCE hInstance = GetModuleHandle(NULL);
        HICON hIcon         = LoadIconW(hInstance, MAKEINTRESOURCE(IDI_APP_ICON));
        if (hIcon)
        {
            SendMessage(hwnd, WM_SETICON, ICON_BIG,    (LPARAM)hIcon);
            SendMessage(hwnd, WM_SETICON, ICON_SMALL,  (LPARAM)hIcon);
            SendMessage(hwnd, WM_SETICON, ICON_SMALL2, (LPARAM)hIcon);
        }
    }

    bool OS::RegisterTasks()
    {
        bool success = true;
        if (!RegisterQBankFileAssociation()) [[unlikely]]
        {
            std::cerr << "Failed to register QBank file association!\n";
            return false;
        }

        if (!InitializeWindowsJumpList()) [[unlikely]]
        {
            std::cerr << "Failed to initialize Windows Jump List!\n";
            success = false;
        }

        if (!UpdateWindowsJumpList()) [[unlikely]]
        {
            std::cerr << "Failed to update Windows Jump List!\n";
            success = false;
        }

        return success;
    }

    bool OS::LoadArguments()
    {
        auto& app      = Application::Get();

        int argc       = 0;
        LPWSTR* argv   = CommandLineToArgvW(GetCommandLineW(), &argc);

        bool success   = true;
        if (!HasNewWindowArgument(argc, argv))
        {
            if (HasOpenDialogArgument(argc, argv))
            {
                if (auto file       = OpenBankFile())
                {
                    auto absPath    = std::filesystem::absolute(*file).lexically_normal();
                    auto absPathStr = absPath.generic_string();

                    if (!absPathStr.empty() && std::filesystem::exists(absPathStr))
                    {
                        app.ImportBank(absPathStr);
                        app.ChangeBank(absPathStr);

                        if (app.GetCurrentBank())
                            AddRecentFile(absPath.generic_wstring());
                    }
                    else
                    {
                        std::cerr << "Failed to open the bank path, the file doesn't exist! " << absPathStr << "\n";
                        success = false;
                    }
                }
            }
            else if (auto bank  = ParseBankArgument(argc, argv))
            {
                auto absPath    = std::filesystem::absolute(*bank).lexically_normal();
                auto absPathStr = absPath.generic_string();

                if (!absPathStr.empty() && std::filesystem::exists(absPathStr))
                {
                    app.ImportBank(absPathStr);
                    app.ChangeBank(absPathStr);

                    if (app.GetCurrentBank())
                        AddRecentFile(absPath.generic_wstring());
                }
                else
                {
                    std::cerr << "Failed to open the bank path, the file doesn't exist! " << absPathStr << "\n";
                    success = false;
                }
            }
            else
                success = false;
        }


        if (argv)
            LocalFree(argv);

        return success;
    }


} // namespace QB