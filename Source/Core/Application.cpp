#include "Application.h"
#include "FileDialog.h"
#include "Clipboard.h"
#include "Utils.h"
#include "UI/Utils.h"
#include "UI/FontManager.h"
#include "OS.h"
#include "UI/Theme.h"
#include "UI/MaterialDesignIcons.h"

// Panels
#include "Panels/ImagesPanel.h"
#include "Panels/QuestionPanel.h"
#include "Panels/LayoutPanel.h"
#include "Panels/BanksPanel.h"
#include "Panels/StatsPanel.h"

// std
#include <iostream>
#include <sstream>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <ctime>

// lib
#include <glad/glad.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>



namespace QB
{
    #include "Embedded/MaterialDesign.inl"
    #include "Embedded/RobotoBold.inl"
    #include "Embedded/RobotoMedium.inl"
    #include "Embedded/RobotoRegular.inl"
    #include "Embedded/CustomTitlebarIcons.inl"
    #include "Embedded/LogoIcon.inl"

    namespace
    {
        static std::string NormalizeBankPath(const std::filesystem::path& p_Path)
        {
            return std::filesystem::absolute(p_Path).lexically_normal().generic_string();
        }

        static void  WriteString(std::ofstream& p_Out, const std::string& p_Str)
        {
            size_t size = p_Str.size();
            p_Out.write(reinterpret_cast<const char*>(&size), sizeof(size));
            p_Out.write(p_Str.data(), size);
        }

        static std::string ReadString(std::ifstream& p_In)
        {
            size_t size = 0;
            p_In.read(reinterpret_cast<char*>(&size), sizeof(size));

            std::string str(size, '\0');
            p_In.read(&str[0], size);

            return str;
        }

        template<typename... Types>
        static bool WriteVariant(std::ofstream& p_Stream, const std::variant<Types...>& p_Value)
        {
            uint32_t index = static_cast<uint32_t>(p_Value.index());
            p_Stream.write(reinterpret_cast<const char*>(&index), sizeof(index));

            return std::visit([&](const auto& data)
            {
                using T = std::decay_t<decltype(data)>;

                if constexpr (std::is_same_v<T, std::monostate>)
                    return false;
                else if constexpr (std::is_same_v<T, std::string>)
                {
                    WriteString(p_Stream, data);
                    return true;
                }

                p_Stream.write(reinterpret_cast<const char*>(&data), sizeof(T));
                return true;
            }, p_Value);
        }

        template<std::size_t I, typename... Types>
        static void ReadVariantValue(std::ifstream& p_Stream, std::variant<Types...>& p_Result)
        {
            using T = std::variant_alternative_t<I, std::variant<Types...>>;

            T value{};

            if constexpr (std::is_same_v<T, std::monostate>)
                value = std::monostate{};
            else if constexpr (std::is_same_v<T, std::string>)
                value = ReadString(p_Stream);
            else
                p_Stream.read(reinterpret_cast<char*>(&value), sizeof(T));

            p_Result = std::move(value);
        }

        template<typename... Types>
        static void ReadVariant(std::ifstream& p_Stream, std::variant<Types...>& p_Result)
        {
            uint32_t index = 0;
            if (!p_Stream.read(reinterpret_cast<char*>(&index), sizeof(index)) || index >= sizeof...(Types))
            {
                p_Stream.setstate(std::ios::failbit);
                return;
            }

            [&] <std::size_t... I>(std::index_sequence<I...>)
            {
                ((index == I ? (ReadVariantValue<I>(p_Stream, p_Result), true) : false) || ...);
            }(std::index_sequence_for<Types...>{});
        }

        static void EnsureAnswerValue(Answer& p_Answer)
        {
            if (p_Answer.Type == AnswerType::Mark)
            {
                if (!Answer::IsType<bool>(p_Answer.Value))
                    p_Answer.Value = false;
                return;
            }

            if (p_Answer.InputValueType == InputType::Integer)
            {
                if (!Answer::IsType<int>(p_Answer.Value))
                    p_Answer.Value = 0;
            }
            else if (p_Answer.InputValueType == InputType::Decimal)
            {
                if (!Answer::IsType<float>(p_Answer.Value))
                    p_Answer.Value = 0.0f;
            }
            else if (!Answer::IsType<std::string>(p_Answer.Value))
            {
                p_Answer.Value = std::string{};
            }
        }

        static bool IsAnswerCorrect(const Answer& p_Answer)
        {
            if (Answer::IsType<std::monostate>(p_Answer.CorrectAnswer) || Answer::IsType<std::monostate>(p_Answer.Value))
            {
                return false;
            }

            return p_Answer.Value == p_Answer.CorrectAnswer;
        }

        static constexpr uint32_t BANK_VERSION_MIN       = 2U;
        static constexpr uint32_t CURRENT_BANK_VERSION   = 2U;
        static constexpr size_t MAX_QUESTIONS            = 1000000ULL;
        static constexpr size_t MAX_ANSWERS_PER_QUESTION = 100000ULL;
        static constexpr size_t MAX_IMAGES               = 1000000ULL;
        static constexpr size_t MAX_LAYOUTS              = 10000ULL;
        static constexpr size_t MAX_IMAGE_DATA           = 512ULL * 1024ULL * 1024ULL;

        struct QBHeader
        {
            char Magic[5]         = { 'Q', 'B', 'A', 'N', 'K'};
            uint32_t Version      = CURRENT_BANK_VERSION;
            size_t TotalQuestions = 0;
            size_t TotalImages    = 0;
            size_t TotalLayouts   = 0;
        };

        static bool ExportQuestionBank(const Bank& p_Bank)
        {
            auto filepath = std::filesystem::absolute(p_Bank.Path).lexically_normal();
            if (!std::filesystem::exists(filepath.parent_path()))
                std::filesystem::create_directories(filepath.parent_path());

            std::ofstream out(filepath, std::ios::binary | std::ios::trunc);
            if (!out)
            {
                std::cerr << "Failed to export bank at " << filepath.generic_string() << "\n";
                return false;
            }

            QBHeader header       = {};
            header.TotalQuestions = p_Bank.Questions.size();
            header.TotalImages    = p_Bank.Images.size();
            header.TotalLayouts   = p_Bank.Layouts.size();
            out.write(reinterpret_cast<const char*>(&header.Magic),          sizeof(header.Magic));
            out.write(reinterpret_cast<const char*>(&header.Version),        sizeof(header.Version));
            out.write(reinterpret_cast<const char*>(&header.TotalQuestions), sizeof(header.TotalQuestions));
            out.write(reinterpret_cast<const char*>(&header.TotalImages),    sizeof(header.TotalImages));
            out.write(reinterpret_cast<const char*>(&header.TotalLayouts),   sizeof(header.TotalLayouts));

            WriteString(out, p_Bank.Categories);

            for (size_t i = 0; i < header.TotalQuestions; i++)
            {
                auto& question = p_Bank.Questions[i];
                out.write(reinterpret_cast<const char*>(&question.ID),       sizeof(question.ID));

                WriteString(out, question.Text);
                WriteString(out, question.Explanation);
                WriteString(out, question.Categories);
                out.write(reinterpret_cast<const char*>(&question.Image),    sizeof(question.Image));
                out.write(reinterpret_cast<const char*>(&question.Multiple), sizeof(question.Multiple));

                size_t size = question.Answers.size();
                out.write(reinterpret_cast<const char*>(&size),              sizeof(size));
                for (int j  = 0; j < size; j++)
                {
                    auto& answer = question.Answers[j];
                    WriteString(out, answer.Text);
                    out.write(reinterpret_cast<const char*>(&answer.Type),           sizeof(answer.Type));
                    out.write(reinterpret_cast<const char*>(&answer.InputValueType), sizeof(answer.InputValueType));
                    out.write(reinterpret_cast<const char*>(&answer.Image),          sizeof(answer.Image));
                    WriteVariant(out, answer.CorrectAnswer);
                }

                WriteString(out, question.Layout);
            }

            for (auto& [id, image] : p_Bank.Images)
            {
                out.write(reinterpret_cast<const char*>(&id),      sizeof(id));

                bool hasData     = image != nullptr;
                out.write(reinterpret_cast<const char*>(&hasData), sizeof(hasData));
                if (!hasData) continue;

                auto spec        = image->GetSpecification();

                out.write(reinterpret_cast<const char*>(&spec.Width),     sizeof(spec.Width));
                out.write(reinterpret_cast<const char*>(&spec.Height),    sizeof(spec.Height));
                out.write(reinterpret_cast<const char*>(&spec.Format),    sizeof(spec.Format));
                out.write(reinterpret_cast<const char*>(&spec.MinFilter), sizeof(spec.MinFilter));
                out.write(reinterpret_cast<const char*>(&spec.MagFilter), sizeof(spec.MagFilter));
                out.write(reinterpret_cast<const char*>(&spec.WrapU),     sizeof(spec.WrapU));
                out.write(reinterpret_cast<const char*>(&spec.WrapV),     sizeof(spec.WrapV));

                auto textureData = image->GetData();
                size_t dataSize  = textureData.size();

                out.write(reinterpret_cast<const char*>(&dataSize),          sizeof(dataSize));
                out.write(reinterpret_cast<const char*>(textureData.data()), dataSize);
            }

            for (auto& [name, layout] : p_Bank.Layouts)
            {
                QuestionLayout normalizedLayout = layout;
                normalizedLayout.Normalize();

                WriteString(out, name);
                out.write(reinterpret_cast<const char*>(&normalizedLayout.ImageSize),          sizeof(normalizedLayout.ImageSize));
                out.write(reinterpret_cast<const char*>(&normalizedLayout.TextSize),           sizeof(normalizedLayout.TextSize));
                out.write(reinterpret_cast<const char*>(&normalizedLayout.OptionsSize),        sizeof(normalizedLayout.OptionsSize));
                out.write(reinterpret_cast<const char*>(&normalizedLayout.InputSameline),      sizeof(normalizedLayout.InputSameline));
                out.write(reinterpret_cast<const char*>(&normalizedLayout.InputSize),          sizeof(normalizedLayout.InputSize));
                out.write(reinterpret_cast<const char*>(&normalizedLayout.AnswerImageMinSize), sizeof(normalizedLayout.AnswerImageMinSize));
                out.write(reinterpret_cast<const char*>(&normalizedLayout.AnswerImageMaxSize), sizeof(normalizedLayout.AnswerImageMaxSize));
            }

            return true;
        }

