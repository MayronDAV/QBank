#include "Application.h"
#include "FileDialog.h"
#include "Clipboard.h"
#include "Utils.h"
#include "FontManager.h"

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

#if defined(QB_WINDOWS)
#   include "../Resources/resource.h"

#   include <windows.h>
#   include <shlobj.h>
#   include <shobjidl.h>
#   include <propkey.h>
#   include <propvarutil.h>
#   include <wrl/client.h>
#   include <shellapi.h>

#   ifndef GLFW_EXPOSE_NATIVE_WIN32
#       define GLFW_EXPOSE_NATIVE_WIN32
#   endif // !GLFW_EXPOSE_NATIVE_WIN32
#   include <GLFW/glfw3native.h>

    using Microsoft::WRL::ComPtr;

#endif



namespace QB
{
    #include "Embedded/RobotoBold.inl"
    #include "Embedded/RobotoMedium.inl"
    #include "Embedded/RobotoRegular.inl"

    namespace
    {
        static std::string NormalizeBankPath(const std::filesystem::path& p_Path)
        {
            return std::filesystem::absolute(p_Path).lexically_normal().generic_string();
        }

        static void  BeginDockspace(std::string p_ID, std::string p_Dockspace, bool p_MenuBar, ImGuiDockNodeFlags p_DockFlags, ImGuiWindowFlags p_WindowFlags = 0)
        {
            static bool opt_fullscreen = true;
            static bool opt_padding = false;
            static ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoCloseButton;

            ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDocking | p_WindowFlags;
            if (p_MenuBar)
                window_flags |= ImGuiWindowFlags_MenuBar;

            if (opt_fullscreen)
            {
                const ImGuiViewport* viewport = ImGui::GetMainViewport();
                if (p_MenuBar)
                {
                    ImGui::SetNextWindowPos(viewport->WorkPos);
                    ImGui::SetNextWindowSize(viewport->WorkSize);
                }
                else
                {
                    ImGui::SetNextWindowPos(viewport->Pos);
                    ImGui::SetNextWindowSize(viewport->Size);
                }

                ImGui::SetNextWindowViewport(viewport->ID);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
                window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse
                    | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
                window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
            }
            else
            {
                dockspace_flags &= ~ImGuiDockNodeFlags_PassthruCentralNode;
            }

            if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode)
                window_flags |= ImGuiWindowFlags_NoBackground;

            ImGui::PushStyleColor(ImGuiCol_WindowBg, { 0.0f, 0.0f, 0.0f, 1.0f });
            if (!opt_padding)
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
            ImGui::Begin(p_Dockspace.c_str(), nullptr, window_flags);
            if (!opt_padding)
                ImGui::PopStyleVar();
            ImGui::PopStyleColor(); // windowBg

            if (opt_fullscreen)
                ImGui::PopStyleVar(2);

