/**
 * @file    ModelSystem.cpp
 * @brief   Implements pure ECS 3D MDL3 model loading and hierarchical rendering.
 * @author  Gregory Munro (ggmini)
 */

#include "systems/ModelSystem.hpp"

#include "core/Logger.hpp"
#include "hal/Renderer3D.hpp"
#include "systems/ModelAnimatorSystem.hpp"
#include "utils/MathUtils.hpp"
#include "utils/RenderUtils.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
constexpr ae::angle16_t DEGREES_180 = 16384;

bool loadTextureHeader(FILE* f, MDL3Texture& tex)
{
    RawTextureHeader raw;
    if (std::fread(&raw, sizeof(RawTextureHeader), 1, f) != 1)
    {
        return false;
    }

    tex.width = raw.width;
    tex.height = raw.height;
    tex.isRGBA = raw.isRGBA != 0;

    std::memcpy(tex.name, raw.name, 64);
    tex.name[64] = '\0';

    size_t len = std::strlen(tex.name);
    while (len > 0 && (tex.name[len - 1] == '\0' || tex.name[len - 1] == ' ' || tex.name[len - 1] == '\r'))
    {
        tex.name[--len] = '\0';
    }

    return true;
}

bool loadTexture(FILE* f, MDL3Texture& tex)
{
    char imgName[32];
    uint32_t byteLength = 0;

    if (std::fread(imgName, 1, 32, f) != 32 || std::fread(&byteLength, sizeof(uint32_t), 1, f) != 1)
    {
        logMessage(LogSeverity::ERROR, "Failed to read image header");
        return false;
    }
    if (byteLength == 0)
    {
        logMessage(LogSeverity::ERROR, "Image data length is zero");
        return false;
    }

    // Allocate 32-bit aligned buffer for DS DMA GPU uploads
    const size_t alignedWords = (static_cast<size_t>(byteLength) + 3) / 4;
    auto* alignedBuffer = static_cast<uint32_t*>(std::malloc(alignedWords * 4));
    if (!alignedBuffer)
    {
        logMessage(LogSeverity::ERROR, "Failed to allocate aligned buffer for texture");
        return false;
    }

    if (std::fread(alignedBuffer, 1, byteLength, f) != static_cast<size_t>(byteLength))
    {
        logMessage(LogSeverity::ERROR, "Failed to read image buffer");
        std::free(alignedBuffer);
        return false;
    }

    if (tex.textureID != -1)
    {
        aegis::render::deleteTexture(tex.textureID);
    }

    tex.textureID = aegis::hal::createTexture3D(tex.width, tex.height, alignedBuffer, tex.isRGBA, true);
    if (tex.textureID < 0)
    {
        logMessage(LogSeverity::ERROR, "Failed to upload texture: " + std::string(tex.name));
        std::free(alignedBuffer);
        return false;
    }
    std::free(alignedBuffer);
    return true;
}

void buildNodeHierarchy(MDL3Model& model)
{
    model.roots.clear();
    for (Node& node : model.nodes)
    {
        node.children.clear();
    }

    const int8_t nodeCount = static_cast<int8_t>(model.nodes.size());
    for (int8_t i = 0; i < nodeCount; ++i)
    {
        const int8_t pid = static_cast<int8_t>(model.nodes[i].pid);
        if (pid >= 0 && pid < nodeCount && pid != i)
        {
            model.nodes[pid].children.push_back(i);
        }
        else if (!model.roots.full())
        {
            model.roots.push_back(i);
        }
    }
}

void drawNodeRecursive(const MDL3Model& model, const aegis::components::ModelAnimator* animator, uint8_t nodeIndex)
{
    const auto& node = model.nodes[nodeIndex];
    aegis::render::pushMatrix();
    if (animator != nullptr)
    {
        aegis::modelAnimator::applyTransformationForNode(*animator, nodeIndex);
    }
    aegis::render::renderModelNode(node, model.textures);
    for (int8_t childIndex : node.children)
    {
        drawNodeRecursive(model, animator, static_cast<uint8_t>(childIndex));
    }
    aegis::render::popMatrix();
}
} // namespace