        static Bank  ImportQuestionBank(const std::string& p_Path)
        {
            Bank bank = {};
            bank.Path = NormalizeBankPath(p_Path);

            std::ifstream in(bank.Path, std::ios::binary);
            if (!in)
            {
                std::cerr << "Failed to import bank: " << bank.Path << "\n";
                return {};
            }

            QBHeader header = {};
            in.read(reinterpret_cast<char*>(&header.Magic), sizeof(header.Magic));
            if (std::strncmp(header.Magic, "QBANK",         sizeof(header.Magic)) != 0)
            {
                std::cerr << "Failed to import bank: " << bank.Path << ", different file format!\n";
                return {};
            }

            in.read(reinterpret_cast<char*>(&header.Version), sizeof(header.Version));
            if (header.Version > CURRENT_BANK_VERSION)
            {
                std::cerr << "Failed to import bank: " << bank.Path << ", the version is more up to date!\n";
                return {};
            }

            in.read(reinterpret_cast<char*>(&header.TotalQuestions),   sizeof(header.TotalQuestions));
            in.read(reinterpret_cast<char*>(&header.TotalImages),      sizeof(header.TotalImages));

            if (header.Version >= BANK_VERSION_MIN)
                in.read(reinterpret_cast<char*>(&header.TotalLayouts), sizeof(header.TotalLayouts));

            if (!in || header.TotalQuestions > MAX_QUESTIONS || header.TotalImages > MAX_IMAGES || header.TotalLayouts > MAX_LAYOUTS)
                return {};

            bank.Categories                = ReadString(in);

            for (size_t i = 0; i < header.TotalQuestions; i++)
            {
                auto& question             = bank.Questions.emplace_back();

                if (header.Version >= BANK_VERSION_MIN)
                    in.read(reinterpret_cast<char*>(&question.ID), sizeof(question.ID));
                else
                    question.ID            = bank.GetNextQuestionID();

                question.Text              = ReadString(in);
                question.Explanation       = ReadString(in);
                question.Categories        = ReadString(in);

                std::string correctOptionText = "";
                if (header.Version < BANK_VERSION_MIN)
                    correctOptionText = ReadString(in);
                
                in.read(reinterpret_cast<char*>(&question.Image),  sizeof(question.Image));

                if (header.Version < BANK_VERSION_MIN)
                {
                    question.Multiple = false;

                    int correctOptionIndex = -1;
                    in.read(reinterpret_cast<char*>(&correctOptionIndex), sizeof(correctOptionIndex));
                    int currentOptionIndex = 0;
                    in.read(reinterpret_cast<char*>(&currentOptionIndex), sizeof(currentOptionIndex));

                    question.Answers.reserve(currentOptionIndex);
                    for (int j = 0; j < currentOptionIndex; j++)
                    {
                        auto& answer = question.Answers.emplace_back();
                        answer.Type  = AnswerType::Mark;
                        answer.Text  = ReadString(in);

                        if (correctOptionText == answer.Text)
                            answer.CorrectAnswer = true;
                    }
                }
                else
                {
                    in.read(reinterpret_cast<char*>(&question.Multiple), sizeof(question.Multiple));

                    size_t size = 0;
                    in.read(reinterpret_cast<char*>(&size),              sizeof(size));
                    if (!in || size > MAX_ANSWERS_PER_QUESTION)
                        return {};

                    question.Answers.reserve(size);
                    for (int j = 0; j < size; j++)
                    {
                        auto& answer = question.Answers.emplace_back();
                        answer.Text  = ReadString(in);

                        in.read(reinterpret_cast<char*>(&answer.Type),               sizeof(answer.Type));
                        if (header.Version >= BANK_VERSION_MIN)
                            in.read(reinterpret_cast<char*>(&answer.InputValueType), sizeof(answer.InputValueType));

                        in.read(reinterpret_cast<char*>(&answer.Image), sizeof(answer.Image));
                        if (header.Version < BANK_VERSION_MIN)
                        {
                            bool marked = false;
                            in.read(reinterpret_cast<char*>(&marked),   sizeof(marked));

                            std::string input        = ReadString(in);
                            if (answer.Type == AnswerType::Mark)
                                answer.CorrectAnswer = std::move(marked);
                            else if (answer.Type == AnswerType::Input)
                                answer.CorrectAnswer = std::move(input);
                        }
                        else
                        {
                            ReadVariant(in, answer.CorrectAnswer);
                        }

                        if (header.Version < BANK_VERSION_MIN)
                        {
                            if (answer.Type == AnswerType::Input)
                            {
                                if (Answer::IsType<int>(answer.CorrectAnswer))
                                    answer.InputValueType = InputType::Integer;
                                else if (Answer::IsType<float>(answer.CorrectAnswer))
                                    answer.InputValueType = InputType::Decimal;
                            }
                        }
                    }
                }

                if (header.Version >= BANK_VERSION_MIN)
                    question.Layout = ReadString(in);
            }

            for (size_t i = 0; i < header.TotalImages; i++)
            {
                uint64_t id  = 0;
                in.read(reinterpret_cast<char*>(&id),      sizeof(id));

                bool hasData = false;
                in.read(reinterpret_cast<char*>(&hasData), sizeof(hasData));
                if (!hasData) continue;

                ImageSpecification spec = {};
                in.read(reinterpret_cast<char*>(&spec.Width),     sizeof(spec.Width));
                in.read(reinterpret_cast<char*>(&spec.Height),    sizeof(spec.Height));
                in.read(reinterpret_cast<char*>(&spec.Format),    sizeof(spec.Format));
                in.read(reinterpret_cast<char*>(&spec.MinFilter), sizeof(spec.MinFilter));
                in.read(reinterpret_cast<char*>(&spec.MagFilter), sizeof(spec.MagFilter));
                in.read(reinterpret_cast<char*>(&spec.WrapU),     sizeof(spec.WrapU));
                in.read(reinterpret_cast<char*>(&spec.WrapV),     sizeof(spec.WrapV));

                size_t dataSize = 0;
                in.read(reinterpret_cast<char*>(&dataSize),       sizeof(dataSize));
                if (!in || dataSize > MAX_IMAGE_DATA)
                    return {};

                std::vector<uint8_t> textureData(dataSize);
                in.read(reinterpret_cast<char*>(textureData.data()), dataSize);

                bank.Images[id] = Image::Create(spec, textureData.data(), dataSize);
            }

            if (header.Version < BANK_VERSION_MIN)
                return in ? bank : Bank{};

            for (size_t i = 0; i < header.TotalLayouts; i++)
            {
                QuestionLayout layout = {};
                layout.Name           = ReadString(in);
                in.read(reinterpret_cast<char*>(&layout.ImageSize),          sizeof(layout.ImageSize));
                in.read(reinterpret_cast<char*>(&layout.TextSize),           sizeof(layout.TextSize));
                in.read(reinterpret_cast<char*>(&layout.OptionsSize),        sizeof(layout.OptionsSize));
                in.read(reinterpret_cast<char*>(&layout.InputSameline),      sizeof(layout.InputSameline));
                in.read(reinterpret_cast<char*>(&layout.InputSize),          sizeof(layout.InputSize));
                in.read(reinterpret_cast<char*>(&layout.AnswerImageMinSize), sizeof(layout.AnswerImageMinSize));
                in.read(reinterpret_cast<char*>(&layout.AnswerImageMaxSize), sizeof(layout.AnswerImageMaxSize));

                if (!in)
                    return {};

                bank.Layouts[layout.Name] = layout;
                bank.Layouts[layout.Name].Normalize();
            }

            return in ? bank : Bank{};
        }

        struct APPHeader
        {
            char Magic[5]         = { 'Q', 'B', 'A', 'P', 'P' };
            uint32_t Version      = 3;
            size_t BanksCount     = 0;
        };

