#include "Theme.h"

// lib
#include <imgui_internal.h>

// std
#include <iostream>



namespace QB::UI
{
    bool ThemeManager::SubmitTheme(const std::string& p_Name, const Theme& p_Theme)
    {
        if (s_Themes.find(p_Name) != s_Themes.end())
        {
            std::cerr << "This theme already exists!!!\n";
            return false;
        }

        s_Themes[p_Name] = p_Theme;
        return true;
    }

    bool ThemeManager::BindTheme(const std::string& p_Name)
    {
        auto it = s_Themes.find(p_Name);
        if (it == s_Themes.end())
            return false;

        BindThemeFunc(it->second);

        s_CurrentTheme = p_Name;
        return true;
    }

    const Theme& ThemeManager::GetCurrentTheme()
    {
        if (s_CurrentTheme.empty())
            return s_Themes["Default"];

        return s_Themes[s_CurrentTheme];
    }

    const Theme& ThemeManager::GetTheme(const std::string& p_Name)
    {
        if (auto it  = s_Themes.find(p_Name);
                 it != s_Themes.end())
        {
            return it->second;
        }

        return s_Themes["Default"];
    }

    void ThemeManager::BindThemeFunc(const Theme& p_Theme)
    {
        #define UI_BIND_COLOR_U32(name, color) style.Colors[name] = ImGui::ColorConvertU32ToFloat4(color);

        auto& style               = ImGui::GetStyle();

        static constexpr float rounding = 4.0f;
        style.FrameRounding             = rounding;
        style.GrabRounding              = rounding;
        style.ChildRounding             = rounding;
        style.DragDropTargetRounding    = rounding;
        style.ScrollbarRounding         = rounding;
        style.ImageRounding             = rounding;
        style.MenuItemRounding          = rounding;
        style.WindowRounding            = rounding;
        style.AntiAliasedFill           = p_Theme.AntiAliasedFill;
        style.AntiAliasedLines          = p_Theme.AntiAliasedLines;
        style.AntiAliasedLineEnds       = p_Theme.AntiAliasedLineEnds;

        UI_BIND_COLOR_U32(ImGuiCol_TabDimmed,                 p_Theme.TabBarBg         );
        UI_BIND_COLOR_U32(ImGuiCol_TabDimmedSelected,         p_Theme.TabBarBg         );
        UI_BIND_COLOR_U32(ImGuiCol_TabDimmedSelectedOverline, p_Theme.ItemActiveBg     );
        UI_BIND_COLOR_U32(ImGuiCol_Tab,                       p_Theme.TabBarBg         );
        UI_BIND_COLOR_U32(ImGuiCol_TabHovered,                p_Theme.TabBarBg         );
        UI_BIND_COLOR_U32(ImGuiCol_TabSelected,               p_Theme.TabBarBg         );
        UI_BIND_COLOR_U32(ImGuiCol_TabSelectedOverline,       p_Theme.ItemActiveBg     );
        UI_BIND_COLOR_U32(ImGuiCol_TitleBg,                   p_Theme.TabBarBg         );
        UI_BIND_COLOR_U32(ImGuiCol_TitleBgActive,             p_Theme.TabBarBg         );
        UI_BIND_COLOR_U32(ImGuiCol_TitleBgCollapsed,          p_Theme.TabBarBg         );
        UI_BIND_COLOR_U32(ImGuiCol_Header,                    p_Theme.WindowBg         );
        UI_BIND_COLOR_U32(ImGuiCol_HeaderHovered,             p_Theme.ItemHoveredBg    );
        UI_BIND_COLOR_U32(ImGuiCol_HeaderActive,              p_Theme.ItemActiveBg     );
        UI_BIND_COLOR_U32(ImGuiCol_TableHeaderBg,             p_Theme.ItemActiveBg     );
        UI_BIND_COLOR_U32(ImGuiCol_TableBorderStrong,         p_Theme.Border           );
        UI_BIND_COLOR_U32(ImGuiCol_TableBorderLight,          p_Theme.ItemBorder       );
        UI_BIND_COLOR_U32(ImGuiCol_TableRowBg,                IM_COL32(0, 0, 0, 0)     ); // Transparent
        UI_BIND_COLOR_U32(ImGuiCol_TableRowBgAlt,             p_Theme.ItemBg           );

        UI_BIND_COLOR_U32(ImGuiCol_DockingPreview,            p_Theme.ItemHoveredBg    );
        UI_BIND_COLOR_U32(ImGuiCol_DockingEmptyBg,            p_Theme.WindowBg         );
        UI_BIND_COLOR_U32(ImGuiCol_WindowBg,                  p_Theme.WindowBg         );
        UI_BIND_COLOR_U32(ImGuiCol_ChildBg,                   p_Theme.WindowBg         );
        UI_BIND_COLOR_U32(ImGuiCol_PopupBg,                   p_Theme.WindowBg         );
        UI_BIND_COLOR_U32(ImGuiCol_ScrollbarBg,               p_Theme.WindowBg         );
        UI_BIND_COLOR_U32(ImGuiCol_MenuBarBg,                 p_Theme.WindowBg         );

        UI_BIND_COLOR_U32(ImGuiCol_ResizeGrip,                p_Theme.Grip             );
        UI_BIND_COLOR_U32(ImGuiCol_ResizeGripHovered,         p_Theme.GripHovered      );
        UI_BIND_COLOR_U32(ImGuiCol_ResizeGripActive,          p_Theme.GripActive       );
        UI_BIND_COLOR_U32(ImGuiCol_Separator,                 p_Theme.Separator        );
        UI_BIND_COLOR_U32(ImGuiCol_SeparatorHovered,          p_Theme.SeparatorHovered );
        UI_BIND_COLOR_U32(ImGuiCol_SeparatorActive,           p_Theme.SeparatorActive  );
        UI_BIND_COLOR_U32(ImGuiCol_SliderGrab,                p_Theme.Grip             );
        UI_BIND_COLOR_U32(ImGuiCol_SliderGrabActive,          p_Theme.GripActive       );
        UI_BIND_COLOR_U32(ImGuiCol_ScrollbarGrab,             p_Theme.Grip             );
        UI_BIND_COLOR_U32(ImGuiCol_ScrollbarGrabHovered,      p_Theme.GripHovered      );
        UI_BIND_COLOR_U32(ImGuiCol_ScrollbarGrabActive,       p_Theme.GripActive       );

        UI_BIND_COLOR_U32(ImGuiCol_Border,                    p_Theme.Border           );
        UI_BIND_COLOR_U32(ImGuiCol_TreeLines,                 p_Theme.Border           );

        UI_BIND_COLOR_U32(ImGuiCol_Text,                      p_Theme.Text             );
        UI_BIND_COLOR_U32(ImGuiCol_TextLink,                  p_Theme.TextBrighter     );
        UI_BIND_COLOR_U32(ImGuiCol_TextDisabled,              p_Theme.TextDarker       );
        UI_BIND_COLOR_U32(ImGuiCol_TextSelectedBg,            p_Theme.ItemActiveBg     );

        UI_BIND_COLOR_U32(ImGuiCol_FrameBg,                   p_Theme.ItemBg           );
        UI_BIND_COLOR_U32(ImGuiCol_FrameBgHovered,            p_Theme.ItemHoveredBg    );
        UI_BIND_COLOR_U32(ImGuiCol_FrameBgActive,             p_Theme.ItemActiveBg     );

        UI_BIND_COLOR_U32(ImGuiCol_CheckMark,                 p_Theme.Mark             );
        UI_BIND_COLOR_U32(ImGuiCol_CheckboxSelectedBg,        p_Theme.ItemActiveBg     );
        UI_BIND_COLOR_U32(ImGuiCol_Button,                    p_Theme.ItemBg           );
        UI_BIND_COLOR_U32(ImGuiCol_ButtonHovered,             p_Theme.ItemHoveredBg    );
        UI_BIND_COLOR_U32(ImGuiCol_ButtonActive,              p_Theme.ItemActiveBg     );

        #undef UI_BIND_COLOR_U32
    }