            // Submit the DockSpace
            ImGuiIO& io = ImGui::GetIO();
            if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable)
            {
                ImGuiID dockspace_id = ImGui::GetID(p_ID.c_str());
                ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags | p_DockFlags);
            }
        }

        static void  EndDockspace()
        {
            ImGui::End();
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
            uint32_t Version      = 2;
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
            out.write(reinterpret_cast<const char*>(&header), sizeof(header));

            out.write(reinterpret_cast<const char*>(&p_Session.Maximize), sizeof(p_Session.Maximize));
            out.write(reinterpret_cast<const char*>(&p_Session.Width), sizeof(p_Session.Width));
            out.write(reinterpret_cast<const char*>(&p_Session.Height), sizeof(p_Session.Height));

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
                out.write(reinterpret_cast<const char*>(&hasData), sizeof(hasData));
                if (!hasData) continue;

                out.write(reinterpret_cast<const char*>(&image.Width), sizeof(image.Width));
                out.write(reinterpret_cast<const char*>(&image.Height), sizeof(image.Height));

                size_t dataSize = image.Data.size();
                out.write(reinterpret_cast<const char*>(&dataSize), sizeof(dataSize));
                out.write(reinterpret_cast<const char*>(image.Data.data()), dataSize);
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
            if (header.Version > 2)
            {
                std::cerr << "Failed to import app session: " << path << ", the session is more up-to-date!\n";
                return {};
            }

            in.read(reinterpret_cast<char*>(&session.Maximize), sizeof(session.Maximize));
            in.read(reinterpret_cast<char*>(&session.Width), sizeof(session.Width));
            in.read(reinterpret_cast<char*>(&session.Height), sizeof(session.Height));

            session.StartBank        = ReadString(in);
            session.StartBank        = NormalizeBankPath(session.StartBank);
            session.CategorySelected = ReadString(in);

            session.Banks.resize(header.BanksCount);
            for (size_t i = 0; i < header.BanksCount; i++)
            {
                session.Banks[i] = ReadString(in);
                session.Banks[i] = NormalizeBankPath(session.Banks[i]);
            }

            session.RecentImagesIndex = 0;
            session.RecentImages.fill({});

            if (header.Version >= 2)
            {
                in.read(reinterpret_cast<char*>(&session.RecentImagesIndex), sizeof(session.RecentImagesIndex));
                for (size_t i = 0; i < AppSession::MAX_RECENT_IMAGES; i++)
                {
                    bool hasData = false;
                    in.read(reinterpret_cast<char*>(&hasData), sizeof(hasData));
                    if (!hasData) continue;

                    ImageData image;

                    in.read(reinterpret_cast<char*>(&image.Width), sizeof(image.Width));
                    in.read(reinterpret_cast<char*>(&image.Height), sizeof(image.Height));

                    size_t dataSize = 0;
                    in.read(reinterpret_cast<char*>(&dataSize), sizeof(dataSize));

                    image.Data.resize(dataSize);
                    in.read(reinterpret_cast<char*>(image.Data.data()), dataSize);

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

        static float CalculateQuestionDetailsHeight(const Question& p_Question, float p_Width)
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

    #if defined(QB_WINDOWS)
        static constexpr wchar_t QBANK_APP_ID[] = L"APP_ID.QBank";

        std::filesystem::path GetExecutableDirectory()
        {
            wchar_t executablePath[MAX_PATH] = {};
            DWORD length                     = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
            if (length == 0 || length >= MAX_PATH)
                return std::filesystem::path();

            return std::filesystem::path(executablePath).parent_path();
        }

        bool RegisterQBankFileAssociation()
        {
            wchar_t executablePath[MAX_PATH] = {};
            DWORD length = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
            if (length == 0 || length >= MAX_PATH)
                return false;

            const std::wstring exePath = executablePath;
            const std::wstring keys[]  =
            {
                L"Software\\Classes\\.qbank\\OpenWithProgids",
                L"Software\\Classes\\QBank.Bank",
                L"Software\\Classes\\QBank.Bank\\DefaultIcon",
                L"Software\\Classes\\QBank.Bank\\shell\\open\\command"
            };

            HKEY key = nullptr;

            // Register OpenWithProgids.
            if (RegCreateKeyExW(HKEY_CURRENT_USER, keys[0].c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
                return false;

            LONG result = RegSetValueExW(key, L"QBank.Bank", 0, REG_NONE, nullptr, 0);
            RegCloseKey(key);

            if (result != ERROR_SUCCESS)
                return false;

            // Register the ProgID.
            if (RegCreateKeyExW(HKEY_CURRENT_USER, keys[1].c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
                return false;

            const wchar_t description[] = L"QBank Bank File";
            result = RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(description), sizeof(description));

            if (result == ERROR_SUCCESS)
            {
                result = RegSetValueExW(key, L"AppUserModelID", 0, REG_SZ, reinterpret_cast<const BYTE*>(QBANK_APP_ID), sizeof(QBANK_APP_ID));
            }

            RegCloseKey(key);

            if (result != ERROR_SUCCESS)
                return false;

            // Register the icon.
            if (RegCreateKeyExW(HKEY_CURRENT_USER, keys[2].c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
                return false;

            const std::wstring iconPath = L"\"" + exePath + L"\",0";
            result = RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(iconPath.c_str()), static_cast<DWORD>((iconPath.size() + 1) * sizeof(wchar_t)));

            RegCloseKey(key);
            if (result != ERROR_SUCCESS)
                return false;

            // Register the open command.
            if (RegCreateKeyExW(HKEY_CURRENT_USER, keys[3].c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
                return false;

            const std::wstring command = L"\"" + exePath + L"\" --bank \"%1\"";
            result = RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));

            RegCloseKey(key);
            if (result != ERROR_SUCCESS)
                return false;

            // Notify Windows Shell about the association changes.
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
            return true;
        }

        void AddRecentFile(const std::wstring& p_FilePath)
        {
            ComPtr<IShellItem> item;

            HRESULT hr = SHCreateItemFromParsingName(p_FilePath.c_str(), nullptr, IID_PPV_ARGS(&item));
            if (FAILED(hr))
                return;

            SHARDAPPIDINFO info = {};
            info.psi            = item.Get();
            info.pszAppID       = QBANK_APP_ID;

            SHAddToRecentDocs(SHARD_APPIDINFO, &info);
        }

        bool InitializeWindowsJumpList()
        {
            HRESULT hr                 = SetCurrentProcessExplicitAppUserModelID(QBANK_APP_ID);
            return SUCCEEDED(hr);
        }

        bool AddJumpListTask(IObjectCollection* p_Tasks, const wchar_t* p_Executable, const wchar_t* p_Title, const wchar_t* p_Arguments, const wchar_t* p_Description)
        {
            ComPtr<IShellLinkW> shortcut;

            HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shortcut));
            if (FAILED(hr))
                return false;

            hr = shortcut->SetPath(p_Executable);
            if (FAILED(hr))
                return false;

            hr = shortcut->SetArguments(p_Arguments);
            if (FAILED(hr))
                return false;

            // Use the application's icon.
            hr = shortcut->SetIconLocation(p_Executable, 0);
            if (FAILED(hr))
                return false;

            hr = shortcut->SetDescription(p_Description);
            if (FAILED(hr))
                return false;

            ComPtr<IPropertyStore> properties;

            hr = shortcut.As(&properties);
            if (FAILED(hr))
                return false;

            PROPVARIANT title;
            PropVariantInit(&title);

            hr = InitPropVariantFromString(p_Title, &title);
            if (FAILED(hr))
                return false;

            hr = properties->SetValue(PKEY_Title, title);
            PropVariantClear(&title);

            if (FAILED(hr))
                return false;

            hr = properties->Commit();
            if (FAILED(hr))
                return false;

            return SUCCEEDED(p_Tasks->AddObject(shortcut.Get()));
        }

        bool UpdateWindowsJumpList()
        {
            ComPtr<ICustomDestinationList> destinationList;

            HRESULT hr = CoCreateInstance(CLSID_DestinationList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&destinationList));
            if (FAILED(hr))
                return false;

            hr                         = destinationList->SetAppID(QBANK_APP_ID);
            if (FAILED(hr))
                return false;

            UINT maxSlots = 0;

            // Start building the Jump List.
            ComPtr<IObjectArray> removedItems;

            hr = destinationList->BeginList(&maxSlots, IID_PPV_ARGS(&removedItems));
            if (FAILED(hr))
                return false;

            // Add the automatic Recent category.
            hr = destinationList->AppendKnownCategory(KDC_RECENT);
            if (FAILED(hr))
            {
                destinationList->AbortList();
                return false;
            }

            wchar_t executablePath[MAX_PATH] = {};
            DWORD pathLength                 = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
            if (pathLength == 0 || pathLength >= MAX_PATH)
            {
                destinationList->AbortList();
                return false;
            }

            ComPtr<IObjectCollection> tasks;
            hr = CoCreateInstance(CLSID_EnumerableObjectCollection, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&tasks));
            if (FAILED(hr))
            {
                destinationList->AbortList();
                return false;
            }

            // New Window
            if (!AddJumpListTask(tasks.Get(), executablePath, L"Nova Janela", L"--new-window", L"Abre uma nova janela do QBank"))
            {
                destinationList->AbortList();
                return false;
            }

            // Open File
            if (!AddJumpListTask(tasks.Get(), executablePath, L"Abrir arquivo", L"--open-dialog", L"Abre um arquivo de banco"))
            {
                destinationList->AbortList();
                return false;
            }

            ComPtr<IObjectArray> taskArray;

            hr = tasks.As(&taskArray);
            if (FAILED(hr))
            {
                destinationList->AbortList();
                return false;
            }

            hr = destinationList->AddUserTasks(taskArray.Get());
            if (FAILED(hr))
            {
                destinationList->AbortList();
                return false;
            }

            // Commit the new Jump List.
            return SUCCEEDED(destinationList->CommitList());
        }

        std::optional<std::wstring> ParseBankArgument(int p_Argc, LPWSTR* p_Argv)
        {
            if (!p_Argv)
                return std::nullopt;

            std::optional<std::wstring> result;

            for (int i = 1; i < p_Argc; ++i)
            {
                const std::wstring argument = p_Argv[i];

                if (argument == L"--bank" || argument == L"-b")
                {
                    if (i + 1 < p_Argc)
                        result = p_Argv[++i];
                    break;
                }
            }

            return result;
        }

        bool HasOpenDialogArgument(int p_Argc, LPWSTR* p_Argv)
        {
            if (!p_Argv)
                return false;

            bool result = false;
            for (int i = 1; i < p_Argc; ++i)
            {
                if (std::wstring(p_Argv[i]) == L"--open-dialog")
                {
                    result = true;
                    break;
                }
            }
            return result;
        }

        bool HasNewWindowArgument(int p_Argc, LPWSTR* p_Argv)
        {
            if (!p_Argv)
                return false;

            bool result = false;
            for (int i = 1; i < p_Argc; ++i)
            {
                if (std::wstring(p_Argv[i]) == L"--new-window")
                {
                    result = true;
                    break;
                }
            }

            return result;
        }

        bool SetTaskbarDisplayName(HWND p_Window)
        {
            ComPtr<IPropertyStore> properties;

            HRESULT hr = SHGetPropertyStoreForWindow(p_Window, IID_PPV_ARGS(&properties));
            if (FAILED(hr))
                return false;

            PROPVARIANT value;
            PropVariantInit(&value);

            hr = InitPropVariantFromString(L"QBank", &value);
            if (FAILED(hr))
                return false;

            hr = properties->SetValue(PKEY_AppUserModel_RelaunchDisplayNameResource, value);
            PropVariantClear(&value);

            if (FAILED(hr))
                return false;

            return SUCCEEDED(properties->Commit());
        }

    #endif

    } // namespace

    Application::Application(int p_Argc, char** p_Argv)
    {
        s_Instance = this;

    #if defined(QB_WINDOWS)
        m_Paths.ExecutableDirectory = GetExecutableDirectory();
    #else
        if (p_Argc > 0 && p_Argv && p_Argv[0] != nullptr)
        {
            std::filesystem::path executablePath = std::filesystem::absolute(p_Argv[0]);
            m_Paths.ExecutableDirectory          = executablePath.parent_path();
        }
        else
            m_Paths.ExecutableDirectory = std::filesystem::current_path();
    #endif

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

    #if defined(QB_WINDOWS)
        if (!RegisterQBankFileAssociation())
        {
            std::cerr << "Failed to register QBank file association!\n";
        }

        if (!InitializeWindowsJumpList())
        {
            std::cerr << "Failed to initialize Windows Jump List!\n";
        }

        if (!UpdateWindowsJumpList())
        {
            std::cerr << "Failed to update Windows Jump List!\n";
        }

        int argc        = 0;
        LPWSTR* argv    = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argc < 2)
        {
            Init(true);

            if (argv)
                LocalFree(argv);
            return;
        }

        bool newWindow  = HasNewWindowArgument(argc, argv);
        bool openDialog = HasOpenDialogArgument(argc, argv);
        auto bank       = ParseBankArgument(argc, argv);

        if (argv)
            LocalFree(argv);

        Init(!newWindow && !openDialog && !bank);

        if (!newWindow)
        {
            if (openDialog)
            {
                if (auto file       = FileDialog::OpenBankFile(glfwGetWin32Window(m_Window)))
                {
                    auto absPath    = std::filesystem::absolute(*file).lexically_normal();
                    auto absPathStr = absPath.generic_string();

                    if (!absPathStr.empty() && std::filesystem::exists(absPathStr))
                    {
                        ImportBank(absPathStr);
                        ChangeBank(absPathStr);

                        if (m_Bank)
                            AddRecentFile(absPath.generic_wstring());
                    }
                    else
                    {
                        std::cerr << "Failed to open the bank path, the file doesn't exist! " << absPathStr << "\n";
                        m_Bank = &m_Banks["Default"];
                    }
                }
            }
            else if (bank)
            {
                auto absPath    = std::filesystem::absolute(*bank).lexically_normal();
                auto absPathStr = absPath.generic_string();

                if (!absPathStr.empty() && std::filesystem::exists(absPathStr))
                {
                    ImportBank(absPathStr);
                    ChangeBank(absPathStr);

                    if (m_Bank)
                        AddRecentFile(absPath.generic_wstring());
                }
                else
                {
                    std::cerr << "Failed to open the bank path, the file doesn't exist! " << absPathStr << "\n";
                    m_Bank = &m_Banks["Default"];
                }
            }
        }

    #else
        std::string bankPath = "";

        for (int i = 0; i < p_Argc; i++)
        {
            if (strcmp(p_Argv[i], "--help") == 0 || strcmp(p_Argv[i], "-h") == 0)
            {
                std::cout << "Usage: \n";
                std::cout << "  --help[-h]                   | Show this message.\n";
                std::cout << "  --bank[-b] [bank_path]       | Open the QBank with the bank path!\n";
            }

            if (strcmp(p_Argv[i], "--bank") == 0 || strcmp(p_Argv[i], "-b") == 0)
            {
                if (i + 1 < p_Argc)
                    bankPath = std::filesystem::absolute(p_Argv[i + 1]).string();
                else
                    std::cout << "Bank path not provided after --bank or -b flag.\n";
            }
        }

        Init(bankPath.empty());

        if (!bankPath.empty())
        {
            if (std::filesystem::exists(bankPath))
            {
                auto absPath        = std::filesystem::absolute(bankPath).lexically_normal().generic_string();
                ImportBank(absPath);
                ChangeBank(absPath);

            }
            else
                std::cerr << "Failed to open the bank path, the file doesn't exist! " << bankPath << "\n";
        }
    #endif
    }

    Application::Application()
    {
        s_Instance = this;

        Init();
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
        while (!glfwWindowShouldClose(m_Window))
        {
            glfwPollEvents();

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

            BeginDockspace("MyDockspace", "MainDockspace", true, ImGuiDockNodeFlags_NoTabBar | ImGuiDockNodeFlags_NoResizeX | ImGuiDockNodeFlags_NoResizeY);

            if (ImGui::BeginMenuBar())
            {
                if (ImGui::BeginMenu("Arquivo"))
                {
                    if (ImGui::MenuItem("Novo"))
                    {
                        m_BankExportWindow = false;
                        m_BankCreateWindow = true;
                    }

                    if (ImGui::BeginMenu("Abrir"))
                    {
                        if (ImGui::MenuItem("Arquivo..."))
                        {
                            std::string path = "";
                            if (FileDialog::Open({ { "Banks", "*.qbank" } }, "Banks", path) == FileDialogResult::SUCCESS)
                            {
                                auto filePath = std::filesystem::absolute(path).lexically_normal().generic_string();
                                ImportBank(filePath);
                                ChangeBank(filePath);
                            }
                        }

                        if (!m_BankNames.empty())
                            ImGui::Separator();

                        for (const auto& path : m_BankNames)
                        {
                            auto stem = std::filesystem::path(path).stem().string();
                            if (ImGui::MenuItem(stem.c_str()))
                            {
                                auto filePath = std::filesystem::absolute(path).lexically_normal().generic_string();
                                ImportBank(filePath);
                                ChangeBank(filePath);
                            }
                        }

                        ImGui::EndMenu();
                    }

                    ImGui::Separator();

                    if (ImGui::MenuItem("Salvar", nullptr, false, m_Bank != nullptr && !m_Bank->Path.empty()))
                    {
                        ExportQuestionBank(*m_Bank);
                    }

                    if (ImGui::MenuItem("Salvar Como"))
                    {
                        m_BankCreateWindow = false;
                        m_BankExportWindow = true;
                    }

                    ImGui::Separator();

                    if (ImGui::MenuItem("Sair"))
                    {
                        glfwSetWindowShouldClose(m_Window, true);
                    }

                    ImGui::EndMenu();
                }

                if (ImGui::BeginMenu("Editar"))
                {
                    if (ImGui::MenuItem("Adicionar Questão"))
                    {
                        m_Panels["QuestionPanel"]->SetActive(true);
                    }

                    if (ImGui::MenuItem("Imagens"))
                    {
                        m_Panels["ImagesPanel"]->SetActive(true);
                    }

                    if (ImGui::MenuItem("Layouts"))
                    {
                        As<Panel, LayoutPanel>(m_Panels["LayoutPanel"])->Open("", true);
                    }

                    ImGui::EndMenu();
                }

                if (ImGui::MenuItem("Finalizar Tentativa", nullptr, false, m_Bank != nullptr))
                {
                    m_Bank->CurStatus              = {};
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
                                isCorrect           = isCorrect && (selected == expected);
                            }
                            else
                                isCorrect           = isCorrect && IsAnswerCorrect(answer);
                        }

                        if (isCorrect)
                            m_Bank->CurStatus.CorrectAnswers++;
                        else
                            m_Bank->CurStatus.IncorrectQuestions.push_back(i);
                    }
                    m_Panels["StatsPanel"]->SetActive(true);
                }

                ImGui::EndMenuBar();
            }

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

    void Application::Init(bool p_LoadStartBank)
    {
        if (!glfwInit())
        {
            std::cerr << "Failed to initialize GLFW\n";
            std::exit(-1);
        }

        m_Session  = ImportAppSession();

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_MAXIMIZED, m_Session.Maximize);

        int width  = 800, height = 600;
        if (!m_Session.Maximize)
        {
            width  = m_Session.Width;
            height = m_Session.Height;
        }
        
        m_Window   = glfwCreateWindow(width, height, "QBank", nullptr, nullptr);
        if (!m_Window)
        {
            std::cerr << "Failed to create GLFW window\n";
            glfwTerminate();
            std::exit(-1);
        }

    #if defined(QB_WINDOWS)
        {
            HWND hwnd           = glfwGetWin32Window(m_Window);
            SetTaskbarDisplayName(hwnd);

            HINSTANCE hInstance = GetModuleHandle(NULL);
            HICON hIcon         = LoadIconW(hInstance, MAKEINTRESOURCE(IDI_APP_ICON));
            if (hIcon)
            {
                SendMessage(hwnd, WM_SETICON, ICON_BIG,    (LPARAM)hIcon);
                SendMessage(hwnd, WM_SETICON, ICON_SMALL,  (LPARAM)hIcon);
                SendMessage(hwnd, WM_SETICON, ICON_SMALL2, (LPARAM)hIcon);
            }
        }
    #endif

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
            Application& data = *(Application*)glfwGetWindowUserPointer(p_Window);
            data.m_Session.Width = p_Width;
            data.m_Session.Height = p_Height;
        });

        glfwSetWindowMaximizeCallback(m_Window, [](GLFWwindow* p_Window, int p_Maximize)
        {
            Application& data = *(Application*)glfwGetWindowUserPointer(p_Window);
            data.m_Session.Maximize = p_Maximize == GLFW_TRUE;
        });

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();

        ImGuiIO& io     = ImGui::GetIO(); (void)io;
        io.IniFilename  = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;       // Enable Keyboard Controls
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;           // Enable Docking
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;         // Enable Multi-Viewport / Platform Windows
        io.ConfigFlags |= ImGuiConfigFlags_DpiEnableScaleViewports;
        io.ConfigFlags |= ImGuiConfigFlags_DpiEnableScaleFonts;
        io.ConfigFlags |= ImGuiConfigFlags_DpiEnableScaleViewports;

        ImGui::StyleColorsDark();

        ImFontConfig icons_config     = {};
        icons_config.MergeMode        = false;
        icons_config.PixelSnapH       = true;
        icons_config.OversampleH      = icons_config.OversampleV = 1;
        icons_config.GlyphMinAdvanceX = 4.0f;
        icons_config.SizePixels       = 12.0f;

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
        auto regular       = io.Fonts->AddFontFromMemoryCompressedTTF(RobotoRegular_compressed_data, RobotoRegular_compressed_size, fontSize,        &icons_config, ranges);
        auto medium        = io.Fonts->AddFontFromMemoryCompressedTTF(RobotoMedium_compressed_data,  RobotoMedium_compressed_size,  fontSize * 0.8f, &icons_config, ranges);
        auto bold          = io.Fonts->AddFontFromMemoryCompressedTTF(RobotoBold_compressed_data,    RobotoBold_compressed_size,    fontSize + 2.0f, &icons_config, ranges);

        io.Fonts->TexGlyphPadding          = 1;
        for (int n = 0; n < io.Fonts->Sources.Size; n++)
        {
            ImFontConfig& font_config      = io.Fonts->Sources[n];
            font_config.RasterizerMultiply = 1.0f;
        }

        FontManager::AppendFont("Regular", regular);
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
        m_Banks["Default"].Path = "Default";

        if (p_LoadStartBank && !m_Session.StartBank.empty())
        {
            if (m_Session.StartBank == "Default")
                m_Bank = &m_Banks["Default"];
            else
            {
                ImportBank(m_Session.StartBank, false);
                ChangeBank(m_Session.StartBank);
            }
        }
        else
        {
            m_Session.StartBank = "";
        }

        if (!m_Bank)
            m_Bank = &m_Banks["Default"];

        m_ExternalDragDrop.Initialize(m_Window);

        uint32_t whiteTextureData = 0xffffffff;
        m_WhiteImage              = Image::Create({}, (uint8_t*)&whiteTextureData, sizeof(uint32_t));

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
            float categoriesHeight = std::max(CalculateCategoryButtonsHeight(m_Bank->Categories, ImGui::GetContentRegionAvail().x), PADDING * 2.0f) + 5.0f;
            ImGui::BeginChild("Categories", ImVec2(0, categoriesHeight));
            DrawCategoryButtons(m_Bank->Categories, ImGui::GetContentRegionAvail().x, m_CategorySelected, m_FilteredQuestions, true);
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
        const float buttonWidth  = SIDEBAR_WIDTH;
        const float buttonHeight = ImGui::CalcTextSize(text).x + 20.0f;

        auto banksPanel = m_Panels["BanksPanel"]->IsActive();
        if (VerticalButton(text, ImVec2(buttonWidth, buttonHeight), banksPanel))
        {
            m_Panels["BanksPanel"]->SetActive(!banksPanel);
        }

        ImGui::End();
        ImGui::PopStyleVar(3);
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

        ImU32 backgroundColor = IM_COL32(30, 30, 30, 255);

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
        ImGuiID dockspaceID = ImGui::GetID("MyDockspace");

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

            const float sidebarWidth = SIDEBAR_WIDTH;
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

        if (p_AbsPath == "Default")
        {
            m_Banks.try_emplace("Default");
            m_Banks["Default"].Path = "Default";
            return;
        }

        const std::string path  = NormalizeBankPath(p_AbsPath);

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
        if (p_AbsPath == "Default")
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

        const std::string path = NormalizeBankPath(p_AbsPath);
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

        bool open = ImGui::TreeNodeEx(("Questão " + std::to_string(p_Question.ID)).c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding | ImGuiTreeNodeFlags_Bullet);
        if (p_IsEditing)
        {
            ImGui::SameLine();
            if (ImGui::Button("Editar"))
            {
                const int questionIndex = static_cast<int>(&p_Question - m_Bank->Questions.data());
                As<Panel, QuestionPanel>(m_Panels["QuestionPanel"])->SetQuestionToEdit(questionIndex);
                m_Panels["QuestionPanel"]->SetActive(true);
            }
            ImGui::SameLine();
            if (ImGui::Button("Deletar"))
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

            float questionDetailsHeight = CalculateQuestionDetailsHeight(p_Question, ImGui::GetContentRegionAvail().x);
            questionDetailsHeight       = p_Question.Image != 0 ? questionDetailsHeight + std::max(layout.ImageSize.y, 32.0f) : questionDetailsHeight;

            ImGui::BeginChild("##QuestionDetails", ImVec2(0, questionDetailsHeight), true);
            {
                if (p_FilteredIfNeeded)
                    DrawCategoryButtons(p_Question.Categories, ImGui::GetContentRegionAvail().x, m_CategorySelected, m_FilteredQuestions);
                else
                    DrawCategoryButtons(p_Question.Categories, ImGui::GetContentRegionAvail().x, false);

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
                    float wrappedHeight      = CalculateWrappedTextHeight(p_Question.Text, availableSize.x, PADDING);
                    const ImVec2 textSize    = {
                        layout.TextSize.x > 0.0f ? std::min(layout.TextSize.x, availableSize.x)       : availableSize.x,
                        layout.TextSize.y > 0.0f ? std::clamp(layout.TextSize.y, 0.0f, wrappedHeight) : wrappedHeight
                    };

                    ImGui::BeginChild("##QuestionInfo", { availableSize.x, wrappedHeight }, true);

                    ImGui::SetCursorPos(ImVec2(PADDING, PADDING));

                    if (textSize.x < availableSize.x)
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableSize.x - textSize.x) * 0.5f);

                    if (textSize.y < wrappedHeight)
                        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (wrappedHeight - textSize.y) * 0.5f);
                    else if (textSize.y > wrappedHeight)
                        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (textSize.y - wrappedHeight) * 0.5f);

                    ImGui::PushTextWrapPos(availableSize.x - PADDING - ((availableSize.x - textSize.x) * 0.5f));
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
                                    isCorrect           = isCorrect && (selected == expected);
                                }
                                else if (auto correctAnswer = std::get_if<std::string>(&answer.CorrectAnswer))
                                {
                                    auto answerValue    = Answer::GetIfValue<std::string>(answer.Value);
                                    isCorrect           = correctAnswer->empty() || (answerValue && correctAnswer->find(*answerValue) != std::string::npos);
                                }
                                else
                                    isCorrect = isCorrect && IsAnswerCorrect(answer);

                                if (isCorrect)
                                    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(0, 255, 0, 255));
                                else
                                    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 0, 0, 255));

                                ImGui::BeginDisabled();
                            }

                            if (answer.Type == AnswerType::Mark && Answer::IsType<bool>(answer.Value))
                            {
                                ImGui::Checkbox("", &Answer::GetValue<bool>(answer.Value));
                                ImGui::SameLine();
                            }

                            if (p_Question.Answers.size() > 1ull)
                            {
                                ImGui::Text("(%c)", 'A' + static_cast<char>(index));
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

                float height = CalculateWrappedTextHeight(p_Question.Explanation, ImGui::GetContentRegionAvail().x, PADDING);
                ImGui::BeginChild("##Explanation", ImVec2(0, height), true);

                ImGui::SetCursorPos(ImVec2(PADDING, PADDING));

                ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x - PADDING);
                ImGui::TextUnformatted(p_Question.Explanation.c_str());
                ImGui::PopTextWrapPos();

                ImGui::EndChild();
            }

            ImGui::TreePop();
        }

        ImGui::PopID();
    }

} // namespace QB