        static bool  ExportAppSession(const AppSession& p_Session)
        {
            const std::string path = "session.qbapp";
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            if (!out)
            {
                std::cerr << "Failed to export app config at " << path << "\n";
                return false;
            }

            APPHeader header;
            header.BanksCount = p_Session.Banks.size();
            out.write(reinterpret_cast<const char*>(&header),                           sizeof(header));

            out.write(reinterpret_cast<const char*>(&p_Session.Editable),               sizeof(p_Session.Editable));
            out.write(reinterpret_cast<const char*>(&p_Session.RegisteredWindowsTasks), sizeof(p_Session.RegisteredWindowsTasks));
            out.write(reinterpret_cast<const char*>(&p_Session.Maximize),               sizeof(p_Session.Maximize));
            out.write(reinterpret_cast<const char*>(&p_Session.WindowedWidth),          sizeof(p_Session.WindowedWidth));
            out.write(reinterpret_cast<const char*>(&p_Session.WindowedHeight),         sizeof(p_Session.WindowedHeight));

            WriteString(out, p_Session.Theme);
            WriteString(out, p_Session.StartBank);
            WriteString(out, p_Session.CategorySelected);

            for (size_t i = 0; i < header.BanksCount; i++)
            {
                WriteString(out, p_Session.Banks[i]);
            }

            out.write(reinterpret_cast<const char*>(&p_Session.RecentImagesIndex), sizeof(p_Session.RecentImagesIndex));
            for (size_t i = 0; i < AppSession::MAX_RECENT_IMAGES; i++)
            {
                auto& image = p_Session.RecentImages[i];

                bool hasData = !image.Empty();
                out.write(reinterpret_cast<const char*>(&hasData),                 sizeof(hasData));
                if (!hasData) continue;

                out.write(reinterpret_cast<const char*>(&image.Width),             sizeof(image.Width));
                out.write(reinterpret_cast<const char*>(&image.Height),            sizeof(image.Height));

                size_t dataSize = image.Data.size();
                out.write(reinterpret_cast<const char*>(&dataSize),                sizeof(dataSize));
                out.write(reinterpret_cast<const char*>(image.Data.data()),        dataSize);
            }

            return true;
        }

        static AppSession ImportAppSession()
        {
            const std::string path   = "session.qbapp";
            AppSession session = {};

            if (!std::filesystem::exists(path))
                return session;

            std::ifstream in(path, std::ios::binary);
            if (!in)
            {
                std::cerr << "Failed to import app session: " << path << "\n";
                return session;
            }

            APPHeader header;
            in.read(reinterpret_cast<char*>(&header), sizeof(header));
            if (header.Version > 3)
            {
                std::cerr << "Failed to import app session: " << path << ", the session is more up-to-date!\n";
                return {};
            }

            session.RegisteredWindowsTasks = false;
            if (header.Version >= 3)
            {
                in.read(reinterpret_cast<char*>(&session.Editable),               sizeof(session.Editable));
                in.read(reinterpret_cast<char*>(&session.RegisteredWindowsTasks), sizeof(session.RegisteredWindowsTasks));
            }

            in.read(reinterpret_cast<char*>(&session.Maximize),                   sizeof(session.Maximize));
            in.read(reinterpret_cast<char*>(&session.WindowedWidth),              sizeof(session.WindowedWidth));
            in.read(reinterpret_cast<char*>(&session.WindowedHeight),             sizeof(session.WindowedHeight));

            session.Theme            = "Default";
            if (header.Version >= 3)
                session.Theme        = ReadString(in);

            session.StartBank        = ReadString(in);
            if (session.StartBank != "Default")
                session.StartBank    = NormalizeBankPath(session.StartBank);

            session.CategorySelected = ReadString(in);

            session.Banks.resize(header.BanksCount);
            for (size_t i = 0; i < header.BanksCount; i++)
            {
                auto& bank = session.Banks[i];
                bank       = ReadString(in);
                if (bank != "Default")
                    bank   = NormalizeBankPath(bank);
            }

            session.RecentImagesIndex = 0;
            session.RecentImages.fill({});

            if (header.Version >= 2)
            {
                in.read(reinterpret_cast<char*>(&session.RecentImagesIndex), sizeof(session.RecentImagesIndex));
                for (size_t i = 0; i < AppSession::MAX_RECENT_IMAGES; i++)
                {
                    bool hasData = false;
                    in.read(reinterpret_cast<char*>(&hasData),               sizeof(hasData));
                    if (!hasData) continue;

                    ImageData image;

                    in.read(reinterpret_cast<char*>(&image.Width),           sizeof(image.Width));
                    in.read(reinterpret_cast<char*>(&image.Height),          sizeof(image.Height));

                    size_t dataSize = 0;
                    in.read(reinterpret_cast<char*>(&dataSize),              sizeof(dataSize));

                    image.Data.resize(dataSize);
                    in.read(reinterpret_cast<char*>(image.Data.data()),      dataSize);

                    session.RecentImages[i] = image;
                }
            }

            return session;
        }

        static bool BeginWindowDragDropTarget()
        {
            ImGuiWindow* window     = ImGui::GetCurrentWindow();
            if (window->SkipItems)
                return false;

            ImGuiViewport* viewport = window->Viewport;
            if (viewport == nullptr)
                return false;

            const ImVec2 padding    = { 3.5f, 3.5f };
            const ImVec2 pos        = window->Pos - padding;
            const ImVec2 size       = window->Size + padding * 2.0f;

            const ImRect bb(pos, pos + size);
            return ImGui::BeginDragDropTargetViewport(viewport, &bb);
        }

        static void EndWindowDragDropTarget()
        {
            ImGui::EndDragDropTarget();
        }

    } // namespace

    Application::Application(const ApplicationSpec& p_Spec)
    {
        s_Instance = this;
        m_Spec     = p_Spec;

        m_Paths.ExecutableDirectory = OS::GetExecutablePath().parent_path();

    #if defined(QB_SET_WORKING_DIRECTORY)
        if (!m_Paths.ExecutableDirectory.empty() && std::filesystem::exists(m_Paths.ExecutableDirectory))
        {
            std::filesystem::current_path(m_Paths.ExecutableDirectory);
        }
        m_Paths.WorkingDirectory = m_Paths.ExecutableDirectory;
    #else
        m_Paths.WorkingDirectory = std::filesystem::current_path();
    #endif

        m_Paths.BanksDirectory = std::filesystem::absolute(m_Paths.WorkingDirectory / "Banks");
        m_Session              = ImportAppSession();

        if (!m_Session.RegisteredWindowsTasks)
            OS::RegisterTasks();

        Init();

        if (!OS::LoadArguments() && (!m_Session.StartBank.empty() && m_Session.StartBank != "Default"))
        {
            ImportBank(m_Session.StartBank);
            ChangeBank(m_Session.StartBank);
        }
    }

    Application::~Application()
    {
        m_Session.StartBank        = m_Bank ? m_Bank->Path : "";
        m_Session.CategorySelected = m_CategorySelected;
        ExportAppSession(m_Session);

        m_ExternalDragDrop.Shutdown();

        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();

        ImGui::DestroyContext();

        glfwDestroyWindow(m_Window);
        glfwTerminate();
    }

    void Application::Run()
    {
        m_IsRunning = true;

        while (!glfwWindowShouldClose(m_Window) && m_IsRunning)
        {
            glfwPollEvents();

            {
                std::scoped_lock<std::mutex> lock(m_EventQueueMutex);

                // Process custom event queue
                while (m_EventQueue.size() > 0)
                {
                    auto& func = m_EventQueue.front();
                    func();
                    m_EventQueue.pop();
                }
            }

            for (auto& [name, panel] : m_Panels)
            {
                if (panel->IsActive())
                    panel->OnUpdate();
            }

            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            if (m_ExternalDragDrop.BeginSource())
            {
                m_ExternalDragDrop.EndSource();
            }

            // -------------------------
            // UI
            // -------------------------

            BeginDockspace(ImGuiDockNodeFlags_NoTabBar | ImGuiDockNodeFlags_NoResizeX | ImGuiDockNodeFlags_NoResizeY);

            SetupDockspace();

            SideMenuWindow();

            for (auto& [name, panel] : m_Panels)
            {
                if (panel->IsActive())
                    panel->OnImGui();
            }

            MainWindow();

            BankExportWindow();

            if (BeginWindowDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(ExternalDragDrop::PayloadType))
                {
                    const auto& files = Application::Get().GetExternalDragDrop().GetPaths();

                    std::string startPath = "";
                    for (const auto& file : files)
                    {
                        if (file.extension() != ".qbank")
                            continue;

                        auto path = file.lexically_normal().string();
                        ImportBank(path);

                        if (startPath.empty())
                            startPath = path;
                    }

                    if (!startPath.empty())
                        ChangeBank(startPath);
                }

                EndWindowDragDropTarget();
            }

            EndDockspace();

            // -------------------------
            // Render
            // -------------------------

            glViewport(0, 0, m_Session.Width, m_Session.Height);

            glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);

            ImGuiIO& io    = ImGui::GetIO();
            io.DisplaySize = ImVec2((float)m_Session.Width, (float)m_Session.Height);

            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

            if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
            {
                GLFWwindow* backup_current_context = glfwGetCurrentContext();

                ImGui::UpdatePlatformWindows();
                ImGui::RenderPlatformWindowsDefault();

                glfwMakeContextCurrent(backup_current_context);
            }

