#include "LayoutPanel.h"
#include "Application.h"
#include "UI/Utils.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>



namespace QB
{
    LayoutPanel::LayoutPanel()
        : Panel("##LayoutEditor", false)
    {
    }

    void LayoutPanel::Open(const std::string& p_Name, bool p_NewLayout, bool p_DeferApply)
    {
        auto* bank       = Application::Get().GetCurrentBank();
        if (!bank)
            return;

        m_NewLayout      = p_NewLayout;
        m_DeferApply     = p_DeferApply;
        m_HasSavedLayout = false;
        m_OriginalName   = p_Name;
        if (p_NewLayout)
        {
            m_Draft      = {};
            m_Draft.Name = "Novo Layout";
        }
        else
        {
            auto it = bank->Layouts.find(p_Name);
            if (it == bank->Layouts.end())
                return;

            m_Draft = it->second;
        }

        std::snprintf(m_NameBuffer.data(), m_NameBuffer.size(), "%s", m_Draft.Name.c_str());
        m_Active    = true;
    }

    bool LayoutPanel::ConsumeSavedLayout(std::string& p_Name, QuestionLayout& p_Layout)
    {
        if (!m_HasSavedLayout)
            return false;

        p_Name           = m_SavedLayoutName;
        p_Layout         = m_SavedLayout;
        m_HasSavedLayout = false;
        return true;
    }

    void LayoutPanel::OnImGui()
    {
        if (!m_Active)
            return;

        auto* bank    = Application::Get().GetCurrentBank();
        auto& session = Application::Get().GetSession();
        if (!bank || !session.Editable)
        {
            m_Active  = false;
            return;
        }

        // Window Size and Position
        {

            int windowX, windowY;
            glfwGetWindowPos(Application::Get().GetWindow(), &windowX, &windowY);

            const float frameHeight = Application::Get().GetTitlebarHeight();

            const float x           = static_cast<float>(windowX) + UI::SIDEBAR_WIDTH;
            const float y           = static_cast<float>(windowY) + frameHeight;
            ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Once);

            const float width       = session.Width <= 850 ? session.Width - 100.0f : static_cast<float>(session.Width) * 0.7f;
            const float height      = static_cast<float>(session.Height) - frameHeight;
            ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
        }

        ImGui::Begin(m_Name.c_str(), &m_Active, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);

        const ImVec2 content   = ImGui::GetContentRegionAvail();
        const float leftWidth  = std::max(320.0f, content.x * 0.38f);
        const float rightWidth = std::max(320.0f, content.x - leftWidth - ImGui::GetStyle().ItemSpacing.x);

        ImGui::BeginChild("##Left", { leftWidth, content.y }, true);
        ImGui::BeginChild("##LayoutOptions", { 0.0f, content.y - 43.0f }, false);
        {
            if (m_OriginalName == "Default")
                ImGui::BeginDisabled();
            if (ImGui::InputText("Nome", m_NameBuffer.data(), m_NameBuffer.size()))
                m_Draft.Name = m_NameBuffer.data();
            if (m_OriginalName == "Default")
                ImGui::EndDisabled();

            ImGui::SeparatorText("Questão");
            ImGui::DragFloat2("Imagem",             &m_Draft.ImageSize.x,   1.0f, 0.0f,        QuestionLayout::MAX_WIDTH);
            ImGui::DragFloat2("Texto",              &m_Draft.TextSize.x,    1.0f, 0.0f,        QuestionLayout::MAX_WIDTH);
            ImGui::DragFloat2("Opções",             &m_Draft.OptionsSize.x, 1.0f, 0.0f,        QuestionLayout::MAX_WIDTH);
            ImGui::Checkbox("Input na mesma linha", &m_Draft.InputSameline);
            ImGui::DragFloat2("Tamanho do Input",   &m_Draft.InputSize.x,   1.0f, 0.0f,        QuestionLayout::MAX_INPUT_WIDTH);
 

            ImGui::SeparatorText("Imagens das respostas");
            ImGui::DragFloat2("Mínimo",             &m_Draft.AnswerImageMinSize.x, 1.0f, 0.0f, QuestionLayout::MAX_WIDTH);
            ImGui::DragFloat2("Máximo",             &m_Draft.AnswerImageMaxSize.x, 1.0f, 0.0f, QuestionLayout::MAX_WIDTH);
            ImGui::TextWrapped("Valor 0 usa o espaço disponível do conteúdo.");

            m_Draft.Normalize();
        }
        ImGui::EndChild();

