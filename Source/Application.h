#pragma once
#include "Image.h"
#include "ExternalDragDrop.h"
#include "Panel.h"
#include "Definitions.h"

// lib
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>


namespace QB
{
    struct ApplicationPaths
    {
        std::filesystem::path ExecutableDirectory;
        std::filesystem::path WorkingDirectory;
        std::filesystem::path BanksDirectory;
    };

    class Application
    {
        public:
            Application();
            Application(int p_Argc, char** p_Argv);
            ~Application();

            void Run();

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

        private:
            void Init(bool p_LoadStartBank = true);
            void SetupDockspace();
            void BankExportWindow();
            void MainWindow();
            void SideMenuWindow();

        private:
            GLFWwindow* m_Window                  = nullptr;

            AppSession m_Session                  = {};

            std::unordered_map<std::string, Bank> m_Banks;
            Bank* m_Bank                          = nullptr;

            std::unordered_map<std::string, std::shared_ptr<Panel>> m_Panels;

            bool m_BankExportWindow               = false;
            bool m_BankCreateWindow               = false;

            std::vector<std::string> m_BankNames;

            std::string m_CategorySelected        = "";
            std::vector<int> m_FilteredQuestions;

            std::shared_ptr<Image> m_WhiteImage   = nullptr;
            ExternalDragDrop m_ExternalDragDrop;

            ApplicationPaths m_Paths;

            inline static Application* s_Instance = nullptr;
    };

} // namespace QB