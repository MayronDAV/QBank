#include "Utils.h"
#include "FontManager.h"
#include "Application.h"
#include "UI/Theme.h"
#include "UI/MaterialDesignIcons.h"

// std
#include <iostream>
#include <sstream>



namespace QB::UI
{
    namespace
    {
        static bool IsRootOfOpenMenuSet()
        {
            ImGuiContext& g     = *GImGui;
            ImGuiWindow* window = g.CurrentWindow;

            if ((g.OpenPopupStack.Size <= g.BeginPopupStack.Size) || (window->Flags & ImGuiWindowFlags_ChildMenu))
                return false;

            const ImGuiPopupData* upper_popup = &g.OpenPopupStack[g.BeginPopupStack.Size];
            if (window->DC.NavLayerCurrent != upper_popup->ParentNavLayer)
                return false;

            return upper_popup->Window && (upper_popup->Window->Flags & ImGuiWindowFlags_ChildMenu) && ImGui::IsWindowChildOf(upper_popup->Window, window, true, false);
        }

    } // namespace

    void ShiftCursorX(float p_Distance)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + p_Distance);
    }

    void ShiftCursorY(float p_Distance)
    {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + p_Distance);
    }

    void ShiftCursor(float p_X, float p_Y)
    {
        const ImVec2 cursor = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(cursor.x + p_X, cursor.y + p_Y));
    }

    void DrawCategoryButtons(std::string& p_Categories, float p_Width, std::string& p_Selected, std::vector<int>& p_FilteredQuestions, bool p_IsTopBar, bool p_Editable, bool p_FilterIfNeeded)
    {
        auto bank               = Application::Get().GetCurrentBank();
        if (!bank) return;

        std::stringstream ss(p_Categories);
        const ImGuiStyle& style = ImGui::GetStyle();
        const float spacing     = style.ItemSpacing.x; std::string category;
        float lineWidth         = 0.0f;

        auto hasCategory = [](const std::string& p_Categories, const std::string& p_Category)
        {
            std::stringstream ss(p_Categories);
            std::string current;

            while (std::getline(ss, current, ';'))
            {
                if (current == p_Category)
                    return true;
            }

            return false;
        };

        auto removeCategory = [](std::string& p_Categories, const std::string& p_Category)
        {
            std::stringstream ss(p_Categories);

            std::string current;
            std::string result;

            while (std::getline(ss, current, ';'))
            {
                if (current == p_Category)
                    continue;

                if (!result.empty())
                    result += ';';

                result += current;
            }

            p_Categories = std::move(result);
        };

        bool first        = true;
        std::string categoryToDelete = "";
        while (std::getline(ss, category, ';'))
        {
            bool selected = p_Selected.empty() ? false : p_Selected == category && p_IsTopBar;
            bool pushed   = selected;
            if (selected)
                FontManager::PushFont("Bold");

            const ImVec2 textSize     = ImGui::CalcTextSize(category.c_str());
            const float buttonWidth   = textSize.x + style.FramePadding.x * 2.0f;
            const float requiredWidth = first ? buttonWidth : spacing + buttonWidth;
            if (!first && lineWidth + requiredWidth > p_Width)
                lineWidth             = buttonWidth;
            else
            {
                if (!first)
                    ImGui::SameLine();
                lineWidth += requiredWidth;
            }

            ImGui::PushID(category.c_str());

            if (ImGui::Button(category.c_str(), ImVec2(buttonWidth, 0.0f)) && p_FilterIfNeeded)
            {
                p_FilteredQuestions.clear();
                if (!selected && bank)
                {
                    for (size_t i = 0; i < bank->Questions.size(); i++)
                    {
                        auto& question = bank->Questions[i];
                        if (hasCategory(question.Categories, category))
                        {
                            p_FilteredQuestions.push_back((int)i);
                        }
                    }
                }
                p_Selected = selected ? "" : category;
            }

            if (pushed)
                FontManager::PopFont();

            if (p_Editable && ImGui::BeginPopupContextItem())
            {
                if (MenuItem(p_IsTopBar ? "Deletar" : "Remover", p_IsTopBar ? ICON_MDI_DELETE_FOREVER : ICON_MDI_DELETE))
                {
                    categoryToDelete = category;
                }

                ImGui::EndPopup();
            }

            ImGui::PopID();
            first = false;
        }

        if (p_Editable && !categoryToDelete.empty())
        {
            if (p_IsTopBar)
            {
                if (p_Selected == categoryToDelete && p_FilterIfNeeded)
                {
                    p_Selected = "";
                    p_FilteredQuestions.clear();
                }

                for (auto& question : bank->Questions)
                {
                    if (hasCategory(question.Categories, categoryToDelete))
                    {
                        removeCategory(question.Categories, categoryToDelete);
                    }
                }
            }

            removeCategory(p_Categories, categoryToDelete);
        }
    }

    void DrawCategoryButtons(std::string& p_Categories, float p_Width, bool p_Editable, bool p_FilterIfNeeded)
    {
        std::string categorySelected = "";
        std::vector<int> filteredQuestions;
        DrawCategoryButtons(p_Categories, p_Width, categorySelected, filteredQuestions, false, p_Editable, p_FilterIfNeeded);
    }

    void DrawCategoryTexts(const std::string& p_Categories, float p_Width, bool p_AddSeparator)
    {
        std::stringstream ss(p_Categories);
        const ImGuiStyle& style = ImGui::GetStyle();
        const float spacing     = style.ItemSpacing.x; std::string category;
        float lineWidth         = 0.0f;

        bool first                    = true;
        while (std::getline(ss, category, ';'))
        {
            const ImVec2 textSize     = ImGui::CalcTextSize(category.c_str());
            const float textWidth     = textSize.x /* + style.FramePadding.x * 2.0f */;
            const float requiredWidth = first ? textWidth : spacing + textWidth;
            if (!first && lineWidth + requiredWidth > p_Width)
                lineWidth             = textWidth;
            else
            {
                if (!first)
                    ImGui::SameLine();

                if (!first && p_AddSeparator)
                {
                    ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
                    ImGui::SameLine();
                }
                lineWidth += requiredWidth;
            }


            ImGui::Text(category.c_str());
            first = false;
        }
    }

    int CalculateCategoryLineCount(const std::string& p_Categories, float p_Width)
    {
        std::stringstream ss(p_Categories);
        const ImGuiStyle& style = ImGui::GetStyle();
        const float spacing     = style.ItemSpacing.x;
        float lineWidth         = 0.0f;
        int lineCount           = 1;
        bool first              = true;
        std::string category;

        while (std::getline(ss, category, ';'))
        {
            if (category.empty())
                continue;

            const ImVec2 textSize     = ImGui::CalcTextSize(category.c_str());
            const float buttonWidth   = textSize.x + style.FramePadding.x * 2.0f;
            const float requiredWidth = first ? buttonWidth : spacing + buttonWidth;

            if (!first && lineWidth + requiredWidth > p_Width)
            {
                ++lineCount;
                lineWidth  = buttonWidth;
            }
            else
                lineWidth += requiredWidth;
            first          = false;
        }

        return first ? 0 : lineCount;
    }

    float CalculateCategoryButtonsHeight(const std::string& p_Categories, float p_Width)
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        int lineCount           = CalculateCategoryLineCount(p_Categories, p_Width);
        float height            = lineCount * ImGui::GetFrameHeight() + (lineCount - 1) * style.ItemSpacing.y;
        return height;
    }

    float CalculateWrappedTextHeight(const std::string& p_Text, float p_Width, float p_Padding)
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        const float textWidth   = p_Width - style.ChildBorderSize * 2.0f - p_Padding * 2.0f;
        const ImVec2 textSize   = ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, textWidth, p_Text.c_str());

        return textSize.y + p_Padding * 2.0f + style.ChildBorderSize * 2.0f;
    }

    float CalculateQuestionDetailsHeight(const Question& p_Question, float p_Width)
    {
        const ImGuiStyle& style        = ImGui::GetStyle();
        const float childBorder        = style.ChildBorderSize;
        const float itemSpacingY       = style.ItemSpacing.y;
        const float questionInfoHeight = CalculateWrappedTextHeight(p_Question.Text, p_Width);
        float categoriesHeight         = CalculateCategoryButtonsHeight(p_Question.Categories, p_Width);

        const int answerCount          = (int)p_Question.Answers.size() + 1;
        const int rowCount             = (answerCount + 2) / 3;
        float answerTableHeight        = 0.0f;
        if (rowCount > 0)
        {
            float rowHeight            = ImGui::GetFrameHeightWithSpacing();
            rowHeight                  = std::max(rowHeight, 32.0f);
            answerTableHeight          = rowCount * rowHeight + (rowCount - 1) * style.CellPadding.y * 2.0f;
        }

        const float contentHeight = categoriesHeight + itemSpacingY + questionInfoHeight + itemSpacingY + answerTableHeight;
        return contentHeight + style.WindowPadding.y * 2.0f + childBorder * 2.0f + PADDING;
    }


    void AddText(ImDrawList* p_DrawList, const ImVec2& p_Pos, const ImVec2& p_Size, ImU32 p_Color, const char* p_Text, float p_Padding)
    {
        const float textWidth  = std::max(0.0f, p_Size.x - p_Padding * 2.0f);
        const float textHeight = std::max(0.0f, p_Size.y - p_Padding * 2.0f);

        const ImVec2 textSize = ImGui::CalcTextSize(p_Text, nullptr, false, textWidth);
        const ImVec2 textPos  = {
            p_Pos.x + (p_Size.x - textSize.x) * 0.5f,
            p_Pos.y + (p_Size.y - textSize.y) * 0.5f
        };

        p_DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                            textPos, ImGui::GetColorU32(ImGuiCol_Text),
                            p_Text, nullptr, textWidth);
    }

    void AddTextRotated(ImDrawList* p_DrawList, const ImVec2& p_Pos, ImU32 p_Color, const char* p_Text, float p_Angle)
    {
        const int vtxStart  = p_DrawList->VtxBuffer.Size;
        p_DrawList->AddText(p_Pos, p_Color, p_Text);

        const int vtxEnd    = p_DrawList->VtxBuffer.Size;
        const ImVec2 center = {
            p_Pos.x + ImGui::CalcTextSize(p_Text).x * 0.5f,
            p_Pos.y + ImGui::GetFontSize() * 0.5f
        };

        const float s          = sinf(p_Angle);
        const float c          = cosf(p_Angle);

        for (int i = vtxStart; i < vtxEnd; i++)
        {
            ImDrawVert& vertex = p_DrawList->VtxBuffer[i];
            const ImVec2 p     = vertex.pos - center;
            vertex.pos.x       = p.x * c - p.y * s + center.x;
            vertex.pos.y       = p.x * s + p.y * c + center.y;
        }
    }

    bool VerticalButton(const char* p_Label, const ImVec2& p_Size, bool p_Selected)
    {
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        const bool pressed   = ImGui::InvisibleButton(p_Label, p_Size);
        const bool hovered   = ImGui::IsItemHovered();
        const bool active    = ImGui::IsItemActive();

        const ImVec2 min     = ImGui::GetItemRectMin();
        const ImVec2 max     = ImGui::GetItemRectMax();

        const float lineX    = min.x + 1.0f;

        ImU32 lineColor      = ImGui::GetColorU32(ImGuiCol_Border);
        if (active)
            lineColor        = ImGui::GetColorU32(ImGuiCol_ButtonActive);
        else if (p_Selected)
            lineColor        = ImGui::GetColorU32(ImGuiCol_ButtonActive);
        else if (hovered)
            lineColor        = ImGui::GetColorU32(ImGuiCol_ButtonHovered);

        const float lineThickness = (active || p_Selected) ? 3.0f : hovered ? 2.0f : 1.0f;
        drawList->AddLine({ lineX, min.y }, { lineX, max.y }, lineColor, lineThickness);

        const ImVec2 textSize     = ImGui::CalcTextSize(p_Label);
        ImVec2 textPos            = {
            (min.x + max.x) * 0.5f - textSize.x * 0.5f,
            (min.y + max.y) * 0.5f - ImGui::GetFontSize() * 0.5f
        };

        AddTextRotated(drawList, textPos, ImGui::GetColorU32(ImGuiCol_Text), p_Label, IM_PI * 0.5f);
        return pressed;
    }

    bool ImageSelectButton(const std::shared_ptr<Image>& p_Image, const ImVec2& p_Size, bool& p_OutRemoveClicked, bool p_AddRemoveButton, float p_Rounding, float p_ButtonSize, float p_ButtonPadding)
    {
        if (!p_Image) return false;

        const ImVec2 cursorPos  = ImGui::GetCursorScreenPos();
        ImDrawList* drawList    = ImGui::GetWindowDrawList();

        ImGui::InvisibleButton("##Image", p_Size, ImGuiButtonFlags_AllowOverlap);

        const bool hovered      = ImGui::IsItemHovered();
        const bool clicked      = ImGui::IsItemClicked(ImGuiMouseButton_Left);

        const float imageWidth  = static_cast<float>(p_Image->GetWidth());
        const float imageHeight = static_cast<float>(p_Image->GetHeight());

        ImVec2 imageSize        = p_Size;
        if (imageWidth > 0.0f && imageHeight > 0.0f)
        {
            const float scaleX  = p_Size.x / imageWidth;
            const float scaleY  = p_Size.y / imageHeight;
            const float scale   = std::min(scaleX, scaleY);

            imageSize.x         = imageWidth * scale;
            imageSize.y         = imageHeight * scale;
        }

        const ImVec2 imagePos   = {
            cursorPos.x + (p_Size.x - imageSize.x) * 0.5f,
            cursorPos.y + (p_Size.y - imageSize.y) * 0.5f
        };

        const ImVec2 imageEnd   = {
            imagePos.x + imageSize.x,
            imagePos.y + imageSize.y
        };

        drawList->AddRectFilled(cursorPos, cursorPos + p_Size, ImGui::GetColorU32(ImGuiCol_FrameBg), p_Rounding);
        
        drawList->AddImageRounded((ImTextureID)p_Image->GetID(), imagePos, imageEnd, { 0.0f, 0.0f }, { 1.0f, 1.0f }, IM_COL32(255, 255, 255, 255), p_Rounding);

        // Border
        {
            const auto& theme = UI::ThemeManager::GetCurrentTheme();
            ImU32 border = theme.ItemBorder;
            if (hovered)
                border = theme.ItemHoveredBorder;

            drawList->AddRect(cursorPos, cursorPos + p_Size, border, p_Rounding);
        }

        if (p_AddRemoveButton && hovered)
        {
            ImGui::PushID("RemoveButton");

            const ImVec2 buttonMin = {
                cursorPos.x + p_Size.x - p_ButtonSize,
                cursorPos.y
            };

            const ImVec2 buttonMax = {
                buttonMin.x + p_ButtonSize,
                buttonMin.y + p_ButtonSize
            };

            ImGui::SetCursorScreenPos(buttonMin);

            ImGui::InvisibleButton("##Remove", { p_ButtonSize, p_ButtonSize }, ImGuiButtonFlags_None);

            const bool removeHovered = ImGui::IsItemHovered();
            p_OutRemoveClicked       = ImGui::IsItemClicked(ImGuiMouseButton_Left);

            drawList->AddRectFilled(buttonMin, buttonMax, ImGui::GetColorU32(removeHovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button), 3.0f);

            const ImVec2 center      = {
                buttonMin.x + p_ButtonSize * 0.5f,
                buttonMin.y + p_ButtonSize * 0.5f
            };

            const float halfSize     = (p_ButtonSize - p_ButtonPadding * 2.0f) * 0.5f;
            const ImU32 color        = ImGui::GetColorU32(ImGuiCol_Text);

            drawList->AddLine({ center.x - halfSize, center.y - halfSize }, { center.x + halfSize, center.y + halfSize }, color, 1.5f);

            drawList->AddLine({ center.x + halfSize, center.y - halfSize }, { center.x - halfSize, center.y + halfSize }, color, 1.5f);

            ImGui::PopID();
        }

        return clicked && !p_OutRemoveClicked;
    }

    bool CustomButton(const char* p_Text, const ImVec2& p_Size, float p_Rounding, float p_TextPadding)
    {
        ImGui::PushID(p_Text);

        const ImVec2 cursor   = ImGui::GetCursorScreenPos();
        ImDrawList* drawList  = ImGui::GetWindowDrawList();

        const bool clicked    = ImGui::InvisibleButton("##CustomButton", p_Size);
        const bool hovered    = ImGui::IsItemHovered();
        const bool active     = ImGui::IsItemActive();

        ImU32 backgroundColor = ImGui::GetColorU32(ImGuiCol_Button);
        if (hovered)
            backgroundColor   = ImGui::GetColorU32(ImGuiCol_ButtonHovered);
        if (active)
            backgroundColor   = ImGui::GetColorU32(ImGuiCol_ButtonActive);

        drawList->AddRectFilled(cursor, cursor + p_Size, backgroundColor, p_Rounding);

        if (hovered)
            drawList->AddRectFilled(cursor, cursor + p_Size, IM_COL32(0, 0, 0, active ? 35 : 20), p_Rounding);

        AddText(drawList, cursor, p_Size, ImGui::GetColorU32(ImGuiCol_Text), p_Text, p_TextPadding);

        {
            const auto& theme = UI::ThemeManager::GetCurrentTheme();
            ImU32 border      = theme.ItemBorder;
            if (hovered)
                border        = theme.ItemHoveredBorder;
            else if (active)
                border        = theme.ItemActiveBorder;

            drawList->AddRect(cursor, cursor + p_Size, border, p_Rounding, 0, active ? 2.0f : hovered ? 1.5f : 1.0f);
        }

        ImGui::PopID();
        return clicked;
    }

    bool ImageButton(const char* p_Text, const std::shared_ptr<Image>& p_Image, const ImVec2& p_Size, bool p_AddText, float p_Rounding, float p_TextPadding)
    {
        ImGui::PushID(p_Text);

        const ImVec2 cursor   = ImGui::GetCursorScreenPos();
        ImDrawList* drawList  = ImGui::GetWindowDrawList();

        const bool clicked    = ImGui::InvisibleButton("##CustomButton", p_Size);
        const bool hovered    = ImGui::IsItemHovered();
        const bool active     = ImGui::IsItemActive();

        ImU32 backgroundColor = ImGui::GetColorU32(ImGuiCol_Button);
        if (hovered)
            backgroundColor   = ImGui::GetColorU32(ImGuiCol_ButtonHovered);
        if (active)
            backgroundColor   = ImGui::GetColorU32(ImGuiCol_ButtonActive);

        drawList->AddRectFilled(cursor, cursor + p_Size, backgroundColor, p_Rounding);

        if (hovered)
            drawList->AddRectFilled(cursor, cursor + p_Size, IM_COL32(0, 0, 0, active ? 35 : 20), p_Rounding);

        if (p_Image)
        {
            const float imageWidth     = static_cast<float>(p_Image->GetWidth());
            const float imageHeight    = static_cast<float>(p_Image->GetHeight());
            const float imageAspect    = imageWidth / imageHeight;
            const float viewportAspect = p_Size.x / p_Size.y;

            ImVec2 imageSize;
            if (viewportAspect > imageAspect)
            {
                imageSize.y = p_Size.y;
                imageSize.x = imageSize.y * imageAspect;
            }
            else
            {
                imageSize.x = p_Size.x;
                imageSize.y = imageSize.x / imageAspect;
            }

            const ImVec2 imagePos = {
                cursor.x + (p_Size.x - imageSize.x) * 0.5f,
                cursor.y + (p_Size.y - imageSize.y) * 0.5f
            };

            drawList->AddImage((ImTextureID)p_Image->GetID(), imagePos, imagePos + imageSize);
        }

        if (p_AddText)
        {
            AddText(drawList, cursor, p_Size, ImGui::GetColorU32(ImGuiCol_Text), p_Text, p_TextPadding);
        }

        {
            const auto& theme = UI::ThemeManager::GetCurrentTheme();
            ImU32 border      = theme.ItemBorder;
            if (hovered)
                border        = theme.ItemHoveredBorder;
            else if (active)
                border        = theme.ItemActiveBorder;

            drawList->AddRect(cursor, cursor + p_Size, border, p_Rounding, 0, active ? 2.0f : hovered ? 1.5f : 1.0f);
        }

        ImGui::PopID();
        return clicked;
    }

    bool ImageButtonN(const std::shared_ptr<Image>& p_Image, const ImVec2& p_Size, const ImVec2& p_ImageSize, bool p_AddBorder, bool p_AddBg, float p_Rounding)
    {
        if (!p_Image) return false;

        ImGui::PushID(ImGui::GetID("##CustomButton") + (int)p_Image->GetID());

        const ImVec2 cursor   = ImGui::GetCursorScreenPos();
        ImDrawList* drawList  = ImGui::GetWindowDrawList();

        const bool clicked    = ImGui::InvisibleButton("##CustomButton", p_Size);
        const bool hovered    = ImGui::IsItemHovered();
        const bool active     = ImGui::IsItemActive();

        ImU32 backgroundColor = ImGui::GetColorU32(ImGuiCol_Button);
        if (hovered)
            backgroundColor   = ImGui::GetColorU32(ImGuiCol_ButtonHovered);
        else if (active)
            backgroundColor   = ImGui::GetColorU32(ImGuiCol_ButtonActive);

        if (p_AddBg || hovered || active)
            drawList->AddRectFilled(cursor, cursor + p_Size, backgroundColor, p_Rounding);

        // Image
        {
            const ImVec2 maxSize      = p_ImageSize;
            const ImVec2 originalSize = { (float)p_Image->GetWidth(), (float)p_Image->GetHeight() };

            const float scale         = std::min(maxSize.x / originalSize.x, maxSize.y / originalSize.y);

            const ImVec2 imageSize    = originalSize * scale;
            const ImVec2 imagePos     = cursor + (p_Size - imageSize) * 0.5f;

            drawList->AddImage((ImTextureID)p_Image->GetID(), imagePos, imagePos + imageSize);
        }

        if (p_AddBorder)
        {
            const auto& theme = UI::ThemeManager::GetCurrentTheme();
            ImU32 border      = theme.ItemBorder;
            if (hovered)
                border        = theme.ItemHoveredBorder;
            else if (active)
                border        = theme.ItemActiveBorder;

            drawList->AddRect(cursor, cursor + p_Size, border, p_Rounding, 0, active ? 2.0f : hovered ? 1.5f : 1.0f);
        }

        ImGui::PopID();
        return clicked;
    }

    ImU32 ColorWithMultipliedValue(const ImColor& p_Color, float p_Multiplier)
    {
        const ImVec4& colRow = p_Color.Value;
        float hue, sat, val;
        ImGui::ColorConvertRGBtoHSV(colRow.x, colRow.y, colRow.z, hue, sat, val);
        return ImColor::HSV(hue, sat, std::min(val * p_Multiplier, 1.0f));
    }


    ImRect GetItemRect()
    {
        return ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    }

    ImRect RectExpanded(const ImRect& p_Rect, const ImVec2& p_Size)
    {
        ImRect result = p_Rect;
        result.Min.x -= p_Size.x;
        result.Min.y -= p_Size.y;
        result.Max.x += p_Size.x;
        result.Max.y += p_Size.y;
        return result;
    }

    ImRect RectOffset(const ImRect& p_Rect, float p_X, float p_Y)
    {
        ImRect result = p_Rect;
        result.Min.x += p_X;
        result.Min.y += p_Y;
        result.Max.x += p_X;
        result.Max.y += p_Y;
        return result;
    }

    ImRect RectOffset(const ImRect& p_Rect, ImVec2 p_XY)
    {
        return RectOffset(p_Rect, p_XY.x, p_XY.y);
    }



    void DrawButtonImage(const std::shared_ptr<Image>& p_Image, ImU32 p_TintNormal, ImU32 p_TintHovered, ImU32 p_TintPressed, ImVec2 p_RectMin, ImVec2 p_RectMax)
    {
        auto* drawList = ImGui::GetForegroundDrawList();

        if (ImGui::IsItemActive())
            drawList->AddImage(p_Image->GetID(), p_RectMin, p_RectMax, ImVec2(0, 0), ImVec2(1, 1), p_TintPressed);
        else if (ImGui::IsItemHovered())
            drawList->AddImage(p_Image->GetID(), p_RectMin, p_RectMax, ImVec2(0, 0), ImVec2(1, 1), p_TintHovered);
        else
            drawList->AddImage(p_Image->GetID(), p_RectMin, p_RectMax, ImVec2(0, 0), ImVec2(1, 1), p_TintNormal);
    }

    void DrawButtonImage(const std::shared_ptr<Image>& p_Image, ImU32 p_TintNormal, ImU32 p_TintHovered, ImU32 p_TintPressed, ImRect p_Rectangle)
    {
        DrawButtonImage(p_Image, p_TintNormal, p_TintHovered, p_TintPressed, p_Rectangle.Min, p_Rectangle.Max);
    }

    void DrawButtonImage(const std::shared_ptr<Image>& p_Image, ImU32 p_TintNormal, ImU32 p_TintHovered, ImU32 p_TintPressed)
    {
        DrawButtonImage(p_Image, p_TintNormal, p_TintHovered, p_TintPressed, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    }

    void RenderWindowOuterBorders(ImGuiWindow* p_Window, float p_BorderSize)
    {
        struct ImGuiResizeBorderDef
        {
            ImVec2 InnerDir;
            ImVec2 SegmentN1, SegmentN2;
            float  OuterAngle;
        };

        static const ImGuiResizeBorderDef resize_border_def[4] =
        {
            { ImVec2(+1, 0), ImVec2(0, 1), ImVec2(0, 0), IM_PI * 1.00f }, // Left
            { ImVec2(-1, 0), ImVec2(1, 0), ImVec2(1, 1), IM_PI * 0.00f }, // Right
            { ImVec2(0, +1), ImVec2(0, 0), ImVec2(1, 0), IM_PI * 1.50f }, // Up
            { ImVec2(0, -1), ImVec2(1, 1), ImVec2(0, 1), IM_PI * 0.50f }  // Down
        };

        auto GetResizeBorderRect = [](ImGuiWindow* window, int border_n, float perp_padding, float thickness)
        {
            ImRect rect = window->Rect();
            if (thickness == 0.0f)
            {
                rect.Max.x -= 1;
                rect.Max.y -= 1;
            }
            if (border_n == ImGuiDir_Left) { return ImRect(rect.Min.x - thickness, rect.Min.y + perp_padding, rect.Min.x + thickness, rect.Max.y - perp_padding); }
            if (border_n == ImGuiDir_Right) { return ImRect(rect.Max.x - thickness, rect.Min.y + perp_padding, rect.Max.x + thickness, rect.Max.y - perp_padding); }
            if (border_n == ImGuiDir_Up) { return ImRect(rect.Min.x + perp_padding, rect.Min.y - thickness, rect.Max.x - perp_padding, rect.Min.y + thickness); }
            if (border_n == ImGuiDir_Down) { return ImRect(rect.Min.x + perp_padding, rect.Max.y - thickness, rect.Max.x - perp_padding, rect.Max.y + thickness); }
            IM_ASSERT(0);
            return ImRect();
        };


        ImGuiContext& g         = *GImGui;
        const float rounding    = p_Window->WindowRounding;
        const ImU32 borderCol   = ImGui::GetColorU32(ImGuiCol_Border);
        const float borderSize  = p_BorderSize;
        if (borderSize > 0.0f && !(p_Window->Flags & ImGuiWindowFlags_NoBackground))
        {
            const float halfBorder = borderSize * 0.5f;

            p_Window->DrawList->AddRect(
                { p_Window->Pos.x + halfBorder, p_Window->Pos.y + halfBorder },
                { p_Window->Pos.x + p_Window->Size.x - halfBorder, p_Window->Pos.y + p_Window->Size.y - halfBorder },
                borderCol, rounding, 0, borderSize
            );
        }

        int border_held         = p_Window->ResizeHandleHeld;
        if (border_held != -1)
        {
            const ImGuiResizeBorderDef& def = resize_border_def[border_held];
            ImRect border_r                 = GetResizeBorderRect(p_Window, border_held, rounding, 0.0f);
            ImVec2 p1                       = ImLerp(border_r.Min, border_r.Max, def.SegmentN1);
            const float offsetX             = def.InnerDir.x * rounding;
            const float offsetY             = def.InnerDir.y * rounding;
            p1.x                           += 0.5f + offsetX;
            p1.y                           += 0.5f + offsetY;

            ImVec2 p2                       = ImLerp(border_r.Min, border_r.Max, def.SegmentN2);
            p2.x                           += 0.5f + offsetX;
            p2.y                           += 0.5f + offsetY;

            p_Window->DrawList->PathArcTo(p1, rounding, def.OuterAngle - IM_PI * 0.25f, def.OuterAngle);
            p_Window->DrawList->PathArcTo(p2, rounding, def.OuterAngle, def.OuterAngle + IM_PI * 0.25f);
            p_Window->DrawList->PathStroke(ImGui::GetColorU32(ImGuiCol_SeparatorActive), 0, std::max(2.0f, borderSize)); // Thicker than usual
        }

        if (g.Style.FrameBorderSize > 0 && !(p_Window->Flags & ImGuiWindowFlags_NoTitleBar) && !p_Window->DockIsActive)
        {
            float y = p_Window->Pos.y + p_Window->TitleBarHeight - 1;
            p_Window->DrawList->AddLine(ImVec2(p_Window->Pos.x + borderSize, y), ImVec2(p_Window->Pos.x + p_Window->Size.x - borderSize, y), borderCol, g.Style.FrameBorderSize);
        }
    }



    bool BeginMenubar(const ImRect& p_BarRectangle)
    {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;

        IM_ASSERT(!window->DC.MenuBarAppending);
        ImGui::BeginGroup(); // Backup position on layer 0 // FIXME: Misleading to use a group for that backup/restore
        ImGui::PushID("##menubar");

        const ImVec2 padding        = window->WindowPadding;

        // We don't clip with current window clipping rectangle as it is already set to the area below. However we clip with window full rect.
        // We remove 1 worth of rounding to Max.x to that text in long menus and small windows don't tend to display over the lower-right rounded area, which looks particularly glitchy.
        ImRect bar_rect             = UI::RectOffset(p_BarRectangle, 0.0f, padding.y);
        //ImRect clip_rect(IM_ROUND(ImMax(window->Pos.x, bar_rect.Min.x + window->WindowBorderSize + window->Pos.x - 10.0f)), IM_ROUND(bar_rect.Min.y + window->WindowBorderSize + window->Pos.y),
        //    IM_ROUND(ImMax(bar_rect.Min.x + window->Pos.x, bar_rect.Max.x - ImMax(window->WindowRounding, window->WindowBorderSize))), IM_ROUND(bar_rect.Max.y + window->Pos.y));
        ImRect clip_rect(
            IM_ROUND(ImMax(
                window->Pos.x,
                bar_rect.Min.x + window->WindowBorderSize + window->Pos.x - 10.0f
            )),
            IM_ROUND(bar_rect.Min.y + window->Pos.y),
            IM_ROUND(ImMax(
                bar_rect.Min.x + window->Pos.x,
                bar_rect.Max.x - ImMax(window->WindowRounding, window->WindowBorderSize)
            )),
            IM_ROUND(bar_rect.Max.y + window->Pos.y)
        );

        clip_rect.ClipWith(window->OuterRectClipped);
        ImGui::PushClipRect(clip_rect.Min, clip_rect.Max, false);

        // We overwrite CursorMaxPos because BeginGroup sets it to CursorPos (essentially the .EmitItem hack in EndMenuBar() would need something analogous here, maybe a BeginGroupEx() with flags).
        window->DC.CursorPos        = window->DC.CursorMaxPos = ImVec2(bar_rect.Min.x + window->Pos.x, bar_rect.Min.y + window->Pos.y);
        window->DC.LayoutType       = ImGuiLayoutType_Horizontal;
        window->DC.NavLayerCurrent  = ImGuiNavLayer_Menu;
        window->DC.MenuBarAppending = true;
        ImGui::AlignTextToFramePadding();
        return true;
    }

    void EndMenubar()
    {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return;

        ImGuiContext& g = *GImGui;

        IM_MSVC_WARNING_SUPPRESS(6011); // Static Analysis false positive "warning C6011: Dereferencing NULL pointer 'window'"
        IM_ASSERT(window->DC.MenuBarAppending);

        // Nav: When a move request within one of our child menu failed, capture the request to navigate among our siblings.
        if (ImGui::NavMoveRequestButNoResultYet() && (g.NavMoveDir == ImGuiDir_Left || g.NavMoveDir == ImGuiDir_Right) && (g.NavWindow->Flags & ImGuiWindowFlags_ChildMenu))
        {
            // Try to find out if the request is for one of our child menu
            ImGuiWindow* nav_earliest_child = g.NavWindow;
            while (nav_earliest_child->ParentWindow && (nav_earliest_child->ParentWindow->Flags & ImGuiWindowFlags_ChildMenu))
                nav_earliest_child          = nav_earliest_child->ParentWindow;

            if (nav_earliest_child->ParentWindow == window && nav_earliest_child->DC.ParentLayoutType == ImGuiLayoutType_Horizontal && (g.NavMoveFlags & ImGuiNavMoveFlags_Forwarded) == 0)
            {
                // To do so we claim focus back, restore NavId and then process the movement request for yet another frame.
                // This involve a one-frame delay which isn't very problematic in this situation. We could remove it by scoring in advance for multiple window (probably not worth bothering)
                const ImGuiNavLayer layer = ImGuiNavLayer_Menu;
                IM_ASSERT(window->DC.NavLayersActiveMaskNext & (1 << layer)); // Sanity check (FIXME: Seems unnecessary)
                ImGui::FocusWindow(window);
                ImGui::SetNavID(window->NavLastIds[layer], layer, 0, window->NavRectRel[layer]);
                // FIXME-NAV: How to deal with this when not using g.IO.ConfigNavCursorVisibleAuto?
                if (g.NavCursorVisible)
                {
                    g.NavCursorVisible     = false; // Hide nav cursor for the current frame so we don't see the intermediary selection. Will be set again
                    g.NavCursorHideFrames  = 2;
                }
                g.NavHighlightItemUnderNav = g.NavMousePosDirty = true;
                ImGui::NavMoveRequestForward(g.NavMoveDir, g.NavMoveClipDir, g.NavMoveFlags, g.NavMoveScrollFlags); // Repeat
            }
        }
        else
        {
            ImGui::NavMoveRequestTryWrapping(window, ImGuiNavMoveFlags_WrapX);
        }

        ImGui::PopClipRect();
        ImGui::PopID();
        IM_MSVC_WARNING_SUPPRESS(6011); // Static Analysis false positive "warning C6011: Dereferencing NULL pointer 'window'"
        window->DC.MenuBarOffset.x    = window->DC.CursorPos.x - window->Pos.x; // Save horizontal position so next append can reuse it. This is kinda equivalent to a per-layer CursorPos.

        // FIXME: Extremely confusing, cleanup by (a) working on WorkRect stack system (b) not using a Group confusingly here.
        ImGuiGroupData& group_data    = g.GroupStack.back();
        group_data.EmitItem           = false;
        ImVec2 restore_cursor_max_pos = group_data.BackupCursorMaxPos;
        window->DC.IdealMaxPos.x      = ImMax(window->DC.IdealMaxPos.x, window->DC.CursorMaxPos.x - window->Scroll.x); // Convert ideal extents for scrolling layer equivalent.
        ImGui::EndGroup(); // Restore position on layer 0 // FIXME: Misleading to use a group for that backup/restore
        window->DC.LayoutType        = ImGuiLayoutType_Vertical;
        window->DC.IsSameLine        = false;
        window->DC.NavLayerCurrent   = ImGuiNavLayer_Main;
        window->DC.MenuBarAppending  = false;
        window->DC.CursorMaxPos      = restore_cursor_max_pos;
    }

    bool BeginMenu(const char* p_Text, const char* p_Icon, float p_Rounding, bool p_Enabled)
    {
        ImGuiWindow* window           = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;

        const bool is_root_menu       = window->DC.MenuBarAppending;
        ImGuiContext& g               = *GImGui;
        ImGuiStyle& style             = g.Style;
        const ImGuiID id              = window->GetID(p_Text);
        bool menu_is_open             = ImGui::IsPopupOpen(id, ImGuiPopupFlags_None);

        // Sub-menus are ChildWindow so that mouse can be hovering across them (otherwise top-most popup menu would steal focus and not allow hovering on parent menu)
        // The first menu in a hierarchy isn't so hovering doesn't get across (otherwise e.g. resizing borders with ImGuiButtonFlags_FlattenChildren would react), but top-most BeginMenu() will bypass that limitation.
        ImGuiWindowFlags window_flags = ImGuiWindowFlags_ChildMenu | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNavFocus;
        if (window->Flags & ImGuiWindowFlags_ChildMenu)
            window_flags             |= ImGuiWindowFlags_ChildWindow;

        // If a menu with same the ID was already submitted, we will append to it, matching the behavior of Begin().
        // We are relying on a O(N) search - so O(N log N) over the frame - which seems like the most efficient for the expected small amount of BeginMenu() calls per frame.
        // If somehow this is ever becoming a problem we can switch to use e.g. ImGuiStorage mapping key to last frame used.
        if (g.MenusIdSubmittedThisFrame.contains(id))
        {
            if (menu_is_open)
                menu_is_open = ImGui::BeginPopupMenuEx(id, p_Text, window_flags); // menu_is_open can be 'false' when the popup is completely clipped (e.g. zero size display)
            else
                g.NextWindowData.ClearFlags();          // we behave like Begin() and need to consume those values
            return menu_is_open;
        }

        // Tag menu as used. Next time BeginMenu() with same ID is called it will append to existing menu
        g.MenusIdSubmittedThisFrame.push_back(id);

        const char* label_end = ImGui::FindRenderedTextEnd(p_Text);
        ImVec2 label_size     = ImGui::CalcTextSize(p_Text, label_end, false);

        // Odd hack to allow hovering across menus of a same menu-set (otherwise we wouldn't be able to hover parent without always being a Child window)
        // This is only done for items for the menu set and not the full parent window.
        const bool menuset_is_open = IsRootOfOpenMenuSet();
        if (menuset_is_open)
            g.NextItemData.ItemFlagsSet |= ImGuiItemFlags_NoWindowHoverableCheck;

        // The reference position stored in popup_pos will be used by Begin() to find a suitable position for the child menu,
        // However the final position is going to be different! It is chosen by FindBestWindowPosForPopup().
        // e.g. Menus tend to overlap each other horizontally to amplify relative Z-ordering.
        ImVec2 popup_pos;
        ImVec2 pos = window->DC.CursorPos;
        ImGui::PushID(p_Text);
        if (!p_Enabled)
            ImGui::BeginDisabled();

        bool pressed;

        const float backup_rounding = style.SelectableRounding;
        style.SelectableRounding    = p_Rounding;

        const ImGuiSelectableFlags selectable_flags = ImGuiSelectableFlags_NoAutoClosePopups | (ImGuiSelectableFlags)ImGuiSelectableFlags_SelectOnClick;
        ImGuiMenuColumns* offsets                   = &window->DC.MenuColumns;
        if (window->DC.LayoutType == ImGuiLayoutType_Horizontal)
        {
            // Menu inside a horizontal menu bar
            // Selectable extend their highlight by half ItemSpacing in each direction.
            // For ChildMenu, the popup position will be overwritten by the call to FindBestWindowPosForPopup() in Begin()
            window->DC.CursorPos.x += IM_TRUNC(style.ItemSpacing.x * 0.5f);
            ImGui::PushStyleVarX(ImGuiStyleVar_ItemSpacing, style.ItemSpacing.x * 2.0f);
            ImVec2 text_pos(window->DC.CursorPos.x + offsets->OffsetLabel, pos.y + window->DC.CurrLineTextBaseOffset);
            pressed                 = ImGui::Selectable("", menu_is_open, selectable_flags, label_size);
            ImGui::LogSetNextTextDecoration("[", "]");

            if (is_root_menu && !menu_is_open)
            {
                const auto& theme = UI::ThemeManager::GetCurrentTheme();
                ImGui::PushStyleColor(ImGuiCol_Text, theme.MenuBarText);
            }

            ImGui::RenderText(text_pos, p_Text, label_end, false);

            if (is_root_menu && !menu_is_open)
                ImGui::PopStyleColor();
            
            ImGui::PopStyleVar();
            window->DC.CursorPos.x += IM_TRUNC(style.ItemSpacing.x * (-1.0f + 0.5f)); // -1 spacing to compensate the spacing added when Selectable() did a SameLine(). It would also work to call SameLine() ourselves after the PopStyleVar().
            popup_pos               = ImVec2(pos.x - 1.0f - IM_TRUNC(style.ItemSpacing.x * 0.5f), text_pos.y - style.FramePadding.y + window->MenuBarHeight);
        }
        else
        {
            // Menu inside a regular/vertical menu
            // (In a typical menu window where all items are BeginMenu() or MenuItem() calls, extra_w will always be 0.0f.
            //  Only when they are other items sticking out we're going to add spacing, yet only register minimum width into the layout system.)
            float icon_w      = (p_Icon && p_Icon[0]) ? ImGui::CalcTextSize(p_Icon, NULL).x : 0.0f;
            float checkmark_w = IM_TRUNC(g.FontSize * 1.20f);
            float min_w       = offsets->DeclColumns(icon_w, label_size.x, 0.0f, checkmark_w); // Feedback to next frame
            float extra_w     = ImMax(0.0f, ImGui::GetContentRegionAvail().x - min_w);
            ImVec2 text_pos(window->DC.CursorPos.x, pos.y + window->DC.CurrLineTextBaseOffset);
            pressed           = ImGui::Selectable("", menu_is_open, selectable_flags | ImGuiSelectableFlags_SpanAvailWidth, ImVec2(min_w, label_size.y));
            ImGui::LogSetNextTextDecoration("", ">");
            ImGui::RenderText(ImVec2(text_pos.x + offsets->OffsetLabel, text_pos.y), p_Text, label_end, false);
            if (icon_w > 0.0f)
                ImGui::RenderText(ImVec2(text_pos.x + offsets->OffsetIcon, text_pos.y), p_Icon);
            ImGui::RenderArrow(window->DrawList, ImVec2(text_pos.x + offsets->OffsetMark + extra_w + g.FontSize * 0.30f, text_pos.y), ImGui::GetColorU32(ImGuiCol_Text), ImGuiDir_Right);
            popup_pos = ImVec2(pos.x, text_pos.y - style.WindowPadding.y);
        }
        style.SelectableRounding = backup_rounding;
        if (!p_Enabled)
            ImGui::EndDisabled();

        // Once dragged, release ActiveId + key ownership. This is to allow the idiom of mouse down a menu, dragging elsewhere, up on some other MenuItem(). (#8233, #9394)
        // Could move logic into lower-level ImGuiButtonFlags_AutoReleaseActiveId + ImGuiButtonFlags_AutoReleaseKeyOwner? Easier once we get rid of the Selectable() middle-man here.
        if (g.ActiveId == id && g.HoveredId != id && g.ActiveIdSource == ImGuiInputSource_Mouse && ImGui::IsMouseDragging(0))
        {
            ImGui::ClearActiveID();
            ImGui::SetKeyOwner(ImGuiKey_MouseLeft, ImGuiKeyOwner_NoOwner);
        }

        const bool hovered      = (g.HoveredId == id) && p_Enabled && !g.NavHighlightItemUnderNav;

        bool want_open          = false;
        bool want_open_nav_init = false;
        bool want_close         = false;
        if (window->DC.LayoutType == ImGuiLayoutType_Vertical) // (window->Flags & (ImGuiWindowFlags_Popup|ImGuiWindowFlags_ChildMenu))
        {
            // Close menu when not hovering it anymore unless we are moving roughly in the direction of the menu
            // Implement http://bjk5.com/post/44698559168/breaking-down-amazons-mega-dropdown to avoid using timers, so menus feels more reactive.
            bool moving_toward_child_menu     = false;
            ImGuiPopupData* child_popup       = (g.BeginPopupStack.Size < g.OpenPopupStack.Size) ? &g.OpenPopupStack[g.BeginPopupStack.Size] : NULL; // Popup candidate (testing below)
            ImGuiWindow* child_menu_window    = (child_popup && child_popup->Window && child_popup->Window->ParentWindow == window) ? child_popup->Window : NULL;
            if (g.HoveredWindow == window && child_menu_window != NULL)
            {
                const float ref_unit          = g.FontSize; // FIXME-DPI
                const float child_dir         = (window->Pos.x < child_menu_window->Pos.x) ? 1.0f : -1.0f;
                const ImRect next_window_rect = child_menu_window->Rect();
                ImVec2 ta                     = (g.IO.MousePos - g.IO.MouseDelta);
                ImVec2 tb                     = (child_dir > 0.0f) ? next_window_rect.GetTL() : next_window_rect.GetTR();
                ImVec2 tc                     = (child_dir > 0.0f) ? next_window_rect.GetBL() : next_window_rect.GetBR();
                const float pad_farmost_h     = ImClamp(ImFabs(ta.x - tb.x) * 0.30f, ref_unit * 0.5f, ref_unit * 2.5f); // Add a bit of extra slack.
                ta.x                         += child_dir * -0.5f;
                tb.x                         += child_dir * ref_unit;
                tc.x                         += child_dir * ref_unit;
                tb.y                          = ta.y + ImMax((tb.y - pad_farmost_h) - ta.y, -ref_unit * 8.0f); // Triangle has maximum height to limit the slope and the bias toward large sub-menus
                tc.y                          = ta.y + ImMin((tc.y + pad_farmost_h) - ta.y, +ref_unit * 8.0f);
                moving_toward_child_menu = ImTriangleContainsPoint(ta, tb, tc, g.IO.MousePos);
                //GetForegroundDrawList()->AddTriangleFilled(ta, tb, tc, moving_toward_child_menu ? IM_COL32(0,128,0,128) : IM_COL32(128,0,0,128)); // [DEBUG]
            }

            // The 'HovereWindow == window' check creates an inconsistency (e.g. moving away from menu slowly tends to hit same window, whereas moving away fast does not)
            // But we also need to not close the top-menu menu when moving over void. Perhaps we should extend the triangle check to a larger polygon.
            // (Remember to test this on BeginPopup("A")->BeginMenu("B") sequence which behaves slightly differently as B isn't a Child of A and hovering isn't shared.)
            if (menu_is_open && !hovered && g.HoveredWindow == window && !moving_toward_child_menu && !g.NavHighlightItemUnderNav && g.ActiveId == 0)
                want_close = true;

            // Open
            // (note: at this point 'hovered' actually includes the NavDisableMouseHover == false test)
            if (!menu_is_open && pressed) // Click/activate to open
                want_open = true;
            else if (!menu_is_open && hovered && !moving_toward_child_menu) // Hover to open
                want_open = true;
            else if (!menu_is_open && hovered && g.HoveredIdTimer >= 0.30f && g.MouseStationaryTimer >= 0.30f) // Hover to open (timer fallback)
                want_open = true;
            if (g.NavId == id && g.NavMoveDir == ImGuiDir_Right) // Nav-Right to open
            {
                want_open = want_open_nav_init = true;
                ImGui::NavMoveRequestCancel();
                ImGui::SetNavCursorVisibleAfterMove();
            }
        }
        else
        {
            // Menu bar
            if (menu_is_open && pressed && menuset_is_open) // Click an open menu again to close it
            {
                want_close = true;
                want_open  = menu_is_open = false;
            }
            else if (pressed || (hovered && menuset_is_open && !menu_is_open)) // First click to open, then hover to open others
            {
                want_open  = true;
            }
            else if (g.NavId == id && g.NavMoveDir == ImGuiDir_Down) // Nav-Down to open
            {
                want_open  = true;
                ImGui::NavMoveRequestCancel();
            }
        }

        if (!p_Enabled) // explicitly close if an open menu becomes disabled, facilitate users code a lot in pattern such as 'if (BeginMenu("options", has_object)) { ..use object.. }'
            want_close = true;

        if (want_close && ImGui::IsPopupOpen(id, ImGuiPopupFlags_None))
            ImGui::ClosePopupToLevel(g.BeginPopupStack.Size, true);

        ImGui::PopID();

        if (g.ActiveId == id && want_open)
            g.ActiveIdNoClearOnFocusLoss = true;

        if (want_open && !menu_is_open && g.OpenPopupStack.Size > g.BeginPopupStack.Size)
        {
            // Don't reopen/recycle same menu level in the same frame if it is a different menu ID, first close the other menu and yield for a frame.
            ImGui::OpenPopup(p_Text);
        }
        else if (want_open)
        {
            menu_is_open = true;
            ImGui::OpenPopup(p_Text, ImGuiPopupFlags_NoReopen);// | (want_open_nav_init ? ImGuiPopupFlags_NoReopenAlwaysNavInit : 0));
        }

        if (menu_is_open)
        {
            ImGuiLastItemData last_item_in_parent = g.LastItemData;
            ImGui::SetNextWindowPos(popup_pos, ImGuiCond_Always);             // Note: misleading: the value will serve as reference for FindBestWindowPosForPopup(), not actual pos.
            
            ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, p_Rounding);
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, p_Rounding);     // First level will use _PopupRounding, subsequent will use _ChildRounding
            menu_is_open = ImGui::BeginPopupMenuEx(id, p_Text, window_flags); // menu_is_open may be 'false' when the popup is completely clipped (e.g. zero size display)
            ImGui::PopStyleVar(2);

            if (menu_is_open)
            {
                // Implement what ImGuiPopupFlags_NoReopenAlwaysNavInit would do:
                // Perform an init request in the case the popup was already open (via a previous mouse hover)
                if (want_open && want_open_nav_init && !g.NavInitRequest)
                {
                    ImGui::FocusWindow(g.CurrentWindow, ImGuiFocusRequestFlags_UnlessBelowModal);
                    ImGui::NavInitWindow(g.CurrentWindow, false);
                }

                // Restore LastItemData so IsItemXXXX functions can work after BeginMenu()/EndMenu()
                // (This fixes using IsItemClicked() and IsItemHovered(), but IsItemHovered() also relies on its support for ImGuiItemFlags_NoWindowHoverableCheck)
                g.LastItemData = last_item_in_parent;
                if (g.HoveredWindow == window)
                    g.LastItemData.StatusFlags |= ImGuiItemStatusFlags_HoveredWindow;
            }
        }
        else
        {
            g.NextWindowData.ClearFlags(); // We behave like Begin() and need to consume those values
        }

        return menu_is_open;
    }

    bool MenuItem(const char* p_Text, const char* p_Icon, const char* p_Shortcut, float p_Rounding, bool p_Selected, bool p_Enabled)
    {
        ImGuiWindow* window              = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;

        const bool is_root_menu          = window->DC.MenuBarAppending;
        ImGuiContext& g                  = *GImGui;
        ImGuiStyle& style                = g.Style;
        ImVec2 pos                       = window->DC.CursorPos;
        const char* label_end            = ImGui::FindRenderedTextEnd(p_Text);
        ImVec2 label_size                = ImGui::CalcTextSize(p_Text, label_end, false);

        // See BeginMenuEx() for comments about this.
        const bool menuset_is_open       = IsRootOfOpenMenuSet();
        if (menuset_is_open)
            g.NextItemData.ItemFlagsSet |= ImGuiItemFlags_NoWindowHoverableCheck;

        // We've been using the equivalent of ImGuiSelectableFlags_SetNavIdOnHover on all Selectable() since early Nav system days (commit 43ee5d73),
        // but I am unsure whether this should be kept at all. For now moved it to be an opt-in feature used by menus only.
        bool pressed = false;
        ImGui::PushID(p_Text);
        if (!p_Enabled)
            ImGui::BeginDisabled();

        const float backup_rounding                 = style.SelectableRounding;
        style.SelectableRounding                    = p_Rounding;

        const ImGuiSelectableFlags selectable_flags = (ImGuiSelectableFlags)ImGuiSelectableFlags_SelectOnRelease | (ImGuiSelectableFlags)ImGuiSelectableFlags_SetNavIdOnHover;
        ImGuiMenuColumns* offsets                   = &window->DC.MenuColumns;
        if (window->DC.LayoutType == ImGuiLayoutType_Horizontal)
        {
            // Mimic the exact layout spacing of BeginMenu() to allow MenuItem() inside a menu bar, which is a little misleading but may be useful
            // Note that in this situation: we don't render the shortcut, we render a highlight instead of the selected tick mark.
            window->DC.CursorPos.x += IM_TRUNC(style.ItemSpacing.x * 0.5f);
            ImVec2 text_pos(window->DC.CursorPos.x + offsets->OffsetLabel, window->DC.CursorPos.y + window->DC.CurrLineTextBaseOffset);
            ImGui::PushStyleVarX(ImGuiStyleVar_ItemSpacing, style.ItemSpacing.x * 2.0f);
            pressed = ImGui::Selectable("", p_Selected, selectable_flags, ImVec2(label_size.x, 0.0f));
            ImGui::PopStyleVar();

            if (g.LastItemData.StatusFlags & ImGuiItemStatusFlags_Visible)
            {
                if (is_root_menu && !p_Selected)
                {
                    const auto& theme = UI::ThemeManager::GetCurrentTheme();
                    ImGui::PushStyleColor(ImGuiCol_Text, theme.MenuBarText);
                }

                ImGui::RenderText(text_pos, p_Text, label_end, false);

                if (is_root_menu && !p_Selected)
                    ImGui::PopStyleColor();
            }

            window->DC.CursorPos.x += IM_TRUNC(style.ItemSpacing.x * (-1.0f + 0.5f)); // -1 spacing to compensate the spacing added when Selectable() did a SameLine(). It would also work to call SameLine() ourselves after the PopStyleVar().
        }
        else
        {
            // Menu item inside a vertical menu
            // (In a typical menu window where all items are BeginMenu() or MenuItem() calls, extra_w will always be 0.0f.
            //  Only when they are other items sticking out we're going to add spacing, yet only register minimum width into the layout system.)
            float icon_w      = (p_Icon && p_Icon[0]) ? ImGui::CalcTextSize(p_Icon, NULL).x : 0.0f;
            float shortcut_w  = (p_Shortcut && p_Shortcut[0]) ? ImGui::CalcTextSize(p_Shortcut, NULL).x : 0.0f;
            float checkmark_w = IM_TRUNC(g.FontSize * 1.20f); // FIXME: Always accounted for, even in a menu with none, because 'selected' has no neutral setting.
            float min_w       = offsets->DeclColumns(icon_w, label_size.x, shortcut_w, checkmark_w); // Feedback for next frame
            float stretch_w   = ImMax(0.0f, ImGui::GetContentRegionAvail().x - min_w);
            ImVec2 text_pos(pos.x, pos.y + window->DC.CurrLineTextBaseOffset);

            pressed = ImGui::Selectable("", false, selectable_flags | ImGuiSelectableFlags_SpanAvailWidth, ImVec2(min_w, label_size.y));
            if (g.LastItemData.StatusFlags & ImGuiItemStatusFlags_Visible)
            {
                ImGui::RenderText(text_pos + ImVec2(offsets->OffsetLabel, 0.0f), p_Text, label_end, false);
                if (icon_w > 0.0f)
                    ImGui::RenderText(text_pos + ImVec2(offsets->OffsetIcon, 0.0f), p_Icon);

                if (shortcut_w > 0.0f)
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, style.Colors[ImGuiCol_TextDisabled]);
                    ImGui::LogSetNextTextDecoration("(", ")");
                    ImGui::RenderText(text_pos + ImVec2(offsets->OffsetShortcut + stretch_w, 0.0f), p_Shortcut, NULL, false);
                    ImGui::PopStyleColor();
                }

                if (p_Selected)
                    ImGui::RenderCheckMark(window->DrawList, text_pos + ImVec2(offsets->OffsetMark + stretch_w + g.FontSize * 0.40f, g.FontSize * 0.134f * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), g.FontSize * 0.866f);
            }
        }
        style.SelectableRounding = backup_rounding;

        // Once dragged, release ActiveId + key ownership. This is to allow the idiom of mouse down a menu, dragging elsewhere, up on some other MenuItem(). (#8233, #9394)
        // Could move logic into lower-level ImGuiButtonFlags_AutoReleaseActiveId + ImGuiButtonFlags_AutoReleaseKeyOwner? Easier once we get rid of the Selectable() middle-man here.
        const ImGuiID id = g.LastItemData.ID;
        if (g.ActiveId == id && g.HoveredId != id && g.ActiveIdSource == ImGuiInputSource_Mouse && ImGui::IsMouseDragging(0))
        {
            ImGui::ClearActiveID();
            ImGui::SetKeyOwner(ImGuiKey_MouseLeft, ImGuiKeyOwner_NoOwner);
        }

        if (!p_Enabled)
            ImGui::EndDisabled();

        ImGui::PopID();
        return pressed;
    }

} // namespace QB::UI