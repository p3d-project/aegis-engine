/**
 * @file    Environment.cpp
 * @brief   Implements 3D room environment geometry and billboard rendering.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Environment.hpp"
#include "core/Logger.hpp"
#include "utils/IOUtils.hpp"
#include <cstdint>
#include <math.h>
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>

Environment::Environment() : dbEntry(nullptr), fbConfig(nullptr)
{
    for (int i = 0; i < MAX_ENVIRONMENT_TEXTURES; i++)
    {
        displayLists[i] = nullptr;
        dlSizes[i] = 0;
        textureIDs[i] = 0;
    }
}

bool Environment::load(const EnvironmentDbEntry* entry,
                       std::array<const unsigned int*, MAX_ENVIRONMENT_TEXTURES> bitmaps)
{
    cleanup();

    // Guard against a missing/oversized db entry before touching it
    if (!entry || entry->textureCount > MAX_ENVIRONMENT_TEXTURES)
    {
        logMessage(LogSeverity::ERROR, "EnvironmentDbEntry textures exceeds MAX_ENVIRONMENT_TEXTURES or entry is null");
        return false;
    }

    dbEntry = entry;

    const std::string fullBinaryPath =
        aegis::io::getBasePath() + "environments/" + entry->name + "/" + entry->binaryFile;

#ifndef NDEBUG
    logMessage(LogSeverity::DEBUG, "Opening '" + fullBinaryPath + "'");
#endif

    FILE* file = fopen(fullBinaryPath.c_str(), "rb");
    if (!file)
    {
        logMessage(LogSeverity::ERROR, "Failed to open environment file: " + fullBinaryPath);
        cleanup();
        return false;
    }

    char magic[4];
    if (fread(magic, 1, 4, file) != 4)
    {
        logMessage(LogSeverity::ERROR, "Failed to read environment magic header from: " + fullBinaryPath);
        fclose(file);
        cleanup();
        return false;
    }

    if (magic[0] != 'E' || magic[1] != 'N' || magic[2] != 'V' || magic[3] != '1')
    {
        logMessage(LogSeverity::ERROR, "Invalid environment magic header in: " + fullBinaryPath);
        fclose(file);
        cleanup();
        return false;
    }

    uint32_t groupCount = 0;
    if (fread(&groupCount, sizeof(uint32_t), 1, file) != 1)
    {
        logMessage(LogSeverity::ERROR, "Failed to read groupCount from: " + fullBinaryPath);
        fclose(file);
        cleanup();
        return false;
    }

    if (groupCount > (uint32_t)entry->textureCount)
    {
        logMessage(LogSeverity::ERROR, "groupCount exceeds entry->textureCount in: " + fullBinaryPath);
        fclose(file);
        cleanup();
        return false;
    }

    // Display list load
    for (uint32_t i = 0; i < groupCount; i++)
    {
        if (fread(&dlSizes[i], sizeof(uint32_t), 1, file) != 1)
        {
            logMessage(LogSeverity::ERROR, "Failed to read display list size in: " + fullBinaryPath);
            fclose(file);
            cleanup(); // frees any displayLists[0..i) already allocated this call
            return false;
        }

        displayLists[i] = nullptr;

        if (dlSizes[i] > 0)
        {
            displayLists[i] = (uint32_t*)malloc((dlSizes[i] + 1) * sizeof(uint32_t));

            if (!displayLists[i])
            {
                logMessage(LogSeverity::ERROR, "Failed to allocate memory for environment display list");
                fclose(file);
                cleanup();
                return false;
            }

            displayLists[i][0] = dlSizes[i];

            if (fread(&displayLists[i][1], sizeof(uint32_t), dlSizes[i], file) != dlSizes[i])
            {
                fclose(file);
                cleanup();
                return false;
            }
        }
    }

    fclose(file);

    // Texture upload
    for (int i = 0; i < entry->textureCount; i++)
    {
        textureIDs[i] = 0;

        if (bitmaps.empty() || !bitmaps[i])
        {
            continue;
        }

        aegis::render::uploadTexture(textureIDs[i],
                                     GL_RGBA,
                                     entry->textures[i].width,
                                     entry->textures[i].height,
                                     TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T,
                                     bitmaps[i]);
    }

    logMessage(LogSeverity::DEBUG, "Environment loaded successfully: " + std::string(entry->name));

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

#ifndef NDEBUG
    logMessage(LogSeverity::DEBUG, "Opening '" + fullBinaryPath + "'");
#endif

    FILE* file = fopen(fullBinaryPath.c_str(), "rb");
    if (!file)
    {
        logMessage(LogSeverity::ERROR, "Failed to open environment file: " + fullBinaryPath);
        cleanup();
        return false;
    }

    char magic[4];
    if (fread(magic, 1, 4, file) != 4 || magic[0] != 'E' || magic[1] != 'N' || magic[2] != 'V' || magic[3] != '1')
    {
        logMessage(LogSeverity::ERROR, "Invalid environment magic header in: " + fullBinaryPath);
        fclose(file);
        cleanup();
        return false;
    }

    uint32_t groupCount = 0;
    if (fread(&groupCount, sizeof(uint32_t), 1, file) != 1 || groupCount > static_cast<uint32_t>(textureCount))
    {
        logMessage(LogSeverity::ERROR, "Invalid groupCount in: " + fullBinaryPath);
        fclose(file);
        cleanup();
        return false;
    }

    for (uint32_t i = 0; i < groupCount; i++)
    {
        if (fread(&dlSizes[i], sizeof(uint32_t), 1, file) != 1)
        {
            logMessage(LogSeverity::ERROR, "Failed to read display list size in: " + fullBinaryPath);
            fclose(file);
            cleanup();
            return false;
        }

        displayLists[i] = nullptr;

        if (dlSizes[i] > 0)
        {
            displayLists[i] = (uint32_t*)malloc((dlSizes[i] + 1) * sizeof(uint32_t));
            if (!displayLists[i])
            {
                logMessage(LogSeverity::ERROR, "Failed to allocate memory for environment display list");
                fclose(file);
                cleanup();
                return false;
            }

            displayLists[i][0] = dlSizes[i];
            if (fread(&displayLists[i][1], sizeof(uint32_t), dlSizes[i], file) != dlSizes[i])
            {
                fclose(file);
                cleanup();
                return false;
            }
        }
    }

    fclose(file);

    for (int i = 0; i < textureCount; i++)
    {
        textureIDs[i] = 0;

        if (bitmaps.empty() || !bitmaps[i])
        {
            continue;
        }

        const auto* tex = config->textures()->Get(static_cast<flatbuffers::uoffset_t>(i));
        aegis::render::uploadTexture(textureIDs[i],
                                     GL_RGBA,
                                     tex->width(),
                                     tex->height(),
                                     TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T,
                                     bitmaps[i]);
    }

    logMessage(LogSeverity::DEBUG, "Environment loaded successfully: " + config->name()->str());
    return true;
}

void Environment::draw()
{
    int textureCount = 0;
    if (fbConfig && fbConfig->textures())
    {
        textureCount = static_cast<int>(fbConfig->textures()->size());
    }
    else if (dbEntry)
    {
        textureCount = dbEntry->textureCount;
    }
    else
    {
        return;
    }

    for (int i = 0; i < textureCount; i++)
    {
        if (!textureIDs[i])
        {
            continue;
        }

        aegis::render::renderDisplayList(displayLists[i], textureIDs[i]);
    }
}

void Environment::drawBillboards(bool faceCamera, ae::q20_12_t camX, ae::q20_12_t camY, ae::q20_12_t camZ)
{
    if (fbConfig)
    {
        const auto* bbs = fbConfig->billboards();
        const int textureCount = fbConfig->textures() ? static_cast<int>(fbConfig->textures()->size()) : 0;
        if (!bbs || bbs->size() == 0)
        {
            return;
        }

        for (flatbuffers::uoffset_t i = 0; i < bbs->size(); i++)
        {
            const auto* fbb = bbs->Get(i);
            if (!fbb || fbb->tex_slot() < 0 || fbb->tex_slot() >= textureCount || !textureIDs[fbb->tex_slot()])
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
        return;
    }

    if (!dbEntry || dbEntry->billboardCount == 0)
    {
        return;
    }

    for (int i = 0; i < dbEntry->billboardCount; i++)
    {
        const auto& bb = dbEntry->billboards[i];
        // Skip any billboard that references an out-of-range texture slot
        if (bb.texSlot >= dbEntry->textureCount)
        {
            continue;
        }
        // Skip any billboard that references a texture slot that has no bound texture ID
        if (!textureIDs[bb.texSlot])
        {
            continue;
        }

        aegis::render::renderTexturedBillboard(bb, textureIDs[bb.texSlot], faceCamera, camX, camY, camZ);
    }
}

void Environment::cleanup()
{
    for (int i = 0; i < MAX_ENVIRONMENT_TEXTURES; i++)
    {
        if (displayLists[i])
        {
            free(displayLists[i]);
            displayLists[i] = nullptr;
        }

        dlSizes[i] = 0;

        if (textureIDs[i])
        {
            // Previously this only zeroed the id without ever releasing the
            // underlying GPU texture slot, leaking VRAM texture memory on
            // every single room transition.
            aegis::render::deleteTexture(textureIDs[i]);
        }
    }

    dbEntry = nullptr;
    fbConfig = nullptr;
}
