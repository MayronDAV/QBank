#pragma once
#include "Image.h"
#include "Definitions.h"

// lib
#include <imgui.h>

// std
#include <string>
#include <sstream>
#include <memory>
#include <type_traits>
#include <vector>



namespace QB
{
    inline constexpr uint32_t s_MaxImageWidth    = 2048;
    inline constexpr uint32_t s_MaxImageHeight   = 2048;

    inline uint64_t HashString(std::string_view p_Str)
    {
        uint64_t hash = 14695981039346656037ull;

        for (char c : p_Str)
        {
            hash ^= (uint64_t)c;
            hash *= 1099511628211ull;
        }

        return hash;
    }

    template <typename T>
    inline void     HashCombine(std::size_t& p_Seed, const T& p_Value)
    {
        std::hash<T> hasher;
        p_Seed ^= hasher(p_Value) + 0x9e3779b9 + (p_Seed << 6) + (p_Seed >> 2);
    }

    template <typename T, typename... Rest>
    inline void     HashCombine(std::size_t& p_Seed, const T& p_Value, const Rest&... p_Rest)
    {
        HashCombine(p_Seed, p_Value);
        (HashCombine(p_Seed, p_Rest), ...);
    }

    template<typename T> struct is_shared_ptr : std::false_type {};
    template<typename U> struct is_shared_ptr<std::shared_ptr<U>> : std::true_type {};
    template<typename T> inline constexpr bool is_shared_ptr_v = is_shared_ptr<T>::value;

    template<typename T> concept SharedPtr = is_shared_ptr_v<T>;

    template<class U, SharedPtr T>
    std::shared_ptr<U> As(const T& p_Class)
    {
        static_assert(std::is_polymorphic_v<typename T::element_type>, "As requires a polymorphic source type." );
        return std::dynamic_pointer_cast<U>(p_Class);
    }

    uint8_t* LoadImageFromFile(const char* p_Path, uint32_t* p_Width, uint32_t* p_Height, uint32_t* p_Channels, uint32_t* p_Bytes, bool* p_IsHDR, bool p_FlipY);
    bool LoadImageFromMemory(const void* p_Buffer, uint64_t p_Length, ImageData& p_Result);
    std::shared_ptr<Image> LoadImage(const std::string& p_Path);

} // namespace QB