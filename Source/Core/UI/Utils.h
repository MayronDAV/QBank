#pragma once
#include "Image.h"
#include "Definitions.h"

// lib
#include <imgui.h>
#include <imgui_internal.h>

// std
#include <string>



namespace QB::UI
{
    inline constexpr float PADDING               = 6.0f;
    inline constexpr float QUESTION_IMAGE_HEIGHT = 100.0f;
    inline constexpr float SIDEBAR_WIDTH         = 40.0f;
    inline constexpr float TITLEBAR_HEIGHT       = 58.0f;

    void ShiftCursorX(float p_Distance);
    void ShiftCursorY(float p_Distance);
    void ShiftCursor(float p_X, float p_Y);

    void  DrawCategoryButtons(std::string& p_Categories, float p_Width, std::string& p_Selected, std::vector<int>& p_FilteredQuestions, bool p_IsTopBar = false, bool p_Editable = true, bool p_FilterIfNeeded = true);
    void  DrawCategoryButtons(std::string& p_Categories, float p_Width, bool p_Editable = true, bool p_FilterIfNeeded = true);
    void  DrawCategoryTexts(const std::string& p_Categories, float p_Width, bool p_AddSeparator = false);
    int   CalculateCategoryLineCount(const std::string& p_Categories, float p_Width);
    float CalculateCategoryButtonsHeight(const std::string& p_Categories, float p_Width);
    float CalculateWrappedTextHeight(const std::string& p_Text, float p_Width, float p_Padding = PADDING);
    float CalculateQuestionDetailsHeight(const Question& p_Question, float p_Width);

    void  AddText(ImDrawList* p_DrawList, const ImVec2& p_Pos, const ImVec2& p_Size, ImU32 p_Color, const char* p_Text, float p_Padding = PADDING);
    void  AddTextRotated(ImDrawList* p_DrawList, const ImVec2& p_Pos, ImU32 p_Color, const char* p_Text, float p_Angle);
    bool  VerticalButton(const char* p_Label, const ImVec2& p_Size, bool p_Selected = false);
    bool  ImageSelectButton(const std::shared_ptr<Image>& p_Image, const ImVec2& p_Size, bool& p_OutRemoveClicked, bool p_AddRemoveButton = true, float p_Rounding = 4.0f, float p_ButtonSize = 20.0f, float p_ButtonPadding = 4.0f);
    bool  CustomButton(const char* p_Text, const ImVec2& p_Size, float p_Rounding = 4.0f, float p_TextPadding = 8.0f);
    bool  ImageButton(const char* p_Text, const std::shared_ptr<Image>& p_Image, const ImVec2& p_Size, bool p_AddText = false, float p_Rounding = 4.0f, float p_TextPadding = 8.0f);
    bool  ImageButtonN(const std::shared_ptr<Image>& p_Image, const ImVec2& p_Size, const ImVec2& p_ImageSize, bool p_AddBorder = false, bool p_AddBg = false, float p_Rounding = 4.0f);

    ImU32 ColorWithMultipliedValue(const ImColor& p_Color, float p_Multiplier);

    ImRect GetItemRect();
    ImRect RectExpanded(const ImRect& p_Rect, const ImVec2& p_Size);
    ImRect RectOffset(const ImRect& p_Rect, float p_X, float p_Y);
    ImRect RectOffset(const ImRect& p_Rect, ImVec2 p_XY);

    void DrawButtonImage(const std::shared_ptr<Image>& p_Image, ImU32 p_TintNormal, ImU32 p_TintHovered, ImU32 p_TintPressed, ImVec2 p_RectMin, ImVec2 p_RectMax);
    void DrawButtonImage(const std::shared_ptr<Image>& p_Image, ImU32 p_TintNormal, ImU32 p_TintHovered, ImU32 p_TintPressed, ImRect p_Rectangle);
    void DrawButtonImage(const std::shared_ptr<Image>& p_Image, ImU32 p_TintNormal, ImU32 p_TintHovered, ImU32 p_TintPressed);

    void RenderWindowOuterBorders(ImGuiWindow* p_Window, float p_BorderSize = 1.0f);

    bool BeginMenubar(const ImRect& p_BarRectangle);
    void EndMenubar();
    bool BeginMenu(const char* p_Text, const char* p_Icon = nullptr, float p_Rounding = 4.0f, bool p_Enabled = true);
    bool MenuItem(const char* p_Text, const char* p_Icon = nullptr, const char* p_Shortcut = nullptr, float p_Rounding = 4.0f, bool p_Selected = false, bool p_Enabled = true);

} // namespace QB::UI