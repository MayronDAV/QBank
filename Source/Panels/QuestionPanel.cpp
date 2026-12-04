#include "QuestionPanel.h"
#include "Application.h"
#include "Utils.h"
#include "FileDialog.h"
#include "LayoutPanel.h"

// lib
#include <imgui.h>
#include <imgui_internal.h>




namespace QB
{
    QuestionPanel::QuestionPanel()
        : Panel("##QuestionEditor", false)
    {
    }

    void QuestionPanel::OnImGui()
    {
        static bool wasQuestionWindowOpen      = false;

        static Question question               = {};
        static Answer newAnswer                = {};
        static char questionText[1024]         = {};
        static char explanationText[1024]      = {};
        static char answerText[256]            = {};
        static char correctAnswerText[1024]    = {};
        static int lastCorrectAnswer           = -1;
        static bool correctAnswerTextNeedsSync = true;
        static bool hasPendingLayout           = false;
        static std::string pendingLayoutName;
        static QuestionLayout pendingLayout;

        auto* bank                        = Application::Get().GetCurrentBank();
        const bool justOpened             = m_Active && !wasQuestionWindowOpen;
        if (!m_Active || !bank)
        {
            wasQuestionWindowOpen         = false;
            return;
        }

        if (justOpened)
        {
            lastCorrectAnswer = -1;
            question          = {};
            newAnswer         = {};

            std::memset(questionText,      0, sizeof(questionText));
            std::memset(explanationText,   0, sizeof(explanationText));
            std::memset(answerText,        0, sizeof(answerText));
            std::memset(correctAnswerText, 0, sizeof(correctAnswerText));

            correctAnswerTextNeedsSync = true;
            hasPendingLayout           = false;
            pendingLayout              = {};
            pendingLayoutName          = "";

            if (m_QuestionToEdit >= 0 && m_QuestionToEdit < static_cast<int>(bank->Questions.size()))
            {
                question            = bank->Questions[m_QuestionToEdit];
                if (bank->Layouts.find(question.Layout) == bank->Layouts.end())
                    question.Layout = "Default";

                for (size_t i = 0; i < question.Answers.size(); ++i)
                {
                    if (question.Answers[i].Type == AnswerType::Mark && Answer::IsType<bool>(question.Answers[i].CorrectAnswer) &&
                        Answer::GetValue<bool>(question.Answers[i].CorrectAnswer))
                    {
                        lastCorrectAnswer = static_cast<int>(i);
                    }
                }

                std::snprintf(questionText,    sizeof(questionText),    "%s", question.Text.c_str());
                std::snprintf(explanationText, sizeof(explanationText), "%s", question.Explanation.c_str());
            }

            if (bank->Layouts.find(question.Layout) == bank->Layouts.end())
                question.Layout = "Default";
        }

        auto& session                     = Application::Get().GetSession();
        auto layoutPanel                  = As<Panel, LayoutPanel>(Application::Get().GetPanel("LayoutPanel"));
        if (layoutPanel && m_Active)
        {
            std::string savedLayoutName;
            QuestionLayout savedLayout;
            if (layoutPanel->ConsumeSavedLayout(savedLayoutName, savedLayout))
            {
                hasPendingLayout   = true;
                pendingLayout      = savedLayout;
                pendingLayoutName  = savedLayoutName;
                question.Layout    = savedLayoutName;
            }
        }

        // Window Size and Position
        {
            int windowX, windowY;
            glfwGetWindowPos(Application::Get().GetWindow(), &windowX, &windowY);

            const float frameHeight = ImGui::GetFrameHeight();
            const float x           = static_cast<float>(windowX) + (session.Width / 4.0f);
            const float y           = static_cast<float>(windowY) + frameHeight;

            ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Once);

            const float width       = static_cast<float>(session.Width) / 2.0f;
            const float height      = static_cast<float>(session.Height) - frameHeight;
            ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Once);
        }

        ImGui::SetNextWindowSizeConstraints({ 400, 500 }, { FLT_MAX, FLT_MAX });
        ImGui::Begin(m_Name.c_str(), &m_Active, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse);

        ImGui::BeginChild("##Child", ImVec2(0, ImGui::GetContentRegionAvail().y - 23.0f), true);

        const float width       = ImGui::GetContentRegionAvail().x;
        const ImVec2 buttonSize = { width, 100.0f };

        ImGui::BeginGroup();
        {
            std::shared_ptr<Image> image = Application::Get().GetWhiteImage();
            if (question.Image > 0)
            {
                auto it = bank->Images.find(question.Image);
                if (it != bank->Images.end() && it->second)
                    image = it->second;
            }

            ImGui::PushID("QuestionImage");

            const ImVec2 cursor = ImGui::GetCursorScreenPos();
            const bool clicked  = ImGui::InvisibleButton("##ImageButton", buttonSize);
            const bool hovered  = ImGui::IsItemHovered();
            const bool active   = ImGui::IsItemActive();

            static bool imageSelectorJustOpened = false;
            if (clicked)
            {
                ImGui::OpenPopup("ImageSelector");
                imageSelectorJustOpened = true;
            }

            if (ImGui::BeginPopup("ImageSelector"))
            {
                static std::shared_ptr<Image> clipImage = nullptr;
                static std::vector<std::shared_ptr<Image>> recentImages;
                const float previewSize                 = 60.0f;
                const float columnWidth                 = previewSize;
                const float popupWidth                  = 6.0f * columnWidth - PADDING * 2.0f;

                if (imageSelectorJustOpened || !clipImage)
                {
                    clipImage                           = nullptr;
                    auto newImage                       = Application::Get().GetClipboardImage();
                    if (newImage)
                        clipImage                       = newImage;

                    recentImages.clear();
                    recentImages.resize(AppSession::MAX_RECENT_IMAGES);

                    for (size_t i = 0; i < AppSession::MAX_RECENT_IMAGES; i++)
                    {
                        auto& imageData     = session.RecentImages[i];
                        if (imageData.Empty())
                        {
                            recentImages[i] = nullptr;
                            continue;
                        }

                        recentImages[i]     = Image::Create(imageData.Data, imageData.Width, imageData.Height);
                    }
                }

                if (CustomButton("Procurar Imagem", { popupWidth / 2.0f, 120.0f }))
                {
                    std::string path;
                    if (FileDialog::Open({ { "Images", "*" } }, "", path) == FileDialogResult::SUCCESS)
                    {
                        const auto hash    = HashString(path);
                        bank->Images[hash] = LoadImage(path);
                        question.Image     = hash;
                        ImGui::CloseCurrentPopup();
                    }
                }

                ImGui::SameLine();

                ImGui::BeginDisabled(clipImage == nullptr);
                if (ImageButton("Área de Transferência", clipImage, { popupWidth / 2.0f, 120.0f }, clipImage == nullptr))
                {
                    auto handle            = Application::Get().LoadClipboardImage(clipImage);
                    if (handle)
                    {
                        auto it            = bank->Images.find(handle);
                        if (it != bank->Images.end())
                            question.Image = handle;
                    }
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndDisabled();

                ImGui::SeparatorText("Imagens Recentes");

                ImGui::BeginChild("##RecentImagesChild", { popupWidth, columnWidth + PADDING }, false);
                auto size               = ImGui::GetContentRegionAvail();

                const size_t imageCount = std::min(session.RecentImagesIndex, AppSession::MAX_RECENT_IMAGES);
                const int columns       = (int)AppSession::MAX_RECENT_IMAGES;
                int imageToRemove       = -1;

                if (ImGui::BeginTable("##RecentImages", columns, ImGuiTableFlags_SizingFixedSame))
                {
                    for (int i = 0; i < columns; i++)
                    {
                        ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed, columnWidth);
                    }

                    ImGui::TableNextRow();

                    for (size_t column = 0; column < imageCount; ++column)
                    {
                        ImGui::TableSetColumnIndex(static_cast<int>(column));

                        auto& imageTexture = recentImages[column];
                        if (!imageTexture)
                            continue;

                        ImGui::PushID(static_cast<int>(column));

                        bool removeClicked         = false;
                        const bool selected        = ImageSelectButton(imageTexture, { previewSize, previewSize }, removeClicked);

                        if (selected)
                        {
                            auto curTime           = time(nullptr);
                            auto hash              = static_cast<uint64_t>(curTime);
                            HashCombine(hash, imageTexture->GetWidth(), imageTexture->GetHeight());

                            if (hash)
                            {
                                bank->Images[hash] = imageTexture;
                                question.Image     = hash;
                                Application::Get().PromoteRecentImage(column);
                            }

                            ImGui::PopID();

                            ImGui::CloseCurrentPopup();
                            break;
                        }

                        if (removeClicked)
                        {
                            imageToRemove         = static_cast<int>(column);
                        }

                        ImGui::PopID();
                    }

                    ImGui::EndTable();
                }

                if (imageToRemove >= 0)
                {
                    const size_t imageCount          = std::min(session.RecentImagesIndex, AppSession::MAX_RECENT_IMAGES);
                    if (imageToRemove < imageCount)
                    {
                        for (size_t i = imageToRemove; i + 1 < imageCount; ++i)
                        {
                            recentImages[i]          = recentImages[i + 1];
                        }

                        recentImages[imageCount - 1] = nullptr;
                    }

                    Application::Get().RemoveRecentImage(static_cast<size_t>(imageToRemove));
                }

                ImGui::EndChild();

                imageSelectorJustOpened             = false;
                ImGui::EndPopup();
            }

            ImDrawList* drawList  = ImGui::GetWindowDrawList();

            ImU32 backgroundColor = IM_COL32(30, 30, 30, 255);
            if (hovered)
                backgroundColor   = IM_COL32(45, 45, 45, 255);
            if (active)
                backgroundColor   = IM_COL32(60, 60, 60, 255);

            drawList->AddRectFilled(
                cursor,
                cursor + buttonSize,
                backgroundColor,
                4.0f
            );

            const float imageWidth  = static_cast<float>(image->GetWidth());
            const float imageHeight = static_cast<float>(image->GetHeight());

            if (imageWidth > 0.0f && imageHeight > 0.0f)
            {
                const float imageAspect    = imageWidth / imageHeight;
                const float viewportAspect = buttonSize.x / buttonSize.y;

                ImVec2 imageSize;
                if (viewportAspect > imageAspect)
                {
                    imageSize.y = buttonSize.y;
                    imageSize.x = imageSize.y * imageAspect;
                }
                else
                {
                    imageSize.x = buttonSize.x;
                    imageSize.y = imageSize.x / imageAspect;
                }

                const ImVec2 imagePos = {
                    cursor.x + (buttonSize.x - imageSize.x) * 0.5f,
                    cursor.y + (buttonSize.y - imageSize.y) * 0.5f
                };

                drawList->AddImage(
                    (ImTextureID)image->GetID(),
                    imagePos,
                    imagePos + imageSize
                );

                if (question.Image == 0)
                {
                    const std::string text = "Arraste ou selecione uma imagem!";

                    drawList->AddRectFilled(
                        imagePos,
                        imagePos + imageSize,
                        IM_COL32(0, 0, 0, hovered ? 120 : 90),
                        4.0f
                    );

                    const float lineHeight = ImGui::GetTextLineHeight();
                    const float y          = imagePos.y + (imageSize.y - lineHeight) * 0.5f;

                    const ImVec2 textSize  = ImGui::CalcTextSize(text.c_str());
                    const float x          = imagePos.x + (imageSize.x - textSize.x) * 0.5f;

                    drawList->AddText(
                        ImVec2(x, y),
                        IM_COL32(255, 255, 255, 255),
                        text.c_str()
                    );
                }
            }

            if (hovered)
            {
                drawList->AddRect(
                    cursor,
                    cursor + buttonSize,
                    active ? IM_COL32(255, 255, 255, 220) : IM_COL32(255, 255, 255, 150),
                    4.0f,
                    0,
                    active ? 2.0f : 1.0f
                );
            }
            else
            {
                drawList->AddRect(
                    cursor,
                    cursor + buttonSize,
                    IM_COL32(100, 100, 100, 180),
                    4.0f
                );
            }

            ImGui::PopID();
        }
        ImGui::EndGroup();

        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(ExternalDragDrop::PayloadType))
            {
                const auto& files           = Application::Get().GetExternalDragDrop().GetPaths();

                for (const auto& file : files)
                {
                    const std::string path  = file.string();
                    const auto hash         = HashString(path);

                    bank->Images[hash]      = LoadImage(path);
                    question.Image          = hash;

                    // One image is enough for this question.
                    break;
                }
            }

            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IMAGES_ITEM"))
            {
                uint64_t handle             = *(uint64_t*)payload->Data;
                if (handle)
                {
                    auto it                 = bank->Images.find(handle);
                    if (it != bank->Images.end())
                        question.Image      = handle;
                }
            }

            ImGui::EndDragDropTarget();
        }

        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
            ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V))
        {
            if (!ImGui::GetIO().WantTextInput)
            {
                auto handle            = Application::Get().LoadClipboardImage();
                if (handle)
                {
                    auto it            = bank->Images.find(handle);
                    if (it != bank->Images.end())
                        question.Image = handle;
                }
            }
        }

        ImGui::Text("Texto da Questão:");
        ImGui::InputTextMultiline("##Text", questionText, sizeof(questionText), ImVec2(width, 50.0f), ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_WordWrap);

        ImGui::Text("Explicação:");
        ImGui::InputTextMultiline("##Explanation", explanationText, sizeof(explanationText), ImVec2(width, 50.0f), ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_WordWrap);

        const float lineCount  = static_cast<float>(std::max(CalculateCategoryLineCount(question.Categories, width), 1));
        const float textHeight = lineCount * ImGui::GetTextLineHeight() + (lineCount - 1.0f + 4.0f) * ImGui::GetStyle().ItemSpacing.y;

        ImGui::BeginChild("##NewQuestionCategories", { 0, textHeight }, true);
        DrawCategoryTexts(question.Categories, width, true);
        ImGui::EndChild();

        if (ImGui::Button("Adicionar Categoria"))
            ImGui::OpenPopup("CategorySelector");

        if (ImGui::BeginPopup("CategorySelector"))
        {
            static char searchBuffer[128] = {};
            static char newCategory[128]  = {};

            ImGui::Text("Pesquisar:");
            ImGui::InputText("##Search", searchBuffer, sizeof(searchBuffer), ImGuiInputTextFlags_AutoSelectAll);

            auto toLower = [](std::string value)
            {
                std::transform(value.begin(), value.end(), value.begin(), [](unsigned char p_Char)
                {
                    return static_cast<char>(std::tolower(p_Char));
                });

                return value;
            };

            const std::string search = toLower(searchBuffer);
            auto hasCategory         = [&](const std::string& p_Category)
            {
                std::stringstream ss(question.Categories);
                std::string current;

                while (std::getline(ss, current, ';'))
                {
                    if (current == p_Category)
                        return true;
                }
                return false;
            };

            auto addCategory         = [&](const std::string& p_Category)
            {
                if (p_Category.empty())
                    return;

                std::stringstream ss(question.Categories);
                std::string current;

                while (std::getline(ss, current, ';'))
                {
                    if (current == p_Category)
                        return;
                }

                if (!question.Categories.empty())
                    question.Categories += ';';
                question.Categories     += p_Category;
            };

            auto removeCategory      = [&](const std::string& p_Category)
            {
                std::stringstream ss(question.Categories);
                std::string current;
                std::string result;

                while (std::getline(ss, current, ';'))
                {
                    if (current == p_Category)
                        continue;

                    if (!result.empty())
                        result     += ';';
                    result         += current;
                }

                question.Categories = std::move(result);
            };

            const auto size = ImGui::GetContentRegionAvail();
            ImGui::SetNextWindowSizeConstraints({ size.x, 50.0f }, { size.x, 150.0f });
            ImGui::BeginChild("##Categories", { 0, 0 }, true);
            {
                std::stringstream ss(bank->Categories);
                std::string category;

                while (std::getline(ss, category, ';'))
                {
                    if (!search.empty())
                    {
                        const std::string categoryLower = toLower(category);
                        if (categoryLower.find(search) == std::string::npos)
                        {
                            continue;
                        }
                    }

                    const bool selected = hasCategory(category);
                    if (ImGui::Selectable(category.c_str(), selected))
                    {
                        if (selected)
                            removeCategory(category);
                        else
                            addCategory(category);

                        searchBuffer[0] = '\0';
                        ImGui::CloseCurrentPopup();
                    }
                }
            }

            ImGui::EndChild();

            ImGui::BeginChild("##AddCategory", { 0, ImGui::GetFrameHeight() + 4 * ImGui::GetStyle().ItemSpacing.y }, true);

            auto createCategory = [&]()
            {
                std::string category(newCategory);
                if (category.empty())
                    return;

                // Add to bank only if it does not already exist.
                bool exists = false;
                {
                    std::stringstream ss(bank->Categories);
                    std::string current;

                    while (std::getline(ss, current, ';'))
                    {
                        if (current == category)
                        {
                            exists = true;
                            break;
                        }
                    }
                }

                if (!exists)
                {
                    if (!bank->Categories.empty())
                        bank->Categories += ';';
                    bank->Categories     += category;
                }

                addCategory(category);
                newCategory[0]            = '\0';
            };

            if (ImGui::InputText("##Category", newCategory, sizeof(newCategory), ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue))
            {
                createCategory();
            }

            ImGui::SameLine();

            if (ImGui::Button(" + "))
                createCategory();

            ImGui::EndChild();

            ImGui::EndPopup();
        }

        if (bank->Layouts.empty())
            bank->Layouts["Default"] = QuestionLayout{};

        ImGui::Text("Layout:");
        ImGui::SameLine();
        if (ImGui::BeginCombo("##QuestionLayout", question.Layout.c_str()))
        {
            for (const auto& [name, layout] : bank->Layouts)
            {
                const bool selected = question.Layout == name;
                if (ImGui::Selectable(name.c_str(), selected))
                    question.Layout = name;

                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        if (ImGui::Button("Editar layout"))
        {
            As<Panel, LayoutPanel>(Application::Get().GetPanel("LayoutPanel"))->Open(question.Layout, false, true);
        }
        ImGui::SameLine();
        if (ImGui::Button("Novo layout"))
        {
            As<Panel, LayoutPanel>(Application::Get().GetPanel("LayoutPanel"))->Open("", true, true);
        }

        ImGui::BeginChild("##Answers", { 0, 0 }, true);

        ImGui::Text("Multipla Escolha:"); ImGui::SameLine();
        if (ImGui::Checkbox("##MultipleAnswer", &question.Multiple))
        {
            if (!question.Multiple && lastCorrectAnswer >= 0 && lastCorrectAnswer < static_cast<int>(question.Answers.size()))
            {
                for (size_t i = 0; i < question.Answers.size(); ++i)
                {
                    if (i == static_cast<size_t>(lastCorrectAnswer))
                        question.Answers[i].CorrectAnswer = true;
                    else
                        question.Answers[i].CorrectAnswer = false;
                }
            }
        }

        float height = newAnswer.Type == AnswerType::Mark ? 165.0f : 240.0f;
        ImGui::BeginChild("##NewAnswer", { 0.0f, height }, true);
        {
            ImGui::Text("Texto:");
            if (ImGui::InputText("##NewAnswer", answerText, sizeof(answerText), ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue))
            {
                newAnswer.Text = answerText;
                answerText[0]  = '\0';
            }

            int currentItem                    = (int)newAnswer.Type;
            if (ImGui::Combo("##NewAnswerType", &currentItem, "Marcar\0Escrever\0\0"))
            {
                newAnswer.Type                 = (AnswerType)currentItem;
                if (newAnswer.Type == AnswerType::Mark)
                {
                    newAnswer.InputValueType   = InputType::Text;
                    newAnswer.Value            = false;
                    newAnswer.CorrectAnswer    = false;
                }
                else
                {
                    newAnswer.InputValueType   = InputType::Text;
                    newAnswer.Value            = std::string{};
                    newAnswer.CorrectAnswer    = std::string{};
                    correctAnswerTextNeedsSync = true;
                }
            }

            if (newAnswer.Type == AnswerType::Input)
            {
                int inputType                   = static_cast<int>(newAnswer.InputValueType);
                if (ImGui::Combo("Tipo do Input", &inputType, "Texto\0Inteiro\0Decimal\0\0"))
                {
                    newAnswer.InputValueType    = static_cast<InputType>(inputType);
                    if (newAnswer.InputValueType == InputType::Text)
                    {
                        newAnswer.Value         = std::string{};
                        newAnswer.CorrectAnswer = std::string{};
                    }
                    else if (newAnswer.InputValueType == InputType::Integer)
                    {
                        newAnswer.Value         = 0;
                        newAnswer.CorrectAnswer = 0;
                    }
                    else
                    {
                        newAnswer.Value         = 0.0f;
                        newAnswer.CorrectAnswer = 0.0f;
                    }
                    correctAnswerTextNeedsSync  = true;
                }

                ImGui::Text("Resposta correta:");
                if (newAnswer.InputValueType == InputType::Text)
                {
                    if (correctAnswerTextNeedsSync)
                    {
                        const auto* value          = std::get_if<std::string>(&newAnswer.CorrectAnswer);
                        std::snprintf(correctAnswerText, sizeof(correctAnswerText), "%s", value ? value->c_str() : "");
                        correctAnswerTextNeedsSync = false;
                    }
                    if (ImGui::InputText("##NewCorrectText", correctAnswerText, sizeof(correctAnswerText)))
                        newAnswer.CorrectAnswer    = correctAnswerText;
                }
                else if (newAnswer.InputValueType == InputType::Integer)
                {
                    auto value                  = std::get<int>(newAnswer.CorrectAnswer);
                    if (ImGui::InputInt("##NewCorrectInt", &value))
                        newAnswer.CorrectAnswer = value;
                }
                else
                {
                    auto value                  = std::get<float>(newAnswer.CorrectAnswer);
                    if (ImGui::InputFloat("##NewCorrectFloat", &value))
                        newAnswer.CorrectAnswer = value;
                }
            }

            ImGui::BeginGroup();
            {
                std::shared_ptr<Image> image = Application::Get().GetWhiteImage();
                if (newAnswer.Image > 0)
                {
                    auto it   = bank->Images.find(newAnswer.Image);
                    if (it != bank->Images.end() && it->second)
                        image = it->second;
                }

                ImGui::PushID("NewAnswerImage");

                const auto size               = ImGui::GetContentRegionAvail();
                const ImVec2 answerButtonSize = { size.x * 0.75f, 50.0f };

                const ImVec2 cursor = ImGui::GetCursorScreenPos();
                const bool clicked  = ImGui::InvisibleButton("##NewAnswerImageButton", answerButtonSize);
                const bool hovered  = ImGui::IsItemHovered();
                const bool active   = ImGui::IsItemActive();

                if (clicked)
                {
                    std::string path;
                    if (FileDialog::Open({ { "Images", "*" } }, "", path) == FileDialogResult::SUCCESS)
                    {
                        const auto hash    = HashString(path);
                        bank->Images[hash] = LoadImage(path);
                        newAnswer.Image    = hash;
                        ImGui::CloseCurrentPopup();
                    }
                }

                ImDrawList* drawList  = ImGui::GetWindowDrawList();

                ImU32 backgroundColor = IM_COL32(30, 30, 30, 255);
                if (hovered)
                    backgroundColor   = IM_COL32(45, 45, 45, 255);
                if (active)
                    backgroundColor   = IM_COL32(60, 60, 60, 255);

                drawList->AddRectFilled(
                    cursor,
                    cursor + answerButtonSize,
                    backgroundColor,
                    4.0f
                );

                const float imageWidth  = static_cast<float>(image->GetWidth());
                const float imageHeight = static_cast<float>(image->GetHeight());

                if (imageWidth > 0.0f && imageHeight > 0.0f)
                {
                    const float imageAspect    = imageWidth / imageHeight;
                    const float viewportAspect = answerButtonSize.x / answerButtonSize.y;

                    ImVec2 imageSize;
                    if (viewportAspect > imageAspect)
                    {
                        imageSize.y = answerButtonSize.y;
                        imageSize.x = imageSize.y * imageAspect;
                    }
                    else
                    {
                        imageSize.x = answerButtonSize.x;
                        imageSize.y = imageSize.x / imageAspect;
                    }

                    const ImVec2 imagePos = {
                        cursor.x + (answerButtonSize.x - imageSize.x) * 0.5f,
                        cursor.y + (answerButtonSize.y - imageSize.y) * 0.5f
                    };

                    drawList->AddImage(
                        (ImTextureID)image->GetID(),
                        imagePos,
                        imagePos + imageSize
                    );

                    if (newAnswer.Image == 0)
                    {
                        const std::string text = "Arraste ou selecione uma imagem!";

                        drawList->AddRectFilled(
                            imagePos,
                            imagePos + imageSize,
                            IM_COL32(0, 0, 0, hovered ? 120 : 90),
                            4.0f
                        );

                        const float lineHeight = ImGui::GetTextLineHeight();
                        const float y          = imagePos.y + (imageSize.y - lineHeight) * 0.5f;

                        const ImVec2 textSize  = ImGui::CalcTextSize(text.c_str());
                        const float x          = imagePos.x + (imageSize.x - textSize.x) * 0.5f;

                        drawList->AddText(
                            ImVec2(x, y),
                            IM_COL32(255, 255, 255, 255),
                            text.c_str()
                        );
                    }
                }

                if (hovered)
                {
                    drawList->AddRect(
                        cursor,
                        cursor + answerButtonSize,
                        active ? IM_COL32(255, 255, 255, 220) : IM_COL32(255, 255, 255, 150),
                        4.0f,
                        0,
                        active ? 2.0f : 1.0f
                    );
                }
                else
                {
                    drawList->AddRect(
                        cursor,
                        cursor + answerButtonSize,
                        IM_COL32(100, 100, 100, 180),
                        4.0f
                    );
                }

                ImGui::PopID();
            }
            ImGui::EndGroup();

            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(ExternalDragDrop::PayloadType))
                {
                    const auto& files           = Application::Get().GetExternalDragDrop().GetPaths();
                    for (const auto& file : files)
                    {
                        const std::string path  = file.string();
                        const auto hash         = HashString(path);

                        bank->Images[hash]      = LoadImage(path);
                        newAnswer.Image         = hash;

                        // One image is enough for this question.
                        break;
                    }
                }

                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("IMAGES_ITEM"))
                {
                    uint64_t handle = *(uint64_t*)payload->Data;
                    if (handle)
                    {
                        auto it = bank->Images.find(handle);
                        if (it != bank->Images.end())
                            newAnswer.Image = handle;
                    }
                }

                ImGui::EndDragDropTarget();
            }

            if (ImGui::Button("Adicionar"))
            {
                if (answerText[0] != '\0')
                    newAnswer.Text = answerText;

                auto& answer               = question.Answers.emplace_back();
                answer                     = newAnswer;

                newAnswer                  = {};
                answerText[0]              = '\0';
                correctAnswerText[0]       = '\0';
                correctAnswerTextNeedsSync = true;
            }
        }
        ImGui::EndChild();

        bool hasCorrectAnswer = false;

        ImGui::SetNextWindowSizeConstraints({ 0, 150.0f }, { FLT_MAX, FLT_MAX });
        ImGui::BeginChild("##AnswerOptions", { 0, 0 }, true);
        {
            std::vector<int> questionsToDelete;
            if (ImGui::BeginTable("AnswerOptions", 3, ImGuiTableFlags_SizingStretchProp))
            {
                ImGui::TableSetupColumn("A", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("B", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("C", ImGuiTableColumnFlags_WidthStretch);

                const size_t answerCount = question.Answers.size();
                for (size_t i = 0; i < answerCount; i += 3)
                {
                    ImGui::TableNextRow();

                    for (int column = 0; column < 3; column++)
                    {
                        const size_t answerIndex = i + column;
                        ImGui::TableNextColumn();

                        if (answerIndex >= answerCount)
                            continue;

                        int index = static_cast<int>(answerIndex);
                        ImGui::PushID(index);

                        auto& answer = question.Answers[answerIndex];
                        bool popStyleColor = false;
                        auto markedAnswer = Answer::GetIfValue<bool>(answer.CorrectAnswer);

                        if (markedAnswer && *markedAnswer)
                        {
                            ImGui::PushStyleColor(ImGuiCol_Text, { 0.0f, 1.0f, 0.0f, 1.0f });
                            popStyleColor = true;
                        }

                        if (answer.Type == AnswerType::Mark)
                        {
                            bool value = markedAnswer ? *markedAnswer : false;
                            if (ImGui::Checkbox("##CorrectAnswer", &value))
                            {
                                answer.CorrectAnswer = value;
                                if (value)
                                {
                                    if (lastCorrectAnswer >= 0 && lastCorrectAnswer < question.Answers.size() && !question.Multiple)
                                    {
                                        question.Answers[lastCorrectAnswer].CorrectAnswer = false;
                                    }
                                    lastCorrectAnswer = index;
                                }
                                else if (lastCorrectAnswer == index)
                                {
                                    lastCorrectAnswer = -1;
                                }
                            }

                            if (value)
                                hasCorrectAnswer = true;

                            ImGui::SameLine();
                        }

                        if (question.Answers.size() > 1ull)
                        {
                            ImGui::Text("(%c)", 'A' + static_cast<char>(index));
                            ImGui::SameLine();
                        }

                        if (answer.Image != 0)
                        {
                            auto image = bank->Images.find(answer.Image);
                            if (image != bank->Images.end() && image->second)
                            {
                                ImGui::Image((ImTextureID)image->second->GetID(), { 50.0f, 50.0f });
                                ImGui::SameLine();
                            }
                        }

                        if (!answer.Text.empty())
                        {
                            ImGui::PushTextWrapPos();
                            ImGui::TextUnformatted(answer.Text.c_str());
                            ImGui::PopTextWrapPos();
                        }

                        if (answer.Type == AnswerType::Input)
                        {
                            const ImVec2 size = { 140.0f, 67.0f };
                            ImGui::BeginChild("##InputAnswer", size, true);

                            const float inputWidth = size.x - 15.0f;

                            ImGui::SetNextItemWidth(inputWidth);

                            int inputType = static_cast<int>(answer.InputValueType);
                            if (ImGui::Combo("##AnswerInputType", &inputType, "Texto\0Inteiro\0Decimal\0\0"))
                            {
                                answer.InputValueType = static_cast<InputType>(inputType);
                                if (answer.InputValueType == InputType::Text)
                                    answer.CorrectAnswer = std::string{};
                                else if (answer.InputValueType == InputType::Integer)
                                    answer.CorrectAnswer = 0;
                                else
                                    answer.CorrectAnswer = 0.0f;
                            }

                            if (answer.InputValueType == InputType::Text && !Answer::IsType<std::string>(answer.CorrectAnswer))
                                answer.CorrectAnswer = std::string{};
                            else if (answer.InputValueType == InputType::Integer && !Answer::IsType<int>(answer.CorrectAnswer))
                                answer.CorrectAnswer = 0;
                            else if (answer.InputValueType == InputType::Decimal && !Answer::IsType<float>(answer.CorrectAnswer))
                                answer.CorrectAnswer = 0.0f;

                            if (auto correctAnswer = Answer::GetIfValue<std::string>(answer.CorrectAnswer))
                            {
                                static char inputText[1024] = {};
                                if (!ImGui::IsItemActive())
                                    strcpy_s(inputText, sizeof(inputText), correctAnswer->c_str());

                                if (ImGui::InputTextMultiline("##InputText", inputText, sizeof(inputText), { inputWidth, 25.0f }, ImGuiInputTextFlags_WordWrap))
                                {
                                    answer.CorrectAnswer = inputText;
                                }

                                hasCorrectAnswer = true;
                            }
                            else if (auto correctAnswer = Answer::GetIfValue<float>(answer.CorrectAnswer))
                            {
                                float value = *correctAnswer;
                                if (ImGui::InputFloat("##InputFloat", &value))
                                {
                                    answer.CorrectAnswer = value;
                                }

                                hasCorrectAnswer = true;
                            }
                            else if (auto correctAnswer = Answer::GetIfValue<int>(answer.CorrectAnswer))
                            {
                                int value = *correctAnswer;
                                if (ImGui::InputInt("##InputInt", &value))
                                {
                                    answer.CorrectAnswer = value;
                                }

                                hasCorrectAnswer = true;
                            }
                            ImGui::EndChild();
                        }

                        ImGui::SameLine();

                        if (ImGui::SmallButton("X"))
                            questionsToDelete.push_back(index);

                        if (popStyleColor)
                        {
                            ImGui::PopStyleColor();
                        }

                        ImGui::PopID();
                    }
                }

                ImGui::EndTable();
            }

            if (!questionsToDelete.empty())
            {
                for (auto& index : questionsToDelete)
                {
                    if (index < 0 || index >= question.Answers.size())
                        continue;

                    question.Answers.erase(question.Answers.begin() + (size_t)index);
                }
            }
        }
        ImGui::EndChild();

        ImGui::EndChild();

        ImGui::EndChild();

        if (ImGui::Button("Cancelar", ImVec2(100, 0)))
        {
            question           = {};

            questionText[0]    = '\0';
            explanationText[0] = '\0';
            answerText[0]      = '\0';

            lastCorrectAnswer  = -1;
            m_QuestionToEdit   = -1;
            m_Active           = false;
        }

        ImGui::SameLine();

        const bool canSave =
            (questionText[0] != '\0' || question.Image > 0) &&
            hasCorrectAnswer && question.Answers.size() > 0;

        ImGui::BeginDisabled(!canSave);

        if (ImGui::Button("Salvar", ImVec2(100, 0)))
        {
            question.Text                         = questionText;
            question.Explanation                  = explanationText;

            if (hasPendingLayout)
            {
                pendingLayout.Name               = pendingLayoutName;
                question.Layout                  = pendingLayoutName;
                bank->Layouts[pendingLayoutName] = pendingLayout;
            }

            if (m_QuestionToEdit >= 0 && m_QuestionToEdit < static_cast<int>(bank->Questions.size()))
            {
                bank->Questions[m_QuestionToEdit] = question;
            }
            else
            {
                question.ID = bank->GetNextQuestionID();
                bank->Questions.push_back(question);
            }


            question           = {};
            newAnswer          = {};

            questionText[0]    = '\0';
            explanationText[0] = '\0';
            answerText[0]      = '\0';

            m_QuestionToEdit   = -1;
            m_Active           = false;
        }

        ImGui::EndDisabled();

        ImGui::End();

        wasQuestionWindowOpen = m_Active;
    }

} // namespace QB