    Theme Theme::GetLotusTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32(120,  62,  89, 255);
        theme.TitlebarItemBg        = IM_COL32(120,  62,  89, 255);
        theme.TitlebarItemHoveredBg = IM_COL32(145,  79, 108, 255);
        theme.TitlebarItemActiveBg  = IM_COL32(169, 105, 130, 255);
        theme.ItemBorder            = IM_COL32(220, 195, 199, 255);
        theme.ItemHoveredBorder     = IM_COL32(217, 143, 168, 255);
        theme.ItemActiveBorder      = IM_COL32(185, 104, 134, 255);
        theme.Grip                  = IM_COL32(185, 104, 134, 255);
        theme.GripHovered           = IM_COL32(217, 143, 168, 255);
        theme.GripActive            = IM_COL32(169, 105, 130, 255);
        theme.Mark                  = IM_COL32(201, 166,  83, 255);
        theme.TabBarBg              = IM_COL32(237, 222, 224, 255);
        theme.WindowBg              = IM_COL32(245, 240, 232, 255);
        theme.ItemBg                = IM_COL32(232, 196, 208, 255);
        theme.ItemHoveredBg         = IM_COL32(221, 170, 187, 255);
        theme.ItemActiveBg          = IM_COL32(205, 145, 168, 255);
        theme.MenuBarText           = IM_COL32(245, 240, 232, 255);
        theme.Text                  = IM_COL32( 78,  57,  66, 255);
        theme.TextBrighter          = IM_COL32(120,  62,  89, 255);
        theme.TextDarker            = IM_COL32(145, 119, 127, 255);
        theme.TextError             = IM_COL32(190,  75,  91, 255);
        theme.TextSuccess           = IM_COL32( 75, 190,  91, 255);
        theme.Border                = IM_COL32(213, 190, 194, 255);
        theme.Separator             = IM_COL32(220, 195, 199, 255);
        theme.SeparatorHovered      = IM_COL32(217, 143, 168, 255);
        theme.SeparatorActive       = IM_COL32(185, 104, 134, 255);
        return theme;
    }

    Theme Theme::GetVioletTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32( 48,  33,  63, 255);
        theme.TitlebarItemBg        = IM_COL32( 48,  33,  63, 255);
        theme.TitlebarItemHoveredBg = IM_COL32( 68,  48,  82, 255);
        theme.TitlebarItemActiveBg  = IM_COL32( 89,  64, 110, 255);
        theme.ItemBorder            = IM_COL32( 81,  68,  90, 255);
        theme.ItemHoveredBorder     = IM_COL32(146, 116, 168, 255);
        theme.ItemActiveBorder      = IM_COL32( 96,  65, 118, 255);
        theme.Grip                  = IM_COL32(118,  85, 143, 255);
        theme.GripHovered           = IM_COL32(146, 116, 168, 255);
        theme.GripActive            = IM_COL32( 96,  65, 118, 255);
        theme.Mark                  = IM_COL32(184, 154, 104, 255);
        theme.TabBarBg              = IM_COL32( 59,  48,  69, 255);
        theme.WindowBg              = IM_COL32( 33,  27,  39, 255);
        theme.ItemBg                = IM_COL32( 51,  40,  60, 255);
        theme.ItemHoveredBg         = IM_COL32( 70,  53,  79, 255);
        theme.ItemActiveBg          = IM_COL32 (89,  64, 100, 255);
        theme.MenuBarText           = IM_COL32(233, 225, 237, 255);
        theme.Text                  = IM_COL32(226, 217, 232, 255);
        theme.TextBrighter          = IM_COL32(199, 169, 219, 255);
        theme.TextDarker            = IM_COL32(169, 154, 175, 255);
        theme.TextError             = IM_COL32(217, 107, 120, 255);
        theme.TextSuccess           = IM_COL32(121, 184, 138, 255);
        theme.Border                = IM_COL32( 81,  68,  90, 255);
        theme.Separator             = IM_COL32( 81,  68,  90, 255);
        theme.SeparatorHovered      = IM_COL32(146, 116, 168, 255);
        theme.SeparatorActive       = IM_COL32( 96,  65, 118, 255);
        return theme;
    }

    Theme Theme::GetDarkTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32( 29,  30,  36, 255);
        theme.TitlebarItemBg        = IM_COL32( 29,  30,  36, 255);
        theme.TitlebarItemHoveredBg = IM_COL32( 47,  49,  59, 255);
        theme.TitlebarItemActiveBg  = IM_COL32( 63,  65,  78, 255);
        theme.ItemBorder            = IM_COL32( 64,  66,  79, 255);
        theme.ItemHoveredBorder     = IM_COL32(153, 129, 207, 255);
        theme.ItemActiveBorder      = IM_COL32(103,  81, 158, 255);
        theme.Grip                  = IM_COL32(125, 102, 181, 255);
        theme.GripHovered           = IM_COL32(153, 129, 207, 255);
        theme.GripActive            = IM_COL32(103,  81, 158, 255);
        theme.Mark                  = IM_COL32(153, 129, 207, 255);
        theme.TabBarBg              = IM_COL32( 39,  40,  48, 255);
        theme.WindowBg              = IM_COL32( 23,  24,  29, 255);
        theme.ItemBg                = IM_COL32( 39,  40,  48, 255);
        theme.ItemHoveredBg         = IM_COL32( 52,  54,  65, 255);
        theme.ItemActiveBg          = IM_COL32( 67,  69,  83, 255);
        theme.MenuBarText           = IM_COL32(245, 245, 250, 255);
        theme.Text                  = IM_COL32(222, 223, 230, 255);
        theme.TextBrighter          = IM_COL32(245, 245, 250, 255);
        theme.TextDarker            = IM_COL32(147, 149, 163, 255);
        theme.TextError             = IM_COL32(235,  90, 105, 255);
        theme.TextSuccess           = IM_COL32( 93, 190, 125, 255);
        theme.Border                = IM_COL32( 64,  66,  79, 255);
        theme.Separator             = IM_COL32( 64,  66,  79, 255);
        theme.SeparatorHovered      = IM_COL32(153, 129, 207, 255);
        theme.SeparatorActive       = IM_COL32(103,  81, 158, 255);
        return theme;
    }

    Theme Theme::GetLightTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32( 85,  86,  90, 255);
        theme.TitlebarItemBg        = IM_COL32( 85,  86,  90, 255);
        theme.TitlebarItemHoveredBg = IM_COL32(105, 107, 112, 255);
        theme.TitlebarItemActiveBg  = IM_COL32(123, 126, 132, 255);
        theme.ItemBorder            = IM_COL32(200, 201, 204, 255);
        theme.ItemHoveredBorder     = IM_COL32(146, 149, 155, 255);
        theme.ItemActiveBorder      = IM_COL32(102, 106, 114, 255);
        theme.Grip                  = IM_COL32(133, 137, 144, 255);
        theme.GripHovered           = IM_COL32(162, 165, 171, 255);
        theme.GripActive            = IM_COL32(104, 108, 115, 255);
        theme.Mark                  = IM_COL32(119, 123, 131, 255);
        theme.TabBarBg              = IM_COL32(229, 229, 231, 255);
        theme.WindowBg              = IM_COL32(241, 241, 242, 255);
        theme.ItemBg                = IM_COL32(225, 226, 228, 255);
        theme.ItemHoveredBg         = IM_COL32(211, 212, 215, 255);
        theme.ItemActiveBg          = IM_COL32(194, 196, 200, 255);
        theme.MenuBarText           = IM_COL32(248, 248, 249, 255);
        theme.Text                  = IM_COL32( 60,  61,  64, 255);
        theme.TextBrighter          = IM_COL32( 85,  86,  90, 255);
        theme.TextDarker            = IM_COL32(136, 138, 143, 255);
        theme.TextError             = IM_COL32(190,  65,  78, 255);
        theme.TextSuccess           = IM_COL32( 55, 150,  90, 255);
        theme.Border                = IM_COL32(200, 201, 204, 255);
        theme.Separator             = IM_COL32(200, 201, 204, 255);
        theme.SeparatorHovered      = IM_COL32(146, 149, 155, 255);
        theme.SeparatorActive       = IM_COL32(102, 106, 114, 255);
        return theme;
    }

    Theme Theme::GetOceanTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32( 36,  68,  93, 255);
        theme.TitlebarItemBg        = IM_COL32( 36,  68,  93, 255);
        theme.TitlebarItemHoveredBg = IM_COL32( 49,  94, 120, 255);
        theme.TitlebarItemActiveBg  = IM_COL32( 65, 119, 143, 255);
        theme.ItemBorder            = IM_COL32(181, 207, 209, 255);
        theme.ItemHoveredBorder     = IM_COL32( 75, 154, 165, 255);
        theme.ItemActiveBorder      = IM_COL32( 43, 112, 130, 255);
        theme.Grip                  = IM_COL32( 56, 135, 151, 255);
        theme.GripHovered           = IM_COL32( 75, 154, 165, 255);
        theme.GripActive            = IM_COL32( 43, 112, 130, 255);
        theme.Mark                  = IM_COL32( 56, 135, 151, 255);
        theme.TabBarBg              = IM_COL32(194, 222, 224, 255);
        theme.WindowBg              = IM_COL32(235, 244, 245, 255);
        theme.ItemBg                = IM_COL32(194, 222, 224, 255);
        theme.ItemHoveredBg         = IM_COL32(166, 209, 213, 255);
        theme.ItemActiveBg          = IM_COL32(132, 190, 198, 255);
        theme.MenuBarText           = IM_COL32(245, 250, 250, 255);
        theme.Text                  = IM_COL32( 40,  61,  71, 255);
        theme.TextBrighter          = IM_COL32( 36,  92, 112, 255);
        theme.TextDarker            = IM_COL32(112, 139, 143, 255);
        theme.TextError             = IM_COL32(190,  65,  78, 255);
        theme.TextSuccess           = IM_COL32( 65, 145, 100, 255);
        theme.Border                = IM_COL32(181, 207, 209, 255);
        theme.Separator             = IM_COL32(181, 207, 209, 255);
        theme.SeparatorHovered      = IM_COL32( 75, 154, 165, 255);
        theme.SeparatorActive       = IM_COL32( 43, 112, 130, 255);
        return theme;
    }

    Theme Theme::GetForestTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32( 52,  75,  59, 255);
        theme.TitlebarItemBg        = IM_COL32( 52,  75,  59, 255);
        theme.TitlebarItemHoveredBg = IM_COL32( 70, 101,  77, 255);
        theme.TitlebarItemActiveBg  = IM_COL32( 88, 125,  94, 255);
        theme.ItemBorder            = IM_COL32(192, 207, 186, 255);
        theme.ItemHoveredBorder     = IM_COL32(132, 166, 119, 255);
        theme.ItemActiveBorder      = IM_COL32( 80, 119,  73, 255);
        theme.Grip                  = IM_COL32(104, 143,  92, 255);
        theme.GripHovered           = IM_COL32(132, 166, 119, 255);
        theme.GripActive            = IM_COL32( 80, 119,  73, 255);
        theme.Mark                  = IM_COL32(104, 143,  92, 255);
        theme.TabBarBg              = IM_COL32(210, 224, 204, 255);
        theme.WindowBg              = IM_COL32(239, 244, 235, 255);
        theme.ItemBg                = IM_COL32(210, 224, 204, 255);
        theme.ItemHoveredBg         = IM_COL32(187, 210, 180, 255);
        theme.ItemActiveBg          = IM_COL32(160, 190, 151, 255);
        theme.MenuBarText           = IM_COL32(245, 249, 241, 255);
        theme.Text                  = IM_COL32( 47,  62,  48, 255);
        theme.TextBrighter          = IM_COL32( 52,  91,  58, 255);
        theme.TextDarker            = IM_COL32(116, 137, 113, 255);
        theme.TextError             = IM_COL32(190,  65,  78, 255);
        theme.TextSuccess           = IM_COL32( 65, 135,  75, 255);
        theme.Border                = IM_COL32(192, 207, 186, 255);
        theme.Separator             = IM_COL32(192, 207, 186, 255);
        theme.SeparatorHovered      = IM_COL32(132, 166, 119, 255);
        theme.SeparatorActive       = IM_COL32( 80, 119,  73, 255);
        return theme;
    }

    Theme Theme::GetTerracottaTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32(117,  71,  56, 255);
        theme.TitlebarItemBg        = IM_COL32(117,  71,  56, 255);
        theme.TitlebarItemHoveredBg = IM_COL32(145,  88,  68, 255);
        theme.TitlebarItemActiveBg  = IM_COL32(169, 106,  82, 255);
        theme.ItemBorder            = IM_COL32(213, 190, 173, 255);
        theme.ItemHoveredBorder     = IM_COL32(207, 139,  99, 255);
        theme.ItemActiveBorder      = IM_COL32(155,  87,  57, 255);
        theme.Grip                  = IM_COL32(181, 111,  76, 255);
        theme.GripHovered           = IM_COL32(207, 139,  99, 255);
        theme.GripActive            = IM_COL32(155,  87,  57, 255);
        theme.Mark                  = IM_COL32(181, 111,  76, 255);
        theme.TabBarBg              = IM_COL32(230, 210, 190, 255);
        theme.WindowBg              = IM_COL32(247, 239, 229, 255);
        theme.ItemBg                = IM_COL32(230, 210, 190, 255);
        theme.ItemHoveredBg         = IM_COL32(218, 187, 162, 255);
        theme.ItemActiveBg          = IM_COL32(201, 158, 129, 255);
        theme.MenuBarText           = IM_COL32(250, 244, 235, 255);
        theme.Text                  = IM_COL32( 73,  53,  44, 255);
        theme.TextBrighter          = IM_COL32(130,  73,  51, 255);
        theme.TextDarker            = IM_COL32(146, 121, 107, 255);
        theme.TextError             = IM_COL32(190,  65,  78, 255);
        theme.TextSuccess           = IM_COL32( 70, 140,  83, 255);
        theme.Border                = IM_COL32(213, 190, 173, 255);
        theme.Separator             = IM_COL32(213, 190, 173, 255);
        theme.SeparatorHovered      = IM_COL32(207, 139,  99, 255);
        theme.SeparatorActive       = IM_COL32(155,  87,  57, 255);
        return theme;
    }
    
    Theme Theme::GetMidnightTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32( 17,  27,  50, 255);
        theme.TitlebarItemBg        = IM_COL32( 17,  27,  50, 255);
        theme.TitlebarItemHoveredBg = IM_COL32( 29,  43,  76, 255);
        theme.TitlebarItemActiveBg  = IM_COL32( 43,  62, 103, 255);
        theme.ItemBorder            = IM_COL32( 54,  68,  94, 255);
        theme.ItemHoveredBorder     = IM_COL32(120, 155, 213, 255);
        theme.ItemActiveBorder      = IM_COL32( 68, 100, 158, 255);
        theme.Grip                  = IM_COL32( 91, 125, 184, 255);
        theme.GripHovered           = IM_COL32(120, 155, 213, 255);
        theme.GripActive            = IM_COL32( 68, 100, 158, 255);
        theme.Mark                  = IM_COL32(120, 155, 213, 255);
        theme.TabBarBg              = IM_COL32( 29,  42,  65, 255);
        theme.WindowBg              = IM_COL32( 15,  21,  35, 255);
        theme.ItemBg                = IM_COL32( 29,  42,  65, 255);
        theme.ItemHoveredBg         = IM_COL32( 41,  58,  87, 255);
        theme.ItemActiveBg          = IM_COL32( 54,  74, 108, 255);
        theme.MenuBarText           = IM_COL32(245, 247, 255, 255);
        theme.Text                  = IM_COL32(218, 226, 241, 255);
        theme.TextBrighter          = IM_COL32(245, 247, 255, 255);
        theme.TextDarker            = IM_COL32(139, 154, 180, 255);
        theme.TextError             = IM_COL32(235,  90, 105, 255);
        theme.TextSuccess           = IM_COL32( 93, 190, 125, 255);
        theme.Border                = IM_COL32( 54,  68,  94, 255);
        theme.Separator             = IM_COL32( 54,  68,  94, 255);
        theme.SeparatorHovered      = IM_COL32(120, 155, 213, 255);
        theme.SeparatorActive       = IM_COL32( 68, 100, 158, 255);
        return theme;
    }
    
    Theme Theme::GetSakuraTheme()
    {
        Theme theme;
        theme.TitlebarBg            = IM_COL32(156,  82, 107, 255);
        theme.TitlebarItemBg        = IM_COL32(156,  82, 107, 255);
        theme.TitlebarItemHoveredBg = IM_COL32(184, 105, 132, 255);
        theme.TitlebarItemActiveBg  = IM_COL32(205, 130, 155, 255);
        theme.ItemBorder            = IM_COL32(224, 193, 203, 255);
        theme.ItemHoveredBorder     = IM_COL32(225, 148, 173, 255);
        theme.ItemActiveBorder      = IM_COL32(181,  89, 123, 255);
        theme.Grip                  = IM_COL32(207, 117, 148, 255);
        theme.GripHovered           = IM_COL32(225, 148, 173, 255);
        theme.GripActive            = IM_COL32(181,  89, 123, 255);
        theme.Mark                  = IM_COL32(207, 117, 148, 255);
        theme.TabBarBg              = IM_COL32(245, 218, 226, 255);
        theme.WindowBg              = IM_COL32(255, 244, 247, 255);
        theme.ItemBg                = IM_COL32(245, 218, 226, 255);
        theme.ItemHoveredBg         = IM_COL32(235, 192, 207, 255);
        theme.ItemActiveBg          = IM_COL32(220, 162, 184, 255);
        theme.MenuBarText           = IM_COL32(255, 244, 247, 255);
        theme.Text                  = IM_COL32( 76,  48,  58, 255);
        theme.TextBrighter          = IM_COL32(156,  82, 107, 255);
        theme.TextDarker            = IM_COL32(153, 119, 130, 255);
        theme.TextError             = IM_COL32(190,  65,  78, 255);
        theme.TextSuccess           = IM_COL32( 75, 155,  95, 255);
        theme.Border                = IM_COL32(224, 193, 203, 255);
        theme.Separator             = IM_COL32(224, 193, 203, 255);
        theme.SeparatorHovered      = IM_COL32(225, 148, 173, 255);
        theme.SeparatorActive       = IM_COL32(181,  89, 123, 255);
        return theme;
    }

} // namespace QB::UI