            m_ExternalDragDrop.EndFrame();
            glfwSwapBuffers(m_Window);
        }
    }

    void Application::Init()
    {
        if (!glfwInit())
        {
            std::cerr << "Failed to initialize GLFW\n";
            std::exit(-1);
        }

        if (m_Spec.CustomTitlebar)
            glfwWindowHint(GLFW_TITLEBAR, false);

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_MAXIMIZED, m_Session.Maximize);

        int width  = 800, height = 600;
        if (!m_Session.Maximize)
        {
            width  = m_Session.WindowedWidth;
            height = m_Session.WindowedHeight;
        }
        
        m_Window   = glfwCreateWindow(width, height, m_AppName.c_str(), nullptr, nullptr);
        if (!m_Window)
        {
            std::cerr << "Failed to create GLFW window\n";
            glfwTerminate();
            std::exit(-1);
        }

        OS::SetWindowIcon(m_Window);

        glfwMakeContextCurrent(m_Window);
        glfwSwapInterval(1);

        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
        {
            std::cerr << "Failed to initialize GLAD\n";

            glfwDestroyWindow(m_Window);
            glfwTerminate();
            std::exit(-1);
        }

        glfwSetWindowUserPointer(m_Window, this);

        glfwSetWindowSizeCallback(m_Window, [](GLFWwindow* p_Window, int p_Width, int p_Height)
        {
            Application& data             = *(Application*)glfwGetWindowUserPointer(p_Window);
            data.m_Session.Width          = p_Width;
            data.m_Session.Height         = p_Height;

            if (glfwGetWindowAttrib(p_Window, GLFW_MAXIMIZED) == GLFW_FALSE)
            {
                data.m_Session.WindowedWidth  = p_Width;
                data.m_Session.WindowedHeight = p_Height;
            }
        });

        glfwSetWindowMaximizeCallback(m_Window, [](GLFWwindow* p_Window, int p_Maximize)
        {
            Application& data = *(Application*)glfwGetWindowUserPointer(p_Window);
            data.m_Session.Maximize = p_Maximize == GLFW_TRUE;
        });

        if (m_Spec.CustomTitlebar)
        {
            glfwSetTitlebarHitTestCallback(m_Window, [](GLFWwindow* p_Window, int p_X, int p_Y, int* p_Hit)
            {
                Application& data = *(Application*)glfwGetWindowUserPointer(p_Window);
                *p_Hit            = data.m_TitlebarHovered;
            });
        }

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();

        ImGuiIO& io     = ImGui::GetIO(); (void)io;
        io.IniFilename  = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;       // Enable Keyboard Controls
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;           // Enable Docking
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;         // Enable Multi-Viewport / Platform Windows
        io.ConfigFlags |= ImGuiConfigFlags_DpiEnableScaleViewports;
        io.ConfigFlags |= ImGuiConfigFlags_DpiEnableScaleFonts;

        UI::ThemeManager::SubmitTheme("Default",    UI::Theme::GetDarkTheme()      );
        UI::ThemeManager::SubmitTheme("Lotus",      UI::Theme::GetLotusTheme()     );
        UI::ThemeManager::SubmitTheme("Violeta",    UI::Theme::GetVioletTheme()    );
        UI::ThemeManager::SubmitTheme("Escuro",     UI::Theme::GetDarkTheme()      );
        UI::ThemeManager::SubmitTheme("Claro",      UI::Theme::GetLightTheme()     );
        UI::ThemeManager::SubmitTheme("Oceano",     UI::Theme::GetOceanTheme()     );
        UI::ThemeManager::SubmitTheme("Floresta",   UI::Theme::GetForestTheme()    );
        UI::ThemeManager::SubmitTheme("Terracota",  UI::Theme::GetTerracottaTheme());
        UI::ThemeManager::SubmitTheme("Meia-noite", UI::Theme::GetMidnightTheme()  );
        UI::ThemeManager::SubmitTheme("Sakura",     UI::Theme::GetSakuraTheme()    );

        UI::ThemeManager::BindTheme(m_Session.Theme);

        ImFontConfig fontConfig = {};
        fontConfig.MergeMode        = false;
        fontConfig.PixelSnapH       = true;
        fontConfig.OversampleH      = fontConfig.OversampleV = 1;
        fontConfig.GlyphMinAdvanceX = 4.0f;
        fontConfig.SizePixels       = 12.0f;

        static const ImWchar ranges[] = {
            0x0020, 0x00FF, // Basic Latin + Latin Supplement
            0x0100, 0x017F, // Latin Extended-A
            0x0180, 0x024F, // Latin Extended-B
            0x0300, 0x036F, // Combining Diacritical Marks
            0x0400, 0x04FF, // Cyrillic
            0x0100, 0x017F, // Specific characters (ex: ç, ã, é, ñ)
            0
        };

        io.FontGlobalScale = 1.0f;
        float fontSize     = 16.0f;
        auto regular       = io.Fonts->AddFontFromMemoryCompressedTTF(RobotoRegular_compressed_data, RobotoRegular_compressed_size, fontSize,        &fontConfig, ranges);

        ImFont* mdFont = nullptr;
        {
            static const ImWchar iconsRanges[] = { ICON_MIN_MDI, ICON_MAX_MDI, 0 };
            ImFontConfig iconsConfig;
            // merge in icons from Font Awesome
            iconsConfig.MergeMode              = true;
            iconsConfig.PixelSnapH             = true;
            iconsConfig.GlyphOffset.y          = 1.0f;
            iconsConfig.OversampleH            = iconsConfig.OversampleV = 1;
            iconsConfig.GlyphMinAdvanceX       = 4.0f;
            iconsConfig.SizePixels             = 12.0f;

            mdFont = io.Fonts->AddFontFromMemoryCompressedTTF(g_MaterialDesign, g_MaterialDesignSize, fontSize, &iconsConfig, iconsRanges);
        }

        auto medium        = io.Fonts->AddFontFromMemoryCompressedTTF(RobotoMedium_compressed_data,  RobotoMedium_compressed_size,  fontSize * 0.8f, &fontConfig, ranges);
        auto bold          = io.Fonts->AddFontFromMemoryCompressedTTF(RobotoBold_compressed_data,    RobotoBold_compressed_size,    fontSize + 2.0f, &fontConfig, ranges);


        io.Fonts->TexGlyphPadding          = 1;
        for (int n = 0; n < io.Fonts->Sources.Size; n++)
        {
            ImFontConfig& font_config      = io.Fonts->Sources[n];
            font_config.RasterizerMultiply = 1.0f;
        }

        FontManager::AppendFont("Regular", regular);
        FontManager::AppendFont("Icons", mdFont);
        FontManager::AppendFont("Medium",  medium);
        FontManager::AppendFont("Bold",    bold);
        FontManager::SetDefaultFont("Regular");

        ImGui_ImplGlfw_InitForOpenGL(m_Window, true);
        ImGui_ImplOpenGL3_Init("#version 450");

        if (std::filesystem::exists(m_Paths.BanksDirectory))
        {
            for (const auto& entry : std::filesystem::recursive_directory_iterator(m_Paths.BanksDirectory))
            {
                if (!entry.is_regular_file())
                    continue;

                auto path = entry.path();
                if (path.extension() != ".qbank")
                    continue;

                auto filepath = m_Paths.BanksDirectory / std::filesystem::relative(path, m_Paths.BanksDirectory);
                m_BankNames.push_back(filepath.lexically_normal().generic_string());
            }
        }

        m_Banks.try_emplace("Default");
        m_Banks["Default"].Path   = "Default";
        m_Bank                    = &m_Banks["Default"];

        m_ExternalDragDrop.Initialize(m_Window);

        //uint32_t textureData = 0xffffffff;
        uint32_t textureData = UI::ThemeManager::GetCurrentTheme().Grip;
        m_WhiteImage         = Image::Create({}, (uint8_t*)&textureData, sizeof(uint32_t));

        if (m_Spec.CustomTitlebar)
        {
            // because of the removal of the title bar, the size needs to be updated to the actual window size
            glfwGetWindowSize(m_Window, &m_Session.Width, &m_Session.Height);
            if (!m_Session.Maximize && (m_Session.Width != m_Session.WindowedWidth || m_Session.Height != m_Session.WindowedHeight))
            {
                glfwGetWindowSize(m_Window, &m_Session.WindowedWidth, &m_Session.WindowedHeight);
            }

            ImageData result     = {};
            if (LoadImageFromMemory(g_LogoIcon, g_LogoIconSize, result))
                m_Icons.Logo     = Image::Create(result.Data, result.Width, result.Height);
            else
                m_Icons.Logo     = m_WhiteImage;

            result               = {};
            if (LoadImageFromMemory(g_TitlebarCloseIcon, g_TitlebarCloseIconSize, result))
                m_Icons.Close    = Image::Create(result.Data, result.Width, result.Height);
            else
                m_Icons.Close    = m_WhiteImage;

            result               = {};
            if (LoadImageFromMemory(g_TitlebarMinimizeIcon, g_TitlebarMinimizeIconSize, result))
                m_Icons.Minimize = Image::Create(result.Data, result.Width, result.Height);
            else
                m_Icons.Minimize = m_WhiteImage;

            result               = {};
            if (LoadImageFromMemory(g_TitlebarMaximizeIcon, g_TitlebarMaximizeIconSize, result))
                m_Icons.Maximize = Image::Create(result.Data, result.Width, result.Height);
            else
                m_Icons.Maximize = m_WhiteImage;

            result               = {};
            if (LoadImageFromMemory(g_TitlebarRestoreIcon, g_TitlebarRestoreIconSize, result))
                m_Icons.Restore  = Image::Create(result.Data, result.Width, result.Height);
            else
                m_Icons.Restore  = m_WhiteImage;
        }

        #define CREATE_PANEL(panel) m_Panels[#panel] = std::make_shared<panel>();

        m_Panels.clear();
        CREATE_PANEL(ImagesPanel);
        CREATE_PANEL(QuestionPanel);
        CREATE_PANEL(LayoutPanel);
        CREATE_PANEL(BanksPanel);
        CREATE_PANEL(StatsPanel);

        #undef CREATE_PANEL
    }

    void Application::BankExportWindow()
    {
        if (!m_Bank) return;
        if (!m_BankExportWindow && !m_BankCreateWindow) return;

        static char buffer[256] = {};

        ImGui::SetNextWindowSizeConstraints({ 300, 70 }, { FLT_MAX, FLT_MAX });

        const bool creating    = m_BankCreateWindow;
        const char* windowName = creating ? "##BankCreate" : "##BankExport";

        bool* windowOpen       = creating ? &m_BankCreateWindow : &m_BankExportWindow;

        ImGui::Begin(windowName, windowOpen, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoDecoration);

        ImGui::Text("Name:");
        ImGui::InputText("##Name", buffer, sizeof(buffer), ImGuiInputTextFlags_AutoSelectAll);

        if (ImGui::Button("Cancelar"))
        {
            m_BankExportWindow = false;
            m_BankCreateWindow = false;
            buffer[0]          = '\0';
        }
        ImGui::SameLine();

        if (m_BankCreateWindow)
        {
            bool alreadyExist = false;
            if (buffer[0]    != '\0')
            {
                std::string name(buffer);
                auto absPath                 = NormalizeBankPath(m_Paths.BanksDirectory / (name + ".qbank"));
                alreadyExist = m_Banks.find(absPath) != m_Banks.end();
            }

            ImGui::BeginDisabled(buffer[0] == '\0' || alreadyExist);
            if (ImGui::Button("Criar"))
            {
                std::string name(buffer);
                auto path                    = NormalizeBankPath(m_Paths.BanksDirectory / (name + ".qbank"));
                m_Banks[path]                = {};
                m_Banks[path].Path           = path;

                auto it = std::find_if(m_Session.Banks.begin(), m_Session.Banks.end(), [&](const auto& p_Path)
                {
                    return p_Path == path;
                });

                if (it == m_Session.Banks.end())
                    m_Session.Banks.push_back(path);

                ExportQuestionBank(m_Banks[path]);
                ChangeBank(path);

                m_Session.Editable = true;
                m_BankCreateWindow = false;
                buffer[0]          = '\0';
            }
            ImGui::EndDisabled();
        }
        else
        {
            ImGui::BeginDisabled(!m_Bank || buffer[0] == '\0');
            if (ImGui::Button("Salvar"))
            {
                std::string name(buffer);
                auto path                    = NormalizeBankPath(m_Paths.BanksDirectory / (name + ".qbank"));
                m_Bank->Path                 = path;
                ExportQuestionBank(*m_Bank);

                auto it = std::find_if(m_Session.Banks.begin(), m_Session.Banks.end(), [&](const auto& p_Path)
                {
                    return p_Path == path;
                });

                if (it == m_Session.Banks.end())
                    m_Session.Banks.push_back(path);

                m_Session.StartBank     = path;

                m_BankExportWindow      = false;
                buffer[0]               = '\0';
            }
            ImGui::EndDisabled();
        }

        ImGui::End();
    }

    void Application::MainWindow()
    {
        ImGui::Begin("QBank");

        if (m_Bank)
        {
            float categoriesHeight = std::max(UI::CalculateCategoryButtonsHeight(m_Bank->Categories, ImGui::GetContentRegionAvail().x), UI::PADDING * 2.0f) + 5.0f;
            ImGui::BeginChild("Categories", ImVec2(0, categoriesHeight));
            UI::DrawCategoryButtons(m_Bank->Categories, ImGui::GetContentRegionAvail().x, m_CategorySelected, m_FilteredQuestions, true, m_Session.Editable);
            ImGui::EndChild();

            if (m_FilteredQuestions.empty() && !m_CategorySelected.empty())
            {
                ImGui::Text("Não foi encontrado nenhum resultado para: '%s'", m_CategorySelected.c_str());
            }
            else
            {
                size_t size = m_FilteredQuestions.empty() ? m_Bank->Questions.size() : m_FilteredQuestions.size();

                uint32_t questionToDelete = UINT32_MAX;

                for (size_t i = 0; i < size; ++i)
                {
                    int index      = m_FilteredQuestions.empty() ? (int)i : m_FilteredQuestions[i];
                    if (index < 0 || index >= static_cast<int>(m_Bank->Questions.size()))
                        continue;
                    auto& question = m_Bank->Questions[index];
                    DrawQuestionDetails(question, questionToDelete);
                }

                if (questionToDelete != UINT32_MAX)
                {
                    auto it = std::find_if(m_Bank->Questions.begin(), m_Bank->Questions.end(), [&](const Question& p_Question)
                    {
                        return p_Question.ID == questionToDelete;
                    });
                    if (it != m_Bank->Questions.end())
                        m_Bank->Questions.erase(it);
                }
            }
        }
        
        ImGui::End();
    }

    void Application::SideMenuWindow()
    {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0.0f, 0.0f });
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, { 0.0f, 0.0f });
        ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, { 0.0f, 0.0f });
        ImGui::Begin("SideMenu");

        const char* text         = "Bancos";
        const float buttonWidth  = UI::SIDEBAR_WIDTH;
        const float buttonHeight = ImGui::CalcTextSize(text).x + 20.0f;

        auto banksPanel = m_Panels["BanksPanel"]->IsActive();
        if (UI::VerticalButton(text, ImVec2(buttonWidth, buttonHeight), banksPanel))
        {
            m_Panels["BanksPanel"]->SetActive(!banksPanel);
        }

        ImGui::End();
        ImGui::PopStyleVar(3);
    }

    void Application::UIDrawTitlebar()
    {
        const auto& theme            = UI::ThemeManager::GetCurrentTheme();

        const bool isMaximized       = m_Session.Maximize;
        float titlebarVerticalOffset = 3.0f;
        const ImVec2 windowPadding   = ImGui::GetCurrentWindow()->WindowPadding;

        ImGui::SetCursorPos(ImVec2(windowPadding.x, windowPadding.y + titlebarVerticalOffset));
        const ImVec2 regionAvail     = ImGui::GetContentRegionAvail();
        const ImVec2 titlebarMin     = ImGui::GetCursorScreenPos();
        const ImVec2 titlebarMax     = { titlebarMin.x + regionAvail.x, titlebarMin.y + UI::TITLEBAR_HEIGHT };

        auto* fgDrawList             = ImGui::GetForegroundDrawList();

        // Logo
        {
            const int logoWidth        = 48;
            const int logoHeight       = 48;
            const ImVec2 logoOffset    = { 16.0f + windowPadding.x,  windowPadding.y + titlebarVerticalOffset };
            const ImVec2 logoRectStart = { ImGui::GetItemRectMin().x + logoOffset.x, ImGui::GetItemRectMin().y + logoOffset.y };
            const ImVec2 logoRectMax   = { logoRectStart.x + logoWidth, logoRectStart.y + logoHeight };
            fgDrawList->AddImage(m_Icons.Logo->GetID(), logoRectStart, logoRectMax);
        }

        ImGui::BeginHorizontal("Titlebar", { ImGui::GetWindowWidth() - windowPadding.y * 2.0f, ImGui::GetFrameHeightWithSpacing() });

        static float moveOffsetX;
        static float moveOffsetY;
        const float buttonsAreaWidth = 174;

        ImGui::SetCursorPos(ImVec2(windowPadding.x, windowPadding.y + titlebarVerticalOffset)); // Reset cursor pos

        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("##titleBarDragZone", ImVec2(regionAvail.x - buttonsAreaWidth, UI::TITLEBAR_HEIGHT));

        m_TitlebarHovered         = ImGui::IsItemHovered();
        if (isMaximized)
        {
            float windowMousePosY = ImGui::GetMousePos().y - ImGui::GetCursorScreenPos().y;
            if (windowMousePosY >= 0.0f && windowMousePosY <= 5.0f)
                m_TitlebarHovered = true; // Account for the top-most pixels which don't register
        }

        // Draw Menubar
        {
            ImGui::SuspendLayout();
            {
                const float logoHorizontalOffset = 16.0f * 2.0f + 48.0f + windowPadding.x;
                ImGui::SetCursorPos(ImVec2(logoHorizontalOffset, 6.0f + titlebarVerticalOffset));
                UIDrawMenubar();

                if (ImGui::IsItemHovered())
                    m_TitlebarHovered = false;
            }

            ImGui::ResumeLayout();
        }

        {
            // Centered Window title
            ImGui::PushStyleColor(ImGuiCol_Text, theme.MenuBarText);
            ImVec2 currentCursorPos = ImGui::GetCursorPos();
            ImVec2 textSize = ImGui::CalcTextSize(m_AppName.c_str());
            ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() * 0.5f - textSize.x * 0.5f, 2.0f + windowPadding.y + 6.0f));
            ImGui::Text("%s", m_AppName.c_str()); // Draw title
            ImGui::SetCursorPos(currentCursorPos);
            ImGui::PopStyleColor();
        }
       
        // Window buttons
        {
            ImGui::SuspendLayout();
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, { 0.0f, 0.0f });

            ImGui::SetCursorPos({ regionAvail.x - buttonsAreaWidth + (isMaximized ? windowPadding.x : -windowPadding.x), titlebarVerticalOffset });

            const float buttonWidth  = UI::TITLEBAR_HEIGHT;
            const float buttonHeight = UI::TITLEBAR_HEIGHT - 3.0f;
            ImGui::PushStyleColor(ImGuiCol_Button,        theme.TitlebarItemBg);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme.TitlebarItemHoveredBg);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  theme.TitlebarItemActiveBg);

            // Minimize Button
            {
                const float iconWidth  = (float)m_Icons.Minimize->GetWidth();
                const float iconHeight = (float)m_Icons.Minimize->GetHeight();
                if (UI::ImageButtonN(m_Icons.Minimize, { buttonWidth, buttonHeight}, { iconWidth, iconHeight }))
                {
                    QueueEvent([window = m_Window]() { glfwIconifyWindow(window); });
                }
            }

            // Maximize Button
            ImGui::SameLine();
            {
                const float iconWidth  = (float)m_Icons.Maximize->GetWidth();
                const float iconHeight = (float)m_Icons.Maximize->GetHeight();
                if (UI::ImageButtonN(isMaximized ? m_Icons.Restore : m_Icons.Maximize, { buttonWidth, buttonHeight }, { iconWidth, iconHeight }))
                {
                    Application::Get().QueueEvent([isMaximized, window = m_Window]()
                    {
                        if (isMaximized)
                            glfwRestoreWindow(window);
                        else
                            glfwMaximizeWindow(window);
                    });
                }
            }

            // Close Button
            ImGui::SameLine();
            {
                const float iconWidth  = (float)m_Icons.Close->GetWidth();
                const float iconHeight = (float)m_Icons.Close->GetHeight();
                if (UI::ImageButtonN(m_Icons.Close, { buttonWidth, buttonHeight }, { iconWidth, iconHeight }))
                {
                    Application::Get().Close();
                }
            }

            ImGui::PopStyleColor(3);
            ImGui::PopStyleVar();
            ImGui::ResumeLayout();
        }

        ImGui::EndHorizontal();
    }

    void Application::UIDrawMenubar()
    {
        const auto& theme = UI::ThemeManager::GetCurrentTheme();

        auto menubarFunc = [&]()
        {
            if (UI::BeginMenu("Arquivo"))
            {
                if (UI::MenuItem("Novo", ICON_MDI_FILE_PLUS))
                {
                    m_BankExportWindow = false;
                    m_BankCreateWindow = true;
                }

                if (UI::BeginMenu("Abrir", ICON_MDI_FILE_IMPORT))
                {
                    if (UI::MenuItem("Procurar...", ICON_MDI_FILE_SEARCH))
                    {
                        std::filesystem::path path = "";
                        if (FileDialog::Open({ { L"Banks", L"*.qbank" } }, m_Paths.BanksDirectory, path) == FileDialogResult::SUCCESS)
                        {
                            auto filePath = path.lexically_normal().generic_string();
                            ImportBank(filePath);
                            ChangeBank(filePath);
                        }
                    }

                    if (!m_BankNames.empty())
                        ImGui::Separator();

                    for (const auto& path : m_BankNames)
                    {
                        auto stem = std::filesystem::path(path).stem().string();
                        if (UI::MenuItem(stem.c_str(), ICON_MDI_FILE))
                        {
                            auto filePath = std::filesystem::absolute(path).lexically_normal().generic_string();
                            ImportBank(filePath);
                            ChangeBank(filePath);
                        }
                    }

                    ImGui::EndMenu();
                }

                ImGui::Separator();

                if (UI::MenuItem("Salvar", ICON_MDI_CONTENT_SAVE, nullptr, 4.0f, false, m_Bank != nullptr && !m_Bank->Path.empty()))
                {
                    ExportQuestionBank(*m_Bank);
                }

                if (UI::MenuItem("Salvar Como", ICON_MDI_CONTENT_SAVE_EDIT))
                {
                    m_BankCreateWindow = false;
                    m_BankExportWindow = true;
                }

                ImGui::Separator();

                if (UI::MenuItem("Sair", ICON_MDI_EXIT_RUN))
                {
                    Close();
                }

                ImGui::EndMenu();
            }

            if (UI::BeginMenu("Ferramentas"))
            {
                if (UI::MenuItem("Adicionar Questão", ICON_MDI_OPEN_IN_NEW, nullptr, 4.0f, m_Panels["QuestionPanel"]->IsActive(), m_Session.Editable))
                {
                    m_Panels["QuestionPanel"]->SetActive(true);
                }

                if (UI::MenuItem("Novo Layout", ICON_MDI_OPEN_IN_NEW, nullptr, 4.0f, m_Panels["LayoutPanel"]->IsActive(), m_Session.Editable))
                {
                    As<LayoutPanel>(m_Panels["LayoutPanel"])->Open("", true);
                }

                ImGui::Separator();

                if (UI::MenuItem("Imagens", ICON_MDI_OPEN_IN_NEW))
                {
                    m_Panels["ImagesPanel"]->SetActive(true);
                }

                if (UI::BeginMenu("Temas"))
                {
                    for (const auto& [name, theme] : UI::ThemeManager::GetThemes())
                    {
                        if (name == "Default")
                            continue;

                        constexpr float PreviewSize     = 18.0f;
                        constexpr float PreviewPadding  = 5.0f;
                        constexpr float PreviewRounding = 4.0f;
                        const ImVec2 cursorPos          = ImGui::GetCursorScreenPos();
                        const float itemHeight          = ImGui::GetFrameHeight();

                        const ImVec2 previewMin(cursorPos.x + PreviewPadding, cursorPos.y - 3.6f + (itemHeight - PreviewSize) * 0.5f);
                        const ImVec2 previewMax(previewMin.x + PreviewSize, previewMin.y + PreviewSize);

                        ImDrawList* drawList     = ImGui::GetWindowDrawList();
                        const float stripeHeight = PreviewSize / 3.0f;

                        // Titlebar
                        drawList->AddRectFilled(previewMin, ImVec2(previewMax.x, previewMin.y + stripeHeight), theme.TitlebarBg, PreviewRounding, ImDrawFlags_RoundCornersTop);

                        // Window background
                        drawList->AddRectFilled(ImVec2(previewMin.x, previewMin.y + stripeHeight), ImVec2(previewMax.x, previewMin.y + stripeHeight * 2.0f), theme.WindowBg);

                        // Interactive items
                        drawList->AddRectFilled(ImVec2(previewMin.x, previewMin.y + stripeHeight * 2.0f), previewMax, theme.ItemBg, PreviewRounding, ImDrawFlags_RoundCornersBottom);

                        // Border
                        drawList->AddRect(previewMin, previewMax, IM_COL32(128, 128, 128, 180), PreviewRounding);

                        // Reserve space for the preview before the menu item.
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + PreviewSize + PreviewPadding * 2.0f);
                        if (UI::MenuItem(name.c_str(), nullptr, nullptr, 4.0f, name == UI::ThemeManager::GetCurrentThemeName()))
                        {
                            QueueEvent([&, name]()
                            {
                                if (UI::ThemeManager::BindTheme(name))
                                {
                                    m_Session.Theme      = name;
                                    uint32_t textureData = UI::ThemeManager::GetCurrentTheme().Grip;
                                    m_WhiteImage         = Image::Create({}, (uint8_t*)&textureData, sizeof(uint32_t));
                                }
                            });
                        }
                    }

                    ImGui::EndMenu();
                }

                ImGui::Separator();

                if (UI::MenuItem("Modo de Edição", ICON_MDI_SQUARE_EDIT_OUTLINE, nullptr, 4.0f, m_Session.Editable))
                {
                    m_Session.Editable = !m_Session.Editable;
                }

                ImGui::EndMenu();
            }

            if (UI::MenuItem("Finalizar Tentativa", nullptr, nullptr, 4.0f, false, m_Bank != nullptr) && m_Bank)
            {
                m_Bank->CurStatus = {};
                m_Bank->CurStatus.TotalAnswers = (int)m_Bank->Questions.size();
                for (int i = 0; i < m_Bank->CurStatus.TotalAnswers; i++)
                {
                    auto& question = m_Bank->Questions[i];
                    bool isCorrect = true;

                    for (auto& answer : question.Answers)
                    {
                        EnsureAnswerValue(answer);
                        if (answer.Type == AnswerType::Mark)
                        {
                            const bool selected = Answer::GetValue<bool>(answer.Value);
                            const bool expected = Answer::IsType<bool>(answer.CorrectAnswer) && Answer::GetValue<bool>(answer.CorrectAnswer);
                            isCorrect = isCorrect && (selected == expected);
                        }
                        else
                            isCorrect = isCorrect && IsAnswerCorrect(answer);
                    }

                    if (isCorrect)
                        m_Bank->CurStatus.CorrectAnswers++;
                    else
                        m_Bank->CurStatus.IncorrectQuestions.push_back(i);
                }
                m_Panels["StatsPanel"]->SetActive(true);
            }
        };

        if (m_Spec.CustomTitlebar)
        {
            const ImVec2 cursor = ImGui::GetCursorPos();
            const ImRect menuBarRect(cursor, cursor + ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetFrameHeightWithSpacing()));
            if (UI::BeginMenubar(menuBarRect))
            {
                menubarFunc();

                UI::EndMenubar();
            }
        }
        else if (ImGui::BeginMenuBar())
        {
            menubarFunc();
            ImGui::EndMenuBar();
        }
    }

    void Application::ShowImage(uint64_t p_Image, float p_Width, float p_Heigt, float p_Rounding)
    {
        ImGui::BeginGroup();
        ImGui::PushID((int)p_Image);

        ImVec2 viewport       = { p_Width, p_Heigt };
        std::shared_ptr<Image> image = nullptr;

        if (p_Image == 0 || p_Image == UINT64_MAX)
            image = m_WhiteImage;
        else
        {
            auto imageIt = m_Bank->Images.find(p_Image);
            if (imageIt != m_Bank->Images.end() && imageIt->second)
                image = imageIt->second;
            else
                image = m_WhiteImage;
        }

        if (!image)
        {
            ImGui::Dummy(viewport);
            ImGui::PopID();
            ImGui::EndGroup();
            return;
        }

        ImVec2 cursor         = ImGui::GetCursorScreenPos();
        ImDrawList* drawList  = ImGui::GetWindowDrawList();

        ImU32 backgroundColor = ImGui::GetColorU32(ImGuiCol_FrameBg);

        drawList->AddRectFilled(
            cursor,
            cursor + viewport,
            backgroundColor,
            p_Rounding);

        float imageWidth     = static_cast<float>(image->GetWidth());
        float imageHeight    = static_cast<float>(image->GetHeight());

        float targetAspect   = imageWidth / imageHeight;
        float viewportAspect = viewport.x / viewport.y;

        ImVec2 imageSize;
        if (viewportAspect > targetAspect)
        {
            imageSize.y      = viewport.y;
            imageSize.x      = imageSize.y * targetAspect;
        }
        else
        {
            imageSize.x      = viewport.x;
            imageSize.y      = imageSize.x / targetAspect;
        }

        ImVec2 imagePos;
        imagePos.x           = cursor.x + (viewport.x - imageSize.x) * 0.5f;
        imagePos.y           = cursor.y + (viewport.y - imageSize.y) * 0.5f;

        drawList->AddImage(
            (ImTextureID)image->GetID(),
            imagePos,
            imagePos + imageSize
        );

        ImGui::Dummy(imageSize);

        ImGui::PopID();
        ImGui::EndGroup();
    }

    void Application::SetupDockspace()
    {
        ImGuiID dockspaceID = ImGui::GetID(m_DockspaceID.c_str());

        static bool first = true;
        if (first)
        {
            first = false;

            ImGui::DockBuilderRemoveNode(dockspaceID);

            ImGuiViewport* viewport = ImGui::GetMainViewport();

            ImGui::DockBuilderAddNode(dockspaceID, ImGuiDockNodeFlags_DockSpace);

            ImGui::DockBuilderSetNodeSize(dockspaceID, viewport->WorkSize);

            ImGuiID leftID;
            ImGuiID centerID;

            const float sidebarWidth = UI::SIDEBAR_WIDTH;
            const float ratio        = sidebarWidth / viewport->WorkSize.x;

            ImGui::DockBuilderSplitNode(
                dockspaceID,
                ImGuiDir_Left,
                ratio,
                &leftID,
                &centerID
            );

            ImGui::DockBuilderDockWindow("SideMenu", leftID);
            ImGui::DockBuilderDockWindow("QBank", centerID);

            ImGui::DockBuilderFinish(dockspaceID);
        }
    }

    void Application::ImportBank(const std::string& p_AbsPath, bool p_SaveToSession)
    {
        if (p_AbsPath.empty())
            return;

        auto filePath = std::filesystem::path(p_AbsPath).lexically_normal();
        if (p_AbsPath == "Default" || filePath.filename() == "Default")
        {
            m_Banks.try_emplace("Default");
            m_Banks["Default"].Path = "Default";
            return;
        }

        const std::string path  = filePath.generic_string();

        Bank importedBank       = ImportQuestionBank(path);
        if (importedBank.Path.empty())
            return;

        m_Banks[path]           = std::move(importedBank);
        if (p_SaveToSession)
        {
            auto it = std::find_if(m_Session.Banks.begin(), m_Session.Banks.end(), [&](const auto& p_Path)
            {
                return p_Path == path;
            });

            if (it == m_Session.Banks.end())
                m_Session.Banks.push_back(path);
        }
    }

    void Application::RemoveBank(const std::string& p_AbsPath)
    {
        if (m_Session.StartBank == p_AbsPath)
        {
            m_Bank              = nullptr;
            m_Session.StartBank = "";
        }

        m_Banks.erase(p_AbsPath);
        std::erase_if(m_Session.Banks, [&](const std::string& p_Bank)
        {
            return p_Bank == p_AbsPath;
        });
    }

    void Application::ChangeBank(const std::string& p_AbsPath)
    {
        auto filePath = std::filesystem::path(p_AbsPath).lexically_normal();
        if (p_AbsPath == "Default" || filePath.filename() == "Default" || p_AbsPath.empty())
        {
            auto defaultBank = m_Banks.find("Default");
            if (defaultBank != m_Banks.end())
            {
                m_Bank              = &defaultBank->second;
                m_Session.StartBank = "Default";
                m_CategorySelected.clear();
                m_FilteredQuestions.clear();
            }
            return;
        }

        const std::string path = filePath.generic_string();
        auto it                 = m_Banks.find(path);
        if (it == m_Banks.end() && std::filesystem::exists(path))
        {
            ImportBank(path, false);
            it = m_Banks.find(path);
        }

        if (it == m_Banks.end())
        {
            for (auto candidate = m_Banks.begin(); candidate != m_Banks.end(); ++candidate)
            {
                if (candidate->first != "Default" && NormalizeBankPath(candidate->first) == path)
                {
                    it = candidate;
                    break;
                }
            }
        }

        if (it != m_Banks.end())
        {
            m_Bank              = &it->second;
            m_Session.StartBank = path;
            m_CategorySelected.clear();
            m_FilteredQuestions.clear();
        }
    }

    std::shared_ptr<Image> Application::GetClipboardImage()
    {
        auto data  = Clipboard::GetImage();
        if (!data)
            return nullptr;

        auto image = Image::Create(data->Pixels, data->Width, data->Height);
        if (!image)
            return nullptr;

        return image;
    }

    uint64_t Application::LoadClipboardImage()
    {
        if (!m_Bank)
            return 0;

        auto image = GetClipboardImage();
        if (!image)
            return 0;

        return LoadClipboardImage(image);
    }

    uint64_t Application::LoadClipboardImage(const std::shared_ptr<Image>& p_Image)
    {
        if (!m_Bank || !p_Image) return 0;

        ImageData data = {};
        data.Width     = p_Image->GetWidth();
        data.Height    = p_Image->GetHeight();
        data.Data      = p_Image->GetData();

        auto curTime   = time(nullptr);
        auto hash      = static_cast<uint64_t>(curTime);
        HashCombine(hash, data.Width, data.Height);


        const size_t imageCount = std::min(m_Session.RecentImagesIndex, AppSession::MAX_RECENT_IMAGES);
        const size_t newCount   = std::min(imageCount + 1, AppSession::MAX_RECENT_IMAGES);

        for (size_t i = newCount; i > 0; --i)
        {
            const size_t destination            = i - 1;
            if (destination == 0)
                continue;
            m_Session.RecentImages[destination] = m_Session.RecentImages[destination - 1];
        }

        m_Session.RecentImages[0]   = data;
        m_Session.RecentImagesIndex = newCount;
        m_Bank->Images[hash]        = p_Image;

        return hash;
    }

    void Application::RemoveRecentImage(size_t p_Index)
    {
        const size_t imageCount                 = std::min(m_Session.RecentImagesIndex, AppSession::MAX_RECENT_IMAGES);
        if (p_Index >= imageCount)
            return;

        for (size_t i = p_Index; i + 1 < imageCount; ++i)
        {
            m_Session.RecentImages[i]          = m_Session.RecentImages[i + 1];
        }

        m_Session.RecentImages[imageCount - 1] = {};
        m_Session.RecentImagesIndex            = imageCount - 1;
    }

    void Application::PromoteRecentImage(size_t p_Index)
    {
        const size_t imageCount       = std::min(m_Session.RecentImagesIndex, AppSession::MAX_RECENT_IMAGES);
        if (p_Index >= imageCount)
            return;

        if (p_Index == 0)
            return;

        ImageData selected            = m_Session.RecentImages[p_Index];
        for (size_t i = p_Index; i > 0; --i)
        {
            m_Session.RecentImages[i] = m_Session.RecentImages[i - 1];
        }

        m_Session.RecentImages[0]     = selected;
    }

    void Application::DrawQuestionDetails(Question& p_Question, uint32_t& p_QuestionToDelete, bool p_IsEditing, bool p_FilteredIfNeeded, bool p_IsAnswering, bool p_ExplanationVisible)
    {
        ImGui::PushID((int)p_Question.ID);

        const auto& theme = UI::ThemeManager::GetCurrentTheme();

        bool open = ImGui::TreeNodeEx(("Questão " + std::to_string(p_Question.ID)).c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding | ImGuiTreeNodeFlags_Bullet);
        if (p_IsEditing && m_Session.Editable)
        {
            ImGui::SameLine();
            if (ImGui::Button(ICON_MDI_SQUARE_EDIT_OUTLINE))
            {
                const int questionIndex = static_cast<int>(&p_Question - m_Bank->Questions.data());
                As<QuestionPanel>(m_Panels["QuestionPanel"])->SetQuestionToEdit(questionIndex);
                m_Panels["QuestionPanel"]->SetActive(true);
            }
            ImGui::SameLine();
            if (ImGui::Button(ICON_MDI_DELETE_FOREVER))
            {
                p_QuestionToDelete = p_Question.ID;
            }
        }

        if (open)
        {
            QuestionLayout layout = {};
            auto layoutIt         = m_Bank->Layouts.find(p_Question.Layout);
            if (layoutIt != m_Bank->Layouts.end())
                layout            = layoutIt->second;

            layout.Normalize();

            float questionDetailsHeight = UI::CalculateQuestionDetailsHeight(p_Question, ImGui::GetContentRegionAvail().x);
            questionDetailsHeight       = p_Question.Image != 0 ? questionDetailsHeight + std::max(layout.ImageSize.y, 32.0f) : questionDetailsHeight;

            ImGui::BeginChild("##QuestionDetails", ImVec2(0, questionDetailsHeight), true);
            {
                UI::DrawCategoryButtons(p_Question.Categories, ImGui::GetContentRegionAvail().x, m_CategorySelected, m_FilteredQuestions, false, m_Session.Editable, p_FilteredIfNeeded);

                auto questionImage = m_Bank->Images.find(p_Question.Image);
                if (p_Question.Image != 0 && questionImage != m_Bank->Images.end() && questionImage->second)
                {
                    const ImVec2 availableImageSize = ImGui::GetContentRegionAvail();
                    float width                     = layout.ImageSize.x > 0.0f ? layout.ImageSize.x : availableImageSize.x;
                    float height                    = std::max(layout.ImageSize.y, 32.0f);

                    if (width < availableImageSize.x)
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableImageSize.x - width) * 0.5f);

                    ImGui::BeginChild("##QuestionImage", ImVec2(width, height), false);
                    ShowImage(p_Question.Image, width, height);
                    ImGui::EndChild();
                }

                if (!p_Question.Text.empty())
                {
                    const auto availableSize = ImGui::GetContentRegionAvail();
                    float wrappedHeight      = UI::CalculateWrappedTextHeight(p_Question.Text, availableSize.x, UI::PADDING);
                    const ImVec2 textSize    = {
                        layout.TextSize.x > 0.0f ? std::min(layout.TextSize.x, availableSize.x)       : availableSize.x,
                        layout.TextSize.y > 0.0f ? std::clamp(layout.TextSize.y, 0.0f, wrappedHeight) : wrappedHeight
                    };

                    ImGui::BeginChild("##QuestionInfo", { availableSize.x, wrappedHeight }, true);

                    ImGui::SetCursorPos(ImVec2(UI::PADDING, UI::PADDING));

                    if (textSize.x < availableSize.x)
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableSize.x - textSize.x) * 0.5f);

                    if (textSize.y < wrappedHeight)
                        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (wrappedHeight - textSize.y) * 0.5f);
                    else if (textSize.y > wrappedHeight)
                        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (textSize.y - wrappedHeight) * 0.5f);

                    ImGui::PushTextWrapPos(availableSize.x - UI::PADDING - ((availableSize.x - textSize.x) * 0.5f));
                    ImGui::TextUnformatted(p_Question.Text.c_str());
                    ImGui::PopTextWrapPos();

                    ImGui::EndChild();
                }

                const auto availableOptionsSize = ImGui::GetContentRegionAvail();
                const ImVec2 optionsSize        = {
                    layout.OptionsSize.x > 0.0f ? std::min(layout.OptionsSize.x, availableOptionsSize.x) : availableOptionsSize.x,
                    layout.OptionsSize.y > 0.0f ? std::min(layout.OptionsSize.y, availableOptionsSize.y) : 0.0f
                };

                if (optionsSize.x < availableOptionsSize.x)
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableOptionsSize.x - optionsSize.x) * 0.5f);

                ImGui::BeginChild("##AnswerOptionsRegion", optionsSize, false);

                if (ImGui::BeginTable("##AnswerOptions", 3, ImGuiTableFlags_SizingStretchProp))
                {
                    ImGui::TableSetupColumn("A", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("B", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("C", ImGuiTableColumnFlags_WidthStretch);

                    const size_t answerCount = p_Question.Answers.size();
                    for (size_t i = 0; i < answerCount; i += 3)
                    {
                        ImGui::TableNextRow();

                        for (size_t column = 0; column < 3; column++)
                        {
                            const size_t answerIndex = i + column;

                            ImGui::TableNextColumn();
                            if (answerIndex >= answerCount)
                                continue;

                            auto index   = static_cast<int>(answerIndex);
                            ImGui::PushID(index);

                            auto& answer = p_Question.Answers[answerIndex];
                            EnsureAnswerValue(answer);

                            if (!p_IsAnswering)
                            {
                                bool isCorrect          = false;
                                if (answer.Type == AnswerType::Mark)
                                {
                                    const bool selected = Answer::GetValue<bool>(answer.Value);
                                    const bool expected = Answer::IsType<bool>(answer.CorrectAnswer) && Answer::GetValue<bool>(answer.CorrectAnswer);
                                    isCorrect           = expected || (selected && expected);
                                }
                                else if (auto correctAnswer = std::get_if<std::string>(&answer.CorrectAnswer))
                                {
                                    auto answerValue    = Answer::GetIfValue<std::string>(answer.Value);
                                    isCorrect           = correctAnswer->empty() || (answerValue && *answerValue == *correctAnswer);
                                }
                                else
                                    isCorrect           = IsAnswerCorrect(answer);

                                if (isCorrect)
                                    ImGui::PushStyleColor(ImGuiCol_Text, theme.TextSuccess);
                                else
                                    ImGui::PushStyleColor(ImGuiCol_Text, theme.TextError);

                                ImGui::BeginDisabled();
                            }

                            if (p_Question.Answers.size() > 1ull)
                            {
                                ImGui::Text("(%c)", 'A' + static_cast<char>(index));
                                ImGui::SameLine();
                            }

                            if (answer.Type == AnswerType::Mark && Answer::IsType<bool>(answer.Value))
                            {
                                ImGui::Checkbox("", &Answer::GetValue<bool>(answer.Value));
                                ImGui::SameLine();
                            }

                            auto answerImage           = m_Bank->Images.find(answer.Image);
                            if (answer.Image != 0 && answerImage != m_Bank->Images.end() && answerImage->second)
                            {
                                const ImVec2 available = ImGui::GetContentRegionAvail();
                                float width            = std::clamp(available.x, layout.AnswerImageMinSize.x, layout.AnswerImageMaxSize.x);
                                float height           = std::clamp(available.y, layout.AnswerImageMinSize.y, layout.AnswerImageMaxSize.y);
                                ShowImage(answer.Image, width, height);
                                ImGui::SameLine();
                            }

                            if (!answer.Text.empty())
                            {
                                ImGui::PushTextWrapPos();
                                ImGui::TextUnformatted(answer.Text.c_str());
                                ImGui::PopTextWrapPos();
                            }

                            if (answer.Type == AnswerType::Input)
                            {
                                if (layout.InputSameline)
                                    ImGui::SameLine();

                                auto size  = ImGui::GetContentRegionAvail();
                                if (layout.InputSize.x > 0.0f)
                                    size.x = std::min(layout.InputSize.x, size.x);
                                if (layout.InputSize.y > 0.0f)
                                    size.y = std::max(layout.InputSize.y, ImGui::GetFontSize() + ImGui::GetStyle().ItemSpacing.y * 1.5f);

                                if (auto value = Answer::GetIfValue<std::string>(answer.Value))
                                {
                                    static char inputText[1024] = {};
                                    strcpy_s(inputText, sizeof(inputText), value->c_str());

                                    if (ImGui::InputTextMultiline("##InputText", inputText, sizeof(inputText), size, ImGuiInputTextFlags_WordWrap))
                                    {
                                        *value = inputText;
                                    }
                                }
                                else if (auto value = Answer::GetIfValue<float>(answer.Value))
                                {
                                    ImGui::SetNextItemWidth(size.x);
                                    ImGui::InputFloat("##InputFloat", value);
                                }
                                else if (auto value = Answer::GetIfValue<int>(answer.Value))
                                {
                                    ImGui::SetNextItemWidth(size.x);
                                    ImGui::InputInt("##InputInt", value);
                                }
                            }

                            if (!p_IsAnswering)
                            {
                                ImGui::EndDisabled();
                                ImGui::PopStyleColor();
                            }

                            ImGui::PopID();
                        }
                    }
                    ImGui::EndTable();
                }
                ImGui::EndChild();
            }
            ImGui::EndChild();

            if (!p_Question.Explanation.empty() && p_ExplanationVisible)
            {
                ImGui::Text("Explicação:");

                float height = UI::CalculateWrappedTextHeight(p_Question.Explanation, ImGui::GetContentRegionAvail().x, UI::PADDING);
                ImGui::BeginChild("##Explanation", ImVec2(0, height), true);

                ImGui::SetCursorPos(ImVec2(UI::PADDING, UI::PADDING));

                ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x - UI::PADDING);
                ImGui::TextUnformatted(p_Question.Explanation.c_str());
                ImGui::PopTextWrapPos();

                ImGui::EndChild();
            }

            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    void Application::BeginDockspace(ImGuiDockNodeFlags p_DockFlags, ImGuiWindowFlags p_WindowFlags)
    {
        static ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoCloseButton;

        ImGuiWindowFlags window_flags             = ImGuiWindowFlags_NoDocking | p_WindowFlags;
        if (!m_Spec.CustomTitlebar)
            window_flags                         |= ImGuiWindowFlags_MenuBar;

        // fullscreen
        {
            const ImGuiViewport* viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(viewport-> WorkPos);
            ImGui::SetNextWindowSize(viewport->WorkSize);

            ImGui::SetNextWindowViewport(viewport->ID);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 3.0f);
            window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
            window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
        }

        if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode)
            window_flags |= ImGuiWindowFlags_NoBackground;

        const bool isMaximized = m_Session.Maximize;

        ImGui::PushStyleColor(ImGuiCol_MenuBarBg, ImVec4{ 0.0f, 0.0f, 0.0f, 0.0f });

        const auto& theme = UI::ThemeManager::GetCurrentTheme();
        ImGui::PushStyleColor(ImGuiCol_WindowBg, theme.TitlebarBg);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, isMaximized ? ImVec2(UI::PADDING, UI::PADDING) : ImVec2(1.0f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 3.0f);

        ImGui::Begin(m_DockspaceWindowID.c_str(), nullptr, window_flags);

        ImGui::PopStyleColor(2); // ImGuiCol_MenuBarBg && ImGuiCol_WindowBg

        ImGui::PopStyleVar(3); //  WindowRounding && WindowPadding && WindowBorderSize

        // Draw window border if the window is not maximized
        if (!isMaximized)
        {
            UI::RenderWindowOuterBorders(ImGui::GetCurrentWindow(), 1.0f);
        }

        if (m_Spec.CustomTitlebar)
        {
            UIDrawTitlebar();
            ImGui::SetCursorPosY(UI::TITLEBAR_HEIGHT);
        }

        // Submit the DockSpace
        ImGuiIO& io = ImGui::GetIO();
        if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable)
        {
            ImGuiID dockspace_id = ImGui::GetID(m_DockspaceID.c_str());
            ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags | p_DockFlags);
        }
    }

    void Application::EndDockspace()
    {
        ImGui::End();
    }

} // namespace QB