        const bool validName = !m_Draft.Name.empty();
        ImGui::BeginDisabled(!validName);
        if (ImGui::Button("Salvar", { 110.0f, 0.0f }))
        {
            const std::string newName   = m_OriginalName == "Default" ? "Default" : m_Draft.Name;
            m_Draft.Name                = newName;

            if (!m_NewLayout && m_OriginalName != newName && m_OriginalName != "Default")
                bank->Layouts.erase(m_OriginalName);

            if (!m_DeferApply)
                bank->Layouts[newName] = m_Draft;

            m_SavedLayoutName          = newName;
            m_SavedLayout              = m_Draft;
            m_HasSavedLayout           = true;
            m_Active                   = false;
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancelar", { 110.0f, 0.0f }))
            m_Active = false;

        ImGui::EndChild();

        ImGui::SameLine();
        ImGui::BeginChild("##LayoutPreview", { rightWidth, content.y }, true);
        {
            ImGui::TextUnformatted("Preview");
            ImGui::Separator();
            ImGui::TextUnformatted("Questão de exemplo");

            const ImVec2 availableImageSize = ImGui::GetContentRegionAvail();
            float width                     = m_Draft.ImageSize.x > 0.0f ? m_Draft.ImageSize.x : availableImageSize.x;
            float height                    = std::max(m_Draft.ImageSize.y, 32.0f);

            if (width < availableImageSize.x)
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableImageSize.x - width) * 0.5f);

            ImGui::BeginChild("##PreviewQuestionImage", { width, height }, false);
            {
                Application::Get().ShowImage(0 /* white image */, width, height);
            }
            ImGui::EndChild();

            // Preview Text
            {
                static const std::string previewText = "Lorem ipsum dolor sit amet consectetur adipiscing elit. Consectetur adipiscing elit quisque faucibus ex sapien vitae. Ex sapien vitae pellentesque sem placerat in id. Placerat in id cursus mi pretium tellus duis. Pretium tellus duis convallis tempus leo eu aenean.";

                const auto availableSize = ImGui::GetContentRegionAvail();
                float wrappedHeight      = UI::CalculateWrappedTextHeight(previewText, availableSize.x, UI::PADDING);
                const ImVec2 textSize    = {
                    m_Draft.TextSize.x > 0.0f ? std::min(m_Draft.TextSize.x, availableSize.x) : availableSize.x,
                    m_Draft.TextSize.y > 0.0f ? std::clamp(m_Draft.TextSize.y, 0.0f, wrappedHeight) : wrappedHeight
                };

                ImGui::BeginChild("##QuestionInfo", { availableSize.x, wrappedHeight }, true);

                if (textSize.x > 0.0f && textSize.x < availableSize.x)
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableSize.x - textSize.x) * 0.5f);

                if (textSize.y < wrappedHeight)
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (wrappedHeight - textSize.y) * 0.5f);
                else if (textSize.y > wrappedHeight)
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (textSize.y - wrappedHeight) * 0.5f);

                ImGui::PushTextWrapPos(availableSize.x - UI::PADDING - ((availableSize.x - textSize.x) * 0.5f));
                ImGui::TextUnformatted(previewText.c_str());
                ImGui::PopTextWrapPos();

                ImGui::EndChild();
            }

            const auto availableOptionsSize = ImGui::GetContentRegionAvail();
            const ImVec2 optionsSize        = {
                m_Draft.OptionsSize.x > 0.0f ? std::min(m_Draft.OptionsSize.x, availableOptionsSize.x) : availableOptionsSize.x,
                m_Draft.OptionsSize.y > 0.0f ? std::min(m_Draft.OptionsSize.y, availableOptionsSize.y) : 0.0f
            };

            if (optionsSize.x < availableOptionsSize.x)
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableOptionsSize.x - optionsSize.x) * 0.5f);

            ImGui::BeginChild("##PreviewOptions", optionsSize, true);
            for (int i = 0; i < 3; ++i)
            {
                ImGui::PushID(i);
                bool marked = i == 0;
                ImGui::Checkbox("Alternativa marcada", &marked);
                ImGui::SameLine();

                const ImVec2 available = ImGui::GetContentRegionAvail();
                float width = std::clamp(available.x, m_Draft.AnswerImageMinSize.x, m_Draft.AnswerImageMaxSize.x);
                float height = std::clamp(available.y, m_Draft.AnswerImageMinSize.y, m_Draft.AnswerImageMaxSize.y);
                Application::Get().ShowImage(0 /* white image */, width, height);

                ImGui::SameLine();
                ImGui::Text("Texto da alternativa");
                ImGui::PopID();
            }

            {
                const ImVec2 available = ImGui::GetContentRegionAvail();
                float width = std::clamp(available.x, m_Draft.AnswerImageMinSize.x, m_Draft.AnswerImageMaxSize.x);
                float height = std::clamp(available.y, m_Draft.AnswerImageMinSize.y, m_Draft.AnswerImageMaxSize.y);
                Application::Get().ShowImage(0 /* white image */, width, height);
                ImGui::SameLine();
            }

            ImGui::TextUnformatted("Entrada de texto da alternativa: ");

            if (m_Draft.InputSameline)
                ImGui::SameLine();

            auto inputSize         = ImGui::GetContentRegionAvail();
            if (m_Draft.InputSize.x > 0.0f)
                inputSize.x        = std::min(m_Draft.InputSize.x, inputSize.x);
            if (m_Draft.InputSize.y > 0.0f)
                inputSize.y        = std::min(m_Draft.InputSize.y, inputSize.y);

            char previewInput[128] = {};
            ImGui::InputTextMultiline("##PreviewInput", previewInput, sizeof(previewInput), inputSize, ImGuiInputTextFlags_WordWrap);

            ImGui::EndChild();
        }
        ImGui::EndChild();
        ImGui::End();
    }

} // namespace QB
