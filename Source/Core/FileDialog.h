#pragma once

// std
#include <string>
#include <vector>
#include <filesystem>



namespace QB
{
    enum class FileDialogResult
    {
        SUCCESS,
        FAILED,
        CANCEL
    };

    using FilterList = std::vector<std::pair<std::wstring, std::wstring>>; // { "Description", "*.ext" }

    class FileDialog
    {
        public:
            static FileDialogResult Open(const FilterList& p_FilterList,         const std::filesystem::path& p_DefaultPath, std::filesystem::path& p_OutPath);
            static FileDialogResult OpenMultiple(const FilterList& p_FilterList, const std::filesystem::path& p_DefaultPath, std::vector<std::filesystem::path>& p_OutPaths);
            static FileDialogResult Save(const FilterList& p_FilterList,         const std::filesystem::path& p_DefaultPath, std::filesystem::path& p_OutPath);
            static FileDialogResult PickFolder(const std::filesystem::path& p_DefaultPath, std::filesystem::path& p_OutPath);
    };

} // namespace QB