/**
 * @file    Environment.cpp
 * @brief   Implements 3D room environment geometry and billboard rendering.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Environment.hpp"
#include "core/Logger.hpp"
#include "hal/Renderer3D.hpp"
#include "utils/IOUtils.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

Environment::Environment() : fbConfig(nullptr)
{
    for (int i = 0; i < MAX_ENVIRONMENT_TEXTURES; i++)
    {
        displayLists[i] = nullptr;
        dlHandles[i] = 0;
        dlSizes[i] = 0;
        textureIDs[i] = -1;
    }
}

bool Environment::loadEnvBinary(const std::string& fullBinaryPath, int maxTextureCount)
{
#ifndef NDEBUG
    logMessage(LogSeverity::DEBUG, "Opening '" + fullBinaryPath + "'");
#endif

    FILE* file = std::fopen(fullBinaryPath.c_str(), "rb");
    if (!file)
    {
        logMessage(LogSeverity::ERROR, "Failed to open environment file: " + fullBinaryPath);
        cleanup();
        return false;
    }

    char magic[4];
    if (std::fread(magic, 1, 4, file) != 4 || magic[0] != 'E' || magic[1] != 'N' || magic[2] != 'V' || magic[3] != '1')
    {
        logMessage(LogSeverity::ERROR, "Invalid environment magic header in: " + fullBinaryPath);
        std::fclose(file);
        cleanup();
        return false;
    }

    uint32_t groupCount = 0;
    if (std::fread(&groupCount, sizeof(uint32_t), 1, file) != 1 || groupCount > static_cast<uint32_t>(maxTextureCount))
    {
        logMessage(LogSeverity::ERROR, "Invalid groupCount in: " + fullBinaryPath);
        std::fclose(file);
        cleanup();
        return false;
    }

    for (uint32_t i = 0; i < groupCount; i++)
    {
        if (std::fread(&dlSizes[i], sizeof(uint32_t), 1, file) != 1)
        {
            logMessage(LogSeverity::ERROR, "Failed to read display list size in: " + fullBinaryPath);
            std::fclose(file);
            cleanup();
            return false;
        }

        displayLists[i] = nullptr;

        if (dlSizes[i] > 0)
        {
            if (static_cast<size_t>(dlSizes[i]) > (SIZE_MAX / sizeof(uint32_t)) - 1)
            {
                logMessage(LogSeverity::ERROR, "Display list size overflow in: " + fullBinaryPath);
                std::fclose(file);
                cleanup();
                return false;
            }

            displayLists[i] =
                static_cast<uint32_t*>(std::malloc((static_cast<size_t>(dlSizes[i]) + 1) * sizeof(uint32_t)));
            if (!displayLists[i])
            {
                logMessage(LogSeverity::ERROR, "Failed to allocate memory for environment display list");
                std::fclose(file);
                cleanup();
                return false;
            }

            displayLists[i][0] = dlSizes[i];
            if (std::fread(&displayLists[i][1], sizeof(uint32_t), dlSizes[i], file) != dlSizes[i])
            {
                std::fclose(file);
                cleanup();
                return false;
            }
            dlHandles[i] = aegis::hal::registerDisplayList(displayLists[i]);
        }
    }

    std::fclose(file);
    return true;
}

bool Environment::load(const Types::EnvironmentConfig* config,
                       std::array<const unsigned int*, MAX_ENVIRONMENT_TEXTURES> bitmaps)
{
    cleanup();

    if (!config || !config->name() || !config->binary_file() || !config->textures())
    {
        logMessage(LogSeverity::ERROR, "EnvironmentConfig is null or missing required fields");
        return false;
    }

    const int textureCount = static_cast<int>(config->textures()->size());
    if (textureCount > MAX_ENVIRONMENT_TEXTURES)
    {
        logMessage(LogSeverity::ERROR, "EnvironmentConfig textures exceeds MAX_ENVIRONMENT_TEXTURES");
        return false;
    }

    fbConfig = config;

    const std::string fullBinaryPath =
        aegis::io::getBasePath() + "environments/" + config->name()->str() + "/" + config->binary_file()->str();

    if (!loadEnvBinary(fullBinaryPath, textureCount))
    {
        return false;
    }

    for (int i = 0; i < textureCount; i++)
    {
        textureIDs[i] = -1;

        if (!bitmaps[i])
        {
            continue;
        }

        const auto* tex = config->textures()->Get(static_cast<flatbuffers::uoffset_t>(i));
        textureIDs[i] = aegis::hal::createTexture3D(
            static_cast<uint16_t>(tex->width()), static_cast<uint16_t>(tex->height()), bitmaps[i], true, true);
    }

    logMessage(LogSeverity::DEBUG, "Environment loaded successfully: " + config->name()->str());
    return true;
}

void Environment::draw() const
{
    if (!fbConfig || !fbConfig->textures())
    {
        return;
    }

    const int textureCount = static_cast<int>(fbConfig->textures()->size());
    for (int i = 0; i < textureCount; i++)
    {
        if (textureIDs[i] < 0)
        {
            continue;
        }

        if (dlHandles[i] != 0)
        {
            aegis::hal::bindTexture3D(textureIDs[i]);
            aegis::hal::drawDisplayList(dlHandles[i]);
        }
    }
}

void Environment::drawBillboards(bool faceCamera, ae::q20_12_t camX, ae::q20_12_t camY, ae::q20_12_t camZ) const
{
    if (!fbConfig)
    {
        return;
    }

    const auto* bbs = fbConfig->billboards();
    const int textureCount = fbConfig->textures() ? static_cast<int>(fbConfig->textures()->size()) : 0;
    if (!bbs || bbs->size() == 0)
    {
        return;
    }

    for (flatbuffers::uoffset_t i = 0; i < bbs->size(); i++)
    {
        const auto* fbb = bbs->Get(i);
        if (!fbb || fbb->tex_slot() < 0 || fbb->tex_slot() >= textureCount || textureIDs[fbb->tex_slot()] < 0)
        {
            continue;
        }

        BillboardData bb{};
        bb.name = "";
        bb.x = ae::q4_12_t::from_raw_value(fbb->x());
        bb.y = ae::q4_12_t::from_raw_value(fbb->y());
        bb.z = ae::q4_12_t::from_raw_value(fbb->z());
        bb.halfWidth = ae::q4_12_t::from_raw_value(fbb->half_width());
        bb.halfHeight = ae::q4_12_t::from_raw_value(fbb->half_height());
        bb.texSlot = fbb->tex_slot();
        bb.u0 = ae::q12_4_t::from_raw_value(fbb->u0());
        bb.v0 = ae::q12_4_t::from_raw_value(fbb->v0());
        bb.u1 = ae::q12_4_t::from_raw_value(fbb->u1());
        bb.v1 = ae::q12_4_t::from_raw_value(fbb->v1());

        aegis::render::renderTexturedBillboard(bb, textureIDs[bb.texSlot], faceCamera, camX, camY, camZ);
    }
}

void Environment::cleanup()
{
    for (int i = 0; i < MAX_ENVIRONMENT_TEXTURES; i++)
    {
        if (dlHandles[i] != 0)
        {
            aegis::hal::releaseDisplayList(dlHandles[i]);
            dlHandles[i] = 0;
        }
        if (displayLists[i])
        {
            free(displayLists[i]);
            displayLists[i] = nullptr;
        }

        dlSizes[i] = 0;

        if (textureIDs[i] >= 0)
        {
            // Release the underlying GPU texture slot so VRAM is not leaked across room transitions.
            aegis::render::deleteTexture(textureIDs[i]);
        }
    }

    fbConfig = nullptr;
}
