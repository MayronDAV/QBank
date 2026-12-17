#include "Utils.h"
#include "Application.h"
#include "UI/FontManager.h"

// std
#include <iostream>
#include <sstream>

// lib
#include <imgui_internal.h>
#include <stb/stb_image.h>
#include <stb/stb_image_resize2.h>



namespace QB
{
    uint8_t* LoadImageFromFile(const char* p_Path, uint32_t* p_Width, uint32_t* p_Height, uint32_t* p_Channels, uint32_t* p_Bytes, bool* p_IsHDR, bool p_FlipY)
    {
        stbi_set_flip_vertically_on_load(p_FlipY);

        int texWidth = 0, texHeight = 0, texChannels = 0;
        stbi_uc* pixels   = nullptr;
        int sizeOfChannel = 8;
        if (stbi_is_hdr(p_Path))
        {
            sizeOfChannel = 32;
            pixels        = (uint8_t*)stbi_loadf(p_Path, &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
            if (p_IsHDR)
                *p_IsHDR  = true;
        }
        else
        {
            pixels        = stbi_load(p_Path, &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
            if (p_IsHDR)
                *p_IsHDR  = false;
        }

        if (!p_IsHDR && s_MaxImageWidth > 0 && s_MaxImageHeight > 0 && ((uint32_t)texWidth > s_MaxImageWidth || (uint32_t)texHeight > s_MaxImageHeight))
        {
            uint32_t texWidthOld = texWidth, texHeightOld = texHeight;
            float aspectRatio    = static_cast<float>(texWidth) / static_cast<float>(texHeight);
            if ((uint32_t)texWidth > s_MaxImageWidth)
            {
                texWidth         = s_MaxImageWidth;
                texHeight        = static_cast<uint32_t>(s_MaxImageWidth / aspectRatio);
            }
            if ((uint32_t)texHeight > s_MaxImageHeight)
            {
                texHeight        = s_MaxImageHeight;
                texWidth         = static_cast<uint32_t>(s_MaxImageHeight * aspectRatio);
            }

            int resizedChannels    = texChannels;
            uint8_t* resizedPixels = (stbi_uc*)malloc(texWidth * texHeight * resizedChannels);

            if (p_IsHDR)
                stbir_resize_float_linear((float*)pixels, texWidthOld, texHeightOld, 0, (float*)resizedPixels, texWidth, texHeight, 0, STBIR_RGBA);
            else
                stbir_resize_uint8_linear(pixels, texWidthOld, texHeightOld, 0, resizedPixels, texWidth, texHeight, 0, STBIR_RGBA);

            free(pixels);
            pixels = resizedPixels;
        }

        if (!pixels)
        {
            std::cerr << "Could not load image '" << p_Path << "'!\n";

            texChannels = 4;

            if (p_Width)    *p_Width    = 2;
            if (p_Height)   *p_Height   = 2;
            if (p_Bytes)    *p_Bytes    = sizeOfChannel / 8;
            if (p_Channels) *p_Channels = texChannels;

            const int32_t size          = (*p_Width) * (*p_Height) * texChannels;
            uint8_t* data               = new uint8_t[size];

            uint8_t datatwo[16] = {
                255, 0  , 255, 255,
                0,   0  , 0,   255,
                0,   0  , 0,   255,
                255, 0  , 255, 255
            };

            memcpy(data, datatwo, size);

            return data;
        }

        if (texChannels != 4)
            texChannels = 4;

        if (p_Width)    *p_Width    = texWidth;
        if (p_Height)   *p_Height   = texHeight;
        if (p_Bytes)    *p_Bytes    = sizeOfChannel / 8;
        if (p_Channels) *p_Channels = texChannels;

        const uint64_t size         = uint64_t(texWidth) * uint64_t(texHeight) * uint64_t(texChannels) * uint64_t(sizeOfChannel / 8U);
        uint8_t* result             = new uint8_t[size];
        memcpy(result, pixels, size);

        stbi_image_free(pixels);
        return result;
    }

    bool LoadImageFromMemory(const void* p_Buffer, uint64_t p_Length, ImageData& p_Result)
    {
        int width, height, channels;
        uint64_t size   = 0;
        uint8_t* data   = stbi_load_from_memory((const stbi_uc*)p_Buffer, p_Length, &width, &height, &channels, 4);
        if (!data)
            return false;

        size            = (uint64_t)width * height * 4;
        p_Result.Width  = width;
        p_Result.Height = height;

        p_Result.Data.clear();
        p_Result.Data.resize(size);
        memcpy(p_Result.Data.data(), data, size);

        stbi_image_free(data);
        return true;
    }

    std::shared_ptr<Image> LoadImage(const std::string& p_Path)
    {
        uint32_t width, height, channels = 4, bytes = 1;
        bool isHDR    = false;
        uint8_t* data = LoadImageFromFile(p_Path.c_str(), &width, &height, &channels, &bytes, &isHDR, false);

        ImageSpecification spec = {};
        spec.Width              = width;
        spec.Height             = height;
        spec.Format             = (isHDR) ? ImageFormat::RGBA32_FLOAT : ImageFormat::RGBA8;

        uint64_t imageSize      = uint64_t(width) * uint64_t(height) * uint64_t(channels) * uint64_t(bytes);
        auto texture            = Image::Create(spec, data, imageSize);
        if (!texture)
        {
            std::cerr << "Failed to create texture!\n";
            free(data);
            return nullptr;
        }

        free(data);
        return texture;
    }

} // namespace QB