namespace aegis::model
{

void reset(aegis::components::Model& modelComp)
{
    modelComp.active = false;
    modelComp.isAnimated = false;

    if (modelComp.model)
    {
        for (Node& node : modelComp.model->nodes)
        {
            for (SubListN& sl : node.subLists)
            {
                if (sl.dlHandle != 0)
                {
                    aegis::hal::releaseDisplayList(sl.dlHandle);
                    sl.dlHandle = 0;
                }
            }
        }
        for (MDL3Texture& tex : modelComp.model->textures)
        {
            if (tex.textureID != -1)
            {
                aegis::render::deleteTexture(tex.textureID);
            }
        }
        modelComp.model.reset();
    }
}

bool loadMesh(aegis::components::Model& modelComp,
              const std::string& meshFilePath,
              bool animated,
              aegis::components::ModelAnimator* animator)
{
    if (modelComp.active)
    {
        logMessage(LogSeverity::WARNING, "Mesh loading aborted. A mesh has already been loaded");
        return false;
    }

    if (meshFilePath.empty())
    {
        logMessage(LogSeverity::WARNING, "Called with empty meshFilePath");
        return false;
    }

    FILE* f = std::fopen(meshFilePath.c_str(), "rb");
    if (!f)
    {
        logMessage(LogSeverity::ERROR, "Failed to open mesh file: " + meshFilePath);
        return false;
    }

    modelComp.model = std::make_unique<MDL3Model>();
    RawModelHeader rawHeader;

    if (std::fread(&rawHeader, sizeof(RawModelHeader), 1, f) != 1)
    {
        logMessage(LogSeverity::ERROR, "Failed to read mesh header from: " + meshFilePath);
        modelComp.model.reset();
        std::fclose(f);
        return false;
    }

    if (std::memcmp(rawHeader.magic, "MDL3", 4) != 0)
    {
        logMessage(LogSeverity::ERROR, "Invalid MDL3 magic header in mesh file: " + meshFilePath);
        std::fclose(f);
        modelComp.model.reset();
        return false;
    }

    modelComp.model->nodeCount = rawHeader.nodeCount;
    modelComp.model->texCount = rawHeader.texCount;
    modelComp.model->scale = ae::q20_12_t::from_raw_value(rawHeader.scale);

    if (modelComp.model->texCount > MAX_TEXTURE_COUNT)
    {
        std::fclose(f);
        modelComp.model.reset();
        logMessage(LogSeverity::ERROR,
                   "Mesh file has too many textures: " + std::to_string(rawHeader.texCount) + " in: " + meshFilePath);
        return false;
    }

    if (modelComp.model->nodeCount > MAX_NODES)
    {
        std::fclose(f);
        modelComp.model.reset();
        logMessage(LogSeverity::ERROR,
                   "Mesh file has too many nodes: " + std::to_string(rawHeader.nodeCount) + " in: " + meshFilePath);
        return false;
    }

    if (animated && rawHeader.animCount == 0)
    {
        std::fclose(f);
        modelComp.model.reset();
        logMessage(LogSeverity::ERROR, "Mesh file has no animations but animated mesh was requested: " + meshFilePath);
        return false;
    }
    if (!animated && rawHeader.animCount > 0)
    {
        std::fclose(f);
        modelComp.model.reset();
        logMessage(LogSeverity::ERROR, "Mesh file has animations but static mesh was requested: " + meshFilePath);
        return false;
    }

    modelComp.model->textures.resize(modelComp.model->texCount);
    for (uint32_t i = 0; i < modelComp.model->texCount; ++i)
    {
        if (!loadTextureHeader(f, modelComp.model->textures[i]))
        {
            std::fclose(f);
            modelComp.model.reset();
            logMessage(LogSeverity::ERROR, "Failed to read texture header from: " + meshFilePath);
            return false;
        }
    }

    modelComp.model->nodes.clear();
    for (uint32_t i = 0; i < modelComp.model->nodeCount; ++i)
    {
        RawNodeHeader rawNode;
        if (std::fread(&rawNode, sizeof(RawNodeHeader), 1, f) != 1)
        {
            std::fclose(f);
            modelComp.model.reset();
            logMessage(LogSeverity::ERROR, "Failed to read node header from: " + meshFilePath);
            return false;
        }

        Node& node = modelComp.model->nodes.emplace_back();
        node.pid = rawNode.pid;
        if (rawNode.subListCount > MAX_SUBLIST_COUNT)
        {
            std::fclose(f);
            modelComp.model.reset();
            logMessage(LogSeverity::ERROR,
                       "Node " + std::to_string(i) + " has too many sublists: " + std::to_string(rawNode.subListCount));
            return false;
        }

        for (uint32_t j = 0; j < rawNode.subListCount; ++j)
        {
            SubListN sl;
            if (std::fread(&sl.texSlot, sizeof(int32_t), 1, f) != 1 ||
                std::fread(&sl.dlSize, sizeof(uint32_t), 1, f) != 1)
            {
                std::fclose(f);
                modelComp.model.reset();
                logMessage(LogSeverity::ERROR, "Failed to read sub-list header from: " + meshFilePath);
                return false;
            }

            if (sl.dlSize > 0)
            {
                sl.displayList = std::make_unique<uint32_t[]>(static_cast<size_t>(sl.dlSize) + 1);
                sl.displayList[0] = static_cast<uint32_t>(sl.dlSize);
                if (std::fread(&sl.displayList[1], sizeof(uint32_t), static_cast<size_t>(sl.dlSize), f) !=
                    static_cast<size_t>(sl.dlSize))
                {
                    std::fclose(f);
                    reset(modelComp);
                    logMessage(LogSeverity::ERROR,
                               "Failed to read node " + std::to_string(i) + "'s sublist " + std::to_string(j) +
                                   " from: " + meshFilePath);
                    return false;
                }
                sl.dlHandle = aegis::hal::registerDisplayList(sl.displayList.get());
            }
            node.subLists.push_back(std::move(sl));
        }
    }

    for (Node& node : modelComp.model->nodes)
    {
        std::sort(node.subLists.begin(),
                  node.subLists.end(),
                  [](const SubListN& a, const SubListN& b) { return a.texSlot < b.texSlot; });
    }

    if (animated)
    {
        if (animator == nullptr || !aegis::modelAnimator::loadAnimations(*animator, f, rawHeader.animCount))
        {
            std::fclose(f);
            modelComp.model.reset();
            return false;
        }
    }

    for (uint32_t i = 0; i < modelComp.model->texCount; ++i)
    {
        if (!loadTexture(f, modelComp.model->textures[i]))
        {
            std::fclose(f);
            reset(modelComp);
            logMessage(LogSeverity::ERROR, "Failed to read texture " + std::to_string(i) + " from: " + meshFilePath);
            return false;
        }
    }

    std::fclose(f);
    modelComp.active = true;
    modelComp.isAnimated = animated;
    buildNodeHierarchy(*modelComp.model);
    return true;
}

void drawModel(const aegis::components::Model& modelComp,
               const aegis::components::Transform* transform,
               const aegis::components::ModelAnimator* animator)
{
    if (!modelComp.active || !modelComp.model)
    {
        return;
    }

    if (modelComp.isAnimated)
    {
        aegis::render::setMatrixModeModelView();
        aegis::render::pushMatrix();
        if (transform != nullptr)
        {
            const ae::angle16_t facingAngle =
                static_cast<ae::angle16_t>(ae::math::degreesToCyclicAngle(transform->facingAngle) + DEGREES_180);
            aegis::render::translateMatrix(
                transform->x.raw_value(), transform->y.raw_value(), transform->z.raw_value());
            aegis::render::rotateMatrixEuler(ae::angle16_t{0}, facingAngle, ae::angle16_t{0});
        }
        aegis::render::scaleMatrix(modelComp.model->scale);
        for (int8_t rootIndex : modelComp.model->roots)
        {
            drawNodeRecursive(*modelComp.model, animator, static_cast<uint8_t>(rootIndex));
        }
        aegis::render::popMatrix();
    }
    else
    {
        if (transform != nullptr)
        {
            const uint32_t facingAngle = static_cast<uint32_t>(ae::math::degreesToCyclicAngle(transform->facingAngle));
            aegis::render::renderModelComponent(
                *modelComp.model, transform->x, transform->y, transform->z, 0, facingAngle, 0, modelComp.model->scale);
        }
        else
        {
            aegis::render::renderModelComponent(*modelComp.model, modelComp.model->scale);
        }
    }
}

} // namespace aegis::model

void modelSystem(entt::registry& registry)
{
    for (auto [entity, modelComp] : registry.view<aegis::components::Model>().each())
    {
        if (!modelComp.active)
        {
            continue;
        }
        const auto* transform = registry.try_get<aegis::components::Transform>(entity);
        const auto* animator = registry.try_get<aegis::components::ModelAnimator>(entity);
        aegis::model::drawModel(modelComp, transform, animator);
    }
}
