#pragma once
#include "Image.h"

// lib
#include <imgui.h>

// std
#include <cstdint>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <array>
#include <unordered_map>
#include <variant>



namespace QB
{
    enum class AnswerType : uint8_t
    {
        Mark = 0,
        Input
    };

    enum class InputType : uint8_t
    {
        Text = 0,
        Integer,
        Decimal
    };

    using AnswerValue = std::variant<
        std::monostate,
        bool,
        std::string,
        float,
        int
    >;

    struct Answer
    {
        std::string Text          = "";
        AnswerType Type           = AnswerType::Mark;
        InputType InputValueType  = InputType::Text;
        uint64_t Image            = 0;

        AnswerValue CorrectAnswer = false;
        AnswerValue Value         = false;

        template<typename T>
        static bool IsType(AnswerValue p_Value)
        {
            return std::holds_alternative<T>(p_Value);
        }

        template<typename T>
        static T* GetIfValue(AnswerValue& p_Value)
        {
            return std::get_if<T>(&p_Value);
        }

        template<typename T>
        static T& GetValue(AnswerValue& p_Value)
        {
            return std::get<T>(p_Value);
        }
    };

    struct Question
    {
        uint32_t ID             = 0;
        std::string Text        = "";
        std::string Explanation = "";
        std::string Categories  = "";
        std::vector<Answer> Answers;
        bool Multiple           = false;
        uint64_t Image          = 0;
        std::string Layout      = "Default";
    };

    struct Status
    {
        int CorrectAnswers;
        int TotalAnswers;
        std::vector<int> IncorrectQuestions;
    };

    struct QuestionLayout
    {
        inline static constexpr float MAX_WIDTH        = 2000.0f;
        inline static constexpr float MAX_HEIGHT       = 2000.0f;
        inline static constexpr float MAX_INPUT_WIDTH  = 2000.0f;
        inline static constexpr float MAX_INPUT_HEIGHT = 2000.0f;

        std::string Name          = "Default";
        ImVec2 ImageSize          = { 0.0f , 200.0f };
        ImVec2 TextSize           = { 0.0f , 150.0f };
        ImVec2 OptionsSize        = { 0.0f , 300.0f };
        ImVec2 AnswerImageMinSize = { 0.0f , 0.0f   };
        ImVec2 AnswerImageMaxSize = { 40.0f, 40.0f  };
        bool InputSameline        = false;
        ImVec2 InputSize          = { 0.0f, 40.0f };

        void Normalize()
        {
            ImageSize.x              = std::clamp(ImageSize.x, 0.0f, MAX_WIDTH);
            ImageSize.y              = std::clamp(ImageSize.y, 0.0f, MAX_HEIGHT);
            TextSize.x               = std::clamp(TextSize.x, 0.0f, MAX_WIDTH);
            TextSize.y               = std::clamp(TextSize.y, 0.0f, MAX_HEIGHT);
            OptionsSize.x            = std::clamp(OptionsSize.x, 0.0f, MAX_WIDTH);
            OptionsSize.y            = std::clamp(OptionsSize.y, 0.0f, MAX_HEIGHT);
            AnswerImageMinSize.x     = std::clamp(AnswerImageMinSize.x, 0.0f, MAX_WIDTH);
            AnswerImageMinSize.y     = std::clamp(AnswerImageMinSize.y, 0.0f, MAX_HEIGHT);
            AnswerImageMaxSize.x     = std::clamp(AnswerImageMaxSize.x, 0.0f, MAX_WIDTH);
            AnswerImageMaxSize.y     = std::clamp(AnswerImageMaxSize.y, 0.0f, MAX_HEIGHT);

            if (AnswerImageMaxSize.x > 0.0f && AnswerImageMinSize.x > AnswerImageMaxSize.x)
                AnswerImageMinSize.x = AnswerImageMaxSize.x;
            if (AnswerImageMaxSize.y > 0.0f && AnswerImageMinSize.y > AnswerImageMaxSize.y)
                AnswerImageMinSize.y = AnswerImageMaxSize.y;

            InputSize.x              = std::clamp(InputSize.x, 0.0f, MAX_INPUT_WIDTH);
            InputSize.y              = std::clamp(InputSize.y, 0.0f, MAX_INPUT_HEIGHT);
        }
    };

    struct Bank
    {
        std::string Path = "";
        std::string Categories;
        std::vector<Question> Questions;
        std::unordered_map<uint64_t, std::shared_ptr<Image>> Images;
        std::unordered_map<std::string, QuestionLayout> Layouts;

        Status CurStatus = {};

        Bank()
        {
            Layouts["Default"] = QuestionLayout{};
        }

        uint32_t GetNextQuestionID()
        {
            return Questions.size() > 0 ? Questions.back().ID + 1 : 1;
        }
    };

    struct ImageData
    {
        std::vector<uint8_t> Data;
        uint32_t Width;
        uint32_t Height;

        bool Empty() const
        {
            return Data.empty() || Width <= 0 || Height <= 0;
        }

        ImageData()
        {
            Width = Height = 0;
        }
    };

    struct AppSession
    {
        inline static constexpr size_t MAX_RECENT_IMAGES = 5ul;

        bool Editable                  = false;
        bool RegisteredWindowsTasks    = false;
        bool Maximize                  = false;
        int WindowedWidth              = 800;
        int WindowedHeight             = 800;
        int Width                      = 800;
        int Height                     = 600;

        std::string Theme              = "Escuro";

        std::vector<std::string> Banks;
        std::string StartBank          = "";
        std::string CategorySelected   = "";

        std::array<ImageData, MAX_RECENT_IMAGES> RecentImages;
        size_t RecentImagesIndex       = 0;
    };

} // namespace QB