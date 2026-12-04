#pragma once
#include "Panel.h"
#include "Definitions.h"
#include <array>

namespace QB
{
    class LayoutPanel : public Panel
    {
        public:
            LayoutPanel();

            void Open(const std::string& p_Name, bool p_NewLayout, bool p_DeferApply = false);
            bool ConsumeSavedLayout(std::string& p_Name, QuestionLayout& p_Layout);
            void OnImGui() override;

        private:
            std::string m_OriginalName;
            QuestionLayout m_Draft;
            std::array<char, 256> m_NameBuffer = {};
            bool m_NewLayout                   = false;
            bool m_DeferApply                  = false;
            bool m_HasSavedLayout              = false;
            std::string m_SavedLayoutName;
            QuestionLayout m_SavedLayout;
    };
}
