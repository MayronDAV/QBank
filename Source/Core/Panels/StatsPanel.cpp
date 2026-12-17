#include "StatsPanel.h"
#include "Application.h"
#include "UI/Utils.h"

// lib
#include <imgui.h>
#include <imgui_internal.h>



namespace QB
{
    StatsPanel::StatsPanel()
        : Panel("##StatsWindow", false)
    {
    }

    void StatsPanel::OnImGui()
    {
        if (!m_Active) return;

        auto* bank   = Application::Get().GetCurrentBank();
        if (!bank) return;

        auto& status = bank->CurStatus;

        // Window Size and Position
        {
            auto& session = Application::Get().GetSession();

            int windowX, windowY;
            glfwGetWindowPos(Application::Get().GetWindow(), &windowX, &windowY);

            const float frameHeight = Application::Get().GetTitlebarHeight();

            const float x           = static_cast<float>(windowX) + UI::SIDEBAR_WIDTH;
            const float y           = static_cast<float>(windowY) + frameHeight;
            ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Once);

            const float width       = session.Width <= 850 ? session.Width - 100.0f: static_cast<float>(session.Width) * 0.6f;
            const float height      = static_cast<float>(session.Height) - frameHeight;
            ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
        }

        ImGui::Begin(m_Name.c_str(), &m_Active, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);

        const auto size = ImGui::GetContentRegionAvail();
        ImGui::BeginChild("##StatusInfo", { 0.0f, size.y - 23.0f }, false);

        ImGui::Text("Respostas Corretas: %i/%i", status.CorrectAnswers, status.TotalAnswers);

        if (status.CorrectAnswers == status.TotalAnswers)
        {
            ImGui::TextColored({ 0.0f, 1.0f, 0.0f, 1.0f }, "Parabéns, você acertou todas as questões!!!");
        }
        else
        {
            if (ImGui::TreeNodeEx("Respostas Incorretas", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding))
            {
                ImGui::BeginChild("##IncorrectAnswers", { 0.0f, 0.0f }, true);

                for (size_t i = 0; i < status.IncorrectQuestions.size(); ++i)
                {
                    auto& question            = bank->Questions[status.IncorrectQuestions[i]];
                    uint32_t questionToDelete = UINT32_MAX;
                    Application::Get().DrawQuestionDetails(question, questionToDelete, false, false, false, true);
                }

                ImGui::EndChild();
                ImGui::TreePop();
            }
        }

        ImGui::EndChild();

        // TODO: Add a way to save the status of each attempt and show it somewhere
        if (ImGui::Button("Fechar", ImVec2(100, 0)))
        {
            bank->CurStatus = {};
            for (auto& question : bank->Questions)
            {
                for (auto& answer : question.Answers)
                {
                    std::visit([&](auto& data)
                    {
                        using T = std::decay_t<decltype(data)>;
                        if constexpr (std::is_same_v<T, bool>)
                        {
                            data = false;
                        }
                        else if constexpr (std::is_same_v<T, std::string>)
                        {
                            data = "";
                        }
                        else if constexpr (std::is_same_v<T, float>)
                        {
                            data = 0.0f;
                        }
                        else if constexpr (std::is_same_v<T, int>)
                        {
                            data = 0;
                        }

                    }, answer.Value);
                }
            }
            m_Active = false;
        }

        ImGui::End();
    }

} // namespace QB
