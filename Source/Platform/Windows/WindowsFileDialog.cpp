#include "FileDialog.h"

#include <Windows.h>
#include <commdlg.h>
#include <shlobj.h>



namespace QB
{
    namespace
    {
        std::vector<wchar_t> BuildFilter(const FilterList& p_Filters)
        {
            if (p_Filters.empty())
                return {};

            std::vector<wchar_t> buffer;
            for (const auto& [name, pattern] : p_Filters)
            {
                buffer.insert(buffer.end(), name.begin(), name.end());
                buffer.push_back('\0');

                buffer.insert(buffer.end(), pattern.begin(), pattern.end());
                buffer.push_back('\0');
            }

            buffer.push_back('\0'); // double null terminator
            return buffer;
        }

    } // namespace

    FileDialogResult FileDialog::Open(const FilterList& p_FilterList, const std::filesystem::path& p_DefaultPath, std::filesystem::path& p_OutPath)
    {
        OPENFILENAMEW ofn;
        wchar_t szFile[260] = { 0 };

        auto filterList     = BuildFilter(p_FilterList);

        ZeroMemory(&ofn, sizeof(ofn));
        ofn.lStructSize     = sizeof(ofn);
        ofn.hwndOwner       = nullptr;
        ofn.lpstrFile       = szFile;
        ofn.nMaxFile        = sizeof(szFile);
        ofn.lpstrFilter     = filterList.empty() ? L"All Files\0*.*\0\0" : filterList.data();
        ofn.nFilterIndex    = 1;
        ofn.lpstrInitialDir = p_DefaultPath.empty() ? nullptr : p_DefaultPath.generic_wstring().c_str();
        ofn.Flags           = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

        if (GetOpenFileNameW(&ofn) == TRUE)
        {
            p_OutPath       = ofn.lpstrFile;
            return FileDialogResult::SUCCESS;
        }

        return FileDialogResult::CANCEL;
    }

    FileDialogResult FileDialog::OpenMultiple(const FilterList& p_FilterList, const std::filesystem::path& p_DefaultPath, std::vector<std::filesystem::path>& p_OutPaths)
    {
        OPENFILENAMEW ofn;
        wchar_t szFile[1024] = { 0 };

        auto filterList      = BuildFilter(p_FilterList);

        ZeroMemory(&ofn, sizeof(ofn));
        ofn.lStructSize      = sizeof(ofn);
        ofn.hwndOwner        = nullptr;
        ofn.lpstrFile        = szFile;
        ofn.nMaxFile         = sizeof(szFile);
        ofn.lpstrFilter      = filterList.empty() ? L"All Files\0*.*\0\0" : filterList.data();
        ofn.nFilterIndex     = 1;
        ofn.lpstrInitialDir  = p_DefaultPath.empty() ? nullptr : p_DefaultPath.generic_wstring().c_str();
        ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_ALLOWMULTISELECT | OFN_EXPLORER;

        if (GetOpenFileNameW(&ofn) == TRUE)
        {
            wchar_t* p            = szFile;
            std::filesystem::path directory(p);
            p                    += directory.string().size() + 1;

            while (*p)
            {
                std::filesystem::path file(p);
                p_OutPaths.push_back(directory / file);
                p                += file.string().size() + 1;
            }

            if (p_OutPaths.empty())
                p_OutPaths.push_back(szFile);

            return FileDialogResult::SUCCESS;
        }

        return FileDialogResult::CANCEL;
    }

    FileDialogResult FileDialog::Save(const FilterList& p_FilterList, const std::filesystem::path& p_DefaultPath, std::filesystem::path& p_OutPath)
    {
        OPENFILENAMEW ofn;
        wchar_t szFile[260] = { 0 };

        auto filterList     = BuildFilter(p_FilterList);

        ZeroMemory(&ofn, sizeof(ofn));
        ofn.lStructSize     = sizeof(ofn);
        ofn.hwndOwner       = nullptr;
        ofn.lpstrFile       = szFile;
        ofn.nMaxFile        = sizeof(szFile);
        ofn.lpstrFilter     = filterList.empty() ? L"All Files\0*.*\0\0" : filterList.data();
        ofn.nFilterIndex    = 1;
        ofn.lpstrInitialDir = p_DefaultPath.empty() ? nullptr : p_DefaultPath.c_str();
        ofn.Flags           = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT;

        if (GetSaveFileNameW(&ofn) == TRUE)
        {
            p_OutPath = ofn.lpstrFile;
            return FileDialogResult::SUCCESS;
        }

        return FileDialogResult::CANCEL;
    }

    FileDialogResult FileDialog::PickFolder(const std::filesystem::path& p_DefaultPath, std::filesystem::path& p_OutPath)
    {
        BROWSEINFOW bi;
        ZeroMemory(&bi, sizeof(bi));
        bi.hwndOwner      = nullptr;
        bi.pszDisplayName = new wchar_t[MAX_PATH];
        bi.lpszTitle      = L"Select a folder";
        bi.ulFlags        = BIF_RETURNONLYFSDIRS | BIF_USENEWUI;

        if (!p_DefaultPath.empty())
        {
            bi.lParam = reinterpret_cast<LPARAM>(p_DefaultPath.c_str());
            bi.lpfn   = [](HWND hwnd, UINT uMsg, LPARAM lParam, LPARAM lpData)
            {
                if (uMsg == BFFM_INITIALIZED)
                    SendMessage(hwnd, BFFM_SETSELECTION, TRUE, lpData);
                return 0;
            };
        }

        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (pidl != nullptr)
        {
            wchar_t path[MAX_PATH];
            if (SHGetPathFromIDListW(pidl, path))
            {
                p_OutPath = path;
                delete[] bi.pszDisplayName;
                return FileDialogResult::SUCCESS;
            }

            CoTaskMemFree(pidl);
        }

        delete[] bi.pszDisplayName;
        return FileDialogResult::CANCEL;
    }

} // namespace QB