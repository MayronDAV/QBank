#pragma once

// lib
#include <imgui.h>

// std
#include <string>
#include <unordered_map>
#include <functional>



namespace QB::UI
{
    struct Theme
    {
        // Titlebar
        ImU32 TitlebarBg;
        ImU32 TitlebarItemBg;
        ImU32 TitlebarItemHoveredBg;
        ImU32 TitlebarItemActiveBg;

        // Borders
        ImU32 ItemBorder;
        ImU32 ItemHoveredBorder;
        ImU32 ItemActiveBorder;

        // Sliders / Progress / Selection
        ImU32 Grip;
        ImU32 GripHovered;
        ImU32 GripActive;
        ImU32 Mark;

        // Main interface
        ImU32 TabBarBg;
        ImU32 WindowBg;

        ImU32 ItemBg;
        ImU32 ItemHoveredBg;
        ImU32 ItemActiveBg;

        // Text
        ImU32 MenuBarText;
        ImU32 Text;
        ImU32 TextBrighter;
        ImU32 TextDarker;
        ImU32 TextError;
        ImU32 TextSuccess;

        // General borders and separators
        ImU32 Border;
        ImU32 Separator;
        ImU32 SeparatorHovered;
        ImU32 SeparatorActive;

        // Anti-aliasing
        bool AntiAliasedLines       = true;
        bool AntiAliasedLineEnds    = true;
        bool AntiAliasedFill        = true;

        Theme()             = default;
        Theme(const Theme&) = default;
        ~Theme()            = default;

        // Initial Themes

        static Theme GetLotusTheme();
        static Theme GetVioletTheme();
        static Theme GetDarkTheme();
        static Theme GetLightTheme();
        static Theme GetOceanTheme();
        static Theme GetForestTheme();
        static Theme GetTerracottaTheme();
        static Theme GetMidnightTheme();
        static Theme GetSakuraTheme();
    };

    class ThemeManager
    {
        public:
            static bool SubmitTheme(const std::string& p_Name, const Theme& p_Theme);
            static bool BindTheme(const std::string& p_Name);

            inline static std::string GetCurrentThemeName() { return s_CurrentTheme; }
            static const Theme& GetCurrentTheme();

            static const Theme& GetTheme(const std::string& p_Name);
            inline static const std::unordered_map<std::string, Theme>& GetThemes() { return s_Themes; }

        private:
            static void BindThemeFunc(const Theme& p_Theme);

            inline static std::string s_CurrentTheme = "";
            inline static std::unordered_map<std::string, Theme> s_Themes;
    };

} // namespace QB::UI