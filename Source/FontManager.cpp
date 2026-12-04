#include "FontManager.h"

// std
#include <iostream>



namespace QB
{
    ImFont* FontManager::GetFont(const std::string& p_Name)
    {
        auto it = s_Fonts.find(p_Name);
        if (it == s_Fonts.end())
        {
            std::cerr << "Unknown name: '" << p_Name << "'!\n";
            return nullptr;
        }

        return s_Fonts[p_Name];
    }

    void FontManager::AppendFont(const std::string& p_Name, ImFont* p_Font)
    {
        s_Fonts[p_Name] = p_Font;
    }

    void FontManager::EraseFont(const std::string& p_Name)
    {
        auto it = s_Fonts.find(p_Name);
        if (it == s_Fonts.end())
        {
            std::cerr << "Font with name '" << p_Name << "' does not exist!\n";
            return;
        }

        s_Fonts.erase(p_Name);
    }

    void FontManager::PushFont(const std::string& p_Name)
    {
        if (!s_CurrentPushedFont.empty())
        {
            std::cerr << "A font is already pushed! Pop it first before pushing another one!\n";
            return;
        }

        auto it = s_Fonts.find(p_Name);
        if (it == s_Fonts.end())
        {
            std::cerr << "Unknown name: '" << p_Name << "'!\n";
            return;
        }

        ImGui::PushFont(s_Fonts[p_Name]);
        s_CurrentPushedFont = p_Name;
    }

    void FontManager::PopFont()
    {
        if (s_CurrentPushedFont.empty())
        {
            std::cerr << "No font is currently pushed!\n";
            return;
        }

        ImGui::PopFont();
        s_CurrentPushedFont = "";
    }

    void FontManager::SetDefaultFont(const std::string& p_Name)
    {
        auto it = s_Fonts.find(p_Name);
        if (it == s_Fonts.end())
        {
            std::cerr << "Unknown name: '" << p_Name << "'!\n";
            return;
        }

        ImGuiIO& io    = ImGui::GetIO();
        io.FontDefault = s_Fonts[p_Name];
    }

    void FontManager::SetDefaultFont(const std::string& p_Name, ImFont* p_Font)
    {
        AppendFont(p_Name, p_Font);
        SetDefaultFont(p_Name);
    }

} // namespace QB
