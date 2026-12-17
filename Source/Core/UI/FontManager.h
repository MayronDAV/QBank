#pragma once

// lib
#include <imgui.h>

// std
#include <unordered_map>
#include <string>



namespace QB
{
    class FontManager
    {
        public:
            static ImFont* GetFont(const std::string& p_Name);

            static void AppendFont(const std::string& p_Name, ImFont* p_Font);
            static void EraseFont(const std::string& p_Name);

            static void PushFont(const std::string& p_Name);
            static void PopFont();

            static void SetDefaultFont(const std::string& p_Name);
            static void SetDefaultFont(const std::string& p_Name, ImFont* p_Font);

        private:
            inline static std::unordered_map<std::string, ImFont*> s_Fonts;
            inline static std::string s_CurrentPushedFont = "";
    };

} // namespace QB