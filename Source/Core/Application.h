#pragma once
#include "Image.h"
#include "ExternalDragDrop.h"
#include "Panel.h"
#include "Definitions.h"
#include "UI/Utils.h"

// lib
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

// std
#include <mutex>
#include <functional>
#include <queue>


namespace QB
{
    struct ApplicationPaths
    {
        std::filesystem::path ExecutableDirectory;
        std::filesystem::path WorkingDirectory;
        std::filesystem::path BanksDirectory;
    };

    struct ApplicationIcons
    {
        std::shared_ptr<Image> Logo     = nullptr;
        std::shared_ptr<Image> Close    = nullptr;
        std::shared_ptr<Image> Minimize = nullptr;
        std::shared_ptr<Image> Maximize = nullptr;
        std::shared_ptr<Image> Restore  = nullptr;
    };

    struct ApplicationSpec
    {
        int Argc            = 0;
        char** Argv         = nullptr;
        bool CustomTitlebar = false;
    };

    class Application
    {
        public:
            Application(const ApplicationSpec& p_Spec);
            ~Application();

            void Run();
            void Close() { m_IsRunning = false; }

            template<typename Func>
            void QueueEvent(Func&& p_Func)
            {
                std::scoped_lock<std::mutex> lock(m_EventQueueMutex);
                m_EventQueue.push(p_Func);
            }

            Bank* GetCurrentBank() { return m_Bank; }
            ExternalDragDrop& GetExternalDragDrop() { return m_ExternalDragDrop; }
            std::shared_ptr<Image>& GetWhiteImage() { return m_WhiteImage; }

            std::shared_ptr<Image> GetClipboardImage();
            uint64_t LoadClipboardImage();
            uint64_t LoadClipboardImage(const std::shared_ptr<Image>& p_Image);

            void ImportBank(const std::string& p_AbsPath, bool p_SaveToSession = true);
            void RemoveBank(const std::string& p_AbsPath);
            void ChangeBank(const std::string& p_AbsPath);
            void RemoveRecentImage(size_t p_Index);
            void PromoteRecentImage(size_t p_Index);
            void DrawQuestionDetails(Question& p_Question, uint32_t& p_QuestionToDelete, bool p_IsEditing = true, bool p_FilteredIfNeeded = true, bool p_IsAnswering = true, bool p_ExplanationVisible = false);

            void ShowImage(uint64_t p_Image, float p_Width, float p_Height, float p_Rounding = 4.0f);

            GLFWwindow* GetWindow() { return m_Window; }

            const ApplicationPaths& GetPaths() const { return m_Paths; }
            AppSession& GetSession() { return m_Session; }
            std::shared_ptr<Panel>& GetPanel(const std::string& p_Name) { return m_Panels[p_Name]; }
            static Application& Get() { return *s_Instance; }
            const ApplicationIcons& GetIcons() const { return m_Icons; }
            const ApplicationSpec& GetSpec() const { return m_Spec; }
            float GetTitlebarHeight() const { return m_Spec.CustomTitlebar ? UI::TITLEBAR_HEIGHT : ImGui::GetFrameHeight(); }

        private:
            void Init();
            void SetupDockspace();
            void BankExportWindow();
            void MainWindow();
            void SideMenuWindow();
            void UIDrawTitlebar();
            void UIDrawMenubar();

            void BeginDockspace(ImGuiDockNodeFlags p_DockFlags, ImGuiWindowFlags p_WindowFlags = 0);
            void EndDockspace();

        private:
            ApplicationSpec m_Spec                = {};

            GLFWwindow* m_Window                  = nullptr;

            std::mutex m_EventQueueMutex;
            std::queue<std::function<void()>> m_EventQueue;

            AppSession m_Session                  = {};

            std::vector<std::string> m_BankNames;
            std::unordered_map<std::string, Bank> m_Banks;
            Bank* m_Bank                          = nullptr;

            std::unordered_map<std::string, std::shared_ptr<Panel>> m_Panels;

            bool m_IsRunning                      = false;
            bool m_TitlebarHovered                = false;
            bool m_BankExportWindow               = false;
            bool m_BankCreateWindow               = false;

            std::string m_CategorySelected        = "";
            std::vector<int> m_FilteredQuestions;

            std::shared_ptr<Image> m_WhiteImage   = nullptr;
            ApplicationIcons m_Icons              = {};
            ExternalDragDrop m_ExternalDragDrop;

            ApplicationPaths m_Paths;

            const std::string m_AppName           = "QBank";
            const std::string m_DockspaceWindowID = "QBank-DockspaceWindow";
            const std::string m_DockspaceID       = "QBank-Dockspace";


            inline static Application* s_Instance = nullptr;
    };

} // namespace QB