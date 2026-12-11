/**
 * @file    AnimationController.cpp
 * @brief   Implements skeletal model loading, animation playback, and rendering.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "controllers/AnimationController.hpp"
#include "core/Logger.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

AnimationController* AnimationController::instance = nullptr;

void AnimationController::create()
{
    if (instance == nullptr)
    {
        instance = new AnimationController();
    }
}

void AnimationController::destroy()
{
    if (instance != nullptr)
    {
        delete instance;
    }
    instance = nullptr;
}

AnimationController* AnimationController::getInstance()
{
    if (instance == nullptr)
    {
        create();
    }
    return instance;
}

AnimationController::AnimationController()
{
}

AnimationController::~AnimationController()
{
    unloadModel();
    unloadTextures();
}

int AnimationController::textureSizeToEnum(int px)
{
    if (px <= 8)
    {
        return TEXTURE_SIZE_8;
    }
    if (px <= 16)
    {
        return TEXTURE_SIZE_16;
    }
    if (px <= 32)
    {
        return TEXTURE_SIZE_32;
    }
    if (px <= 64)
    {
        return TEXTURE_SIZE_64;
    }
    if (px <= 128)
    {
        return TEXTURE_SIZE_128;
    }
    if (px <= 256)
    {
        return TEXTURE_SIZE_256;
    }
    if (px <= 512)
    {
        return TEXTURE_SIZE_512;
    }
    return TEXTURE_SIZE_1024;
}

// Identify the compiled model format.
static ModelVersion readModelVersion(FILE* file)
{
    char magic[4];

    if (std::fread(magic, 1, 4, file) != 4)
    {
        return ModelVersion::INVALID;
    }

    if (std::strncmp(magic, "MDL1", 4) == 0)
    {
        return ModelVersion::MDL1;
    }

    if (std::strncmp(magic, "MDL2", 4) == 0)
    {
        return ModelVersion::MDL2;
    }

    return ModelVersion::INVALID;
}

void AnimationController::releaseModelDisplayLists()
{
    for (AnimNode& node : modelNodes)
    {
        for (SubList& sl : node.subLists)
        {
            std::vector<uint32_t>().swap(sl.displayList);
            sl.displayListSize = 0;
        }
        std::vector<SubList>().swap(node.subLists);
        std::vector<int>().swap(node.children);
    }
}

void AnimationController::unloadModel()
{
    releaseModelDisplayLists();
    std::vector<AnimNode>().swap(modelNodes);
    std::vector<Animation>().swap(animations);
    std::vector<int>().swap(trackIndices);
    std::vector<int>().swap(rootNodes);
    currentAnimIndex = -1;
    currentFrameFP = 0;
    isPlaying = false;
    isFinishing = false;
}

bool AnimationController::loadModel(const char* filepath)
{
    unloadModel();

    if (!filepath)
    {
        logMessage(LogSeverity::ERROR, "Failed to open model file: null");
        return false;
    }

    FILE* file = std::fopen(filepath, "rb");
    if (!file)
    {
        logMessage(LogSeverity::ERROR, std::string("Failed to open model file: ") + filepath);
        return false;
    }

    auto failLoad = [&](const std::string& msg)
    {
        logMessage(LogSeverity::ERROR, msg + filepath);
        std::fclose(file);
        unloadModel();
        return false;
    };

    ModelVersion version = readModelVersion(file);
    if (version == ModelVersion::INVALID)
    {
        return failLoad("Invalid model version in: ");
    }

    uint32_t numNodes = 0;
    uint32_t numAnims = 0;
    if (std::fread(&numNodes, sizeof(uint32_t), 1, file) != 1 || std::fread(&numAnims, sizeof(uint32_t), 1, file) != 1)
    {
        return failLoad("Failed to read model header in: ");
    }

    if (version == ModelVersion::MDL2)
    {
        uint32_t texCount = 0;
        if (std::fread(&texCount, sizeof(uint32_t), 1, file) != 1)
        {
            return failLoad("Failed to read texture count in: ");
        }
        // Texture metadata is supplied by the generated model header.
        if (std::fseek(file, static_cast<long>(texCount) * 72L, SEEK_CUR) != 0)
        {
            return failLoad("Failed to skip texture metadata in: ");
        }
    }

    modelNodes.resize(numNodes);
    rootNodes.clear();

    for (uint32_t i = 0; i < numNodes; i++)
    {
        AnimNode& node = modelNodes[i];
        node.id = i;
        node.children.clear();
        node.subLists.clear();

        int32_t pid = -1;
        int32_t px = 0;
        int32_t py = 0;
        int32_t pz = 0;
        if (std::fread(&pid, sizeof(int32_t), 1, file) != 1 || std::fread(&px, sizeof(int32_t), 1, file) != 1 ||
            std::fread(&py, sizeof(int32_t), 1, file) != 1 || std::fread(&pz, sizeof(int32_t), 1, file) != 1)
        {
            return failLoad("Failed to read node header in: ");
        }

        node.parentId = pid;
        node.pivotX = (v16)px;
        node.pivotY = (v16)py;
        node.pivotZ = (v16)pz;

        if (version == ModelVersion::MDL2)
        {
            uint32_t subListCount = 0;
            if (std::fread(&subListCount, sizeof(uint32_t), 1, file) != 1)
            {
                return failLoad("Failed to read sublist count in: ");
            }
            node.subLists.resize(subListCount);

            for (uint32_t s = 0; s < subListCount; s++)
            {
                SubList& sl = node.subLists[s];
                int32_t texSlot = -1;
                uint32_t dlSize = 0;
                if (std::fread(&texSlot, sizeof(int32_t), 1, file) != 1 ||
                    std::fread(&dlSize, sizeof(uint32_t), 1, file) != 1)
                {
                    return failLoad("Failed to read sublist header in: ");
                }

                sl.texSlot = (int)texSlot;
                sl.displayListSize = dlSize;
                sl.displayList.resize(dlSize + 1);
                sl.displayList[0] = dlSize;
                if (dlSize > 0 && std::fread(&sl.displayList[1], sizeof(uint32_t), dlSize, file) != dlSize)
                {
                    return failLoad("Failed to read display list data in: ");
                }
            }
        }
        else
        {
            // Legacy models contain one untextured display list per node.
            uint32_t dlSize = 0;
            if (std::fread(&dlSize, sizeof(uint32_t), 1, file) != 1)
            {
                return failLoad("Failed to read legacy display list size in: ");
            }

            SubList sl;
            sl.texSlot = -1;
            sl.displayListSize = dlSize;
            sl.displayList.resize(dlSize + 1);
            sl.displayList[0] = dlSize;
            if (dlSize > 0 && std::fread(&sl.displayList[1], sizeof(uint32_t), dlSize, file) != dlSize)
            {
                return failLoad("Failed to read legacy display list data in: ");
            }
            node.subLists.push_back(sl);
        }

        if (pid == -1)
        {
            rootNodes.push_back(i);
        }
        else if (pid >= 0 && pid < (int)numNodes)
        {
            modelNodes[pid].children.push_back(i);
        }
    }

    animations.resize(numAnims);
    for (uint32_t i = 0; i < numAnims; i++)
    {
        Animation& anim = animations[i];
        if (std::fseek(file, 32, SEEK_CUR) != 0 || // skip the 32-byte name string
            std::fread(&anim.duration, sizeof(uint32_t), 1, file) != 1)
        {
            return failLoad("Failed to read animation header in: ");
        }

        anim.nodeTracks.resize(numNodes);
        for (uint32_t n = 0; n < numNodes; n++)
        {
            AnimTrack& track = anim.nodeTracks[n];
            uint32_t numFrames = 0;
            if (std::fread(&numFrames, sizeof(uint32_t), 1, file) != 1)
            {
                return failLoad("Failed to read animation track header in: ");
            }
            track.frames.resize(numFrames);
            if (numFrames > 0 && std::fread(track.frames.data(), sizeof(Keyframe), numFrames, file) != numFrames)
            {
                return failLoad("Failed to read animation keyframes in: ");
            }
        }
    }

    std::fclose(file);
    trackIndices.assign(modelNodes.size(), 0);
    logMessage(LogSeverity::DEBUG, "Model loaded successfully: " + std::string(filepath));
    return true;
}

bool AnimationController::loadTextures(
    int count, const unsigned int** bitmaps, const int* widths, const int* heights, const bool* isRGBA)
{
    unloadTextures();

    textureIDs.resize(count, 0);

    for (int i = 0; i < count; i++)
    {
        if (!bitmaps || !bitmaps[i])
        {
            continue;
        }

        glGenTextures(1, &textureIDs[i]);
        glBindTexture(GL_TEXTURE_2D, textureIDs[i]);

        GL_TEXTURE_TYPE_ENUM fmt = isRGBA[i] ? GL_RGBA : GL_RGB;

        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     fmt,
                     textureSizeToEnum(widths[i]),
                     textureSizeToEnum(heights[i]),
                     0,
                     TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T,
                     bitmaps[i]);
    }

    return true;
}

bool AnimationController::loadTexturesFromMeta(const Types::ModelMeta* meta, const unsigned int** bitmaps)
{
    if (!meta || !meta->textures())
    {
        return false;
    }

    const int count = static_cast<int>(meta->textures()->size());
    std::vector<int> widths(count);
    std::vector<int> heights(count);
    auto rgbaFlags = std::make_unique<bool[]>(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
    {
        const auto* slot = meta->textures()->Get(static_cast<flatbuffers::uoffset_t>(i));
        widths[i] = slot ? slot->width() : 0;
        heights[i] = slot ? slot->height() : 0;
        rgbaFlags[i] = slot ? slot->is_rgba() : false;
    }

    return loadTextures(count, bitmaps, widths.data(), heights.data(), rgbaFlags.get());
}

int AnimationController::getClipIndex(const Types::ModelMeta* meta, const char* clipName)
{
    if (!meta || !meta->clips() || !clipName)
    {
        return -1;
    }

    const auto* clip = meta->clips()->LookupByKey(clipName);
    return clip ? clip->index() : -1;
}

void AnimationController::unloadTextures()
{
    if (textureIDs.empty())
    {
        return;
    }

    glDeleteTextures((int)textureIDs.size(), textureIDs.data());
    textureIDs.clear();
}

void AnimationController::set(int animIndex, bool loop)
{
    if (animIndex < 0 || animIndex >= (int)animations.size())
    {
        logMessage(LogSeverity::WARNING, "Animation index out of bounds: " + std::to_string(animIndex));
        return;
    }
    currentAnimIndex = animIndex;
    currentFrameFP = 0;
    animSpeedFP = 128; // 30FPS to 60FPS
    isFinishing = false;
    isLooping = loop;
    std::fill(trackIndices.begin(), trackIndices.end(), 0);
}

void AnimationController::play()
{
    if (currentAnimIndex == -1)
    {
        return;
    }
    const int duration = animations[currentAnimIndex].duration;
    if (duration <= 0)
    {
        isPlaying = false;
        isFinishing = false;
        currentFrameFP = 0;
        return;
    }
    isPlaying = true;
    isFinishing = false;
    if ((currentFrameFP >> 8) >= duration - 1)
    {
        currentFrameFP = 0;
        std::fill(trackIndices.begin(), trackIndices.end(), 0);
    }
}

void AnimationController::stop()
{
    isPlaying = false;
    isFinishing = false;
    currentFrameFP = 0;
    std::fill(trackIndices.begin(), trackIndices.end(), 0);
}

void AnimationController::pause()
{
    isFinishing = true;
}

void AnimationController::update()
{
    if (!isPlaying || currentAnimIndex == -1)
    {
        return;
    }

    const int duration = animations[currentAnimIndex].duration;
    if (duration <= 0)
    {
        isPlaying = false;
        isFinishing = false;
        currentFrameFP = 0;
        return;
    }

    currentFrameFP += animSpeedFP;
    int currentFrameInt = currentFrameFP >> 8;

    if (currentFrameInt >= duration)
    {
        if (isFinishing || !isLooping)
        {
            isPlaying = false;
            isFinishing = false;
            if (!isLooping)
            {
                currentFrameFP = (duration - 1) << 8;
            }
            else
            {
                currentFrameFP = 0;
                std::fill(trackIndices.begin(), trackIndices.end(), 0);
            }
        }
        else
        {
            currentFrameFP = 0;
            std::fill(trackIndices.begin(), trackIndices.end(), 0);
        }
    }
}

Keyframe AnimationController::getInterpolatedFrame(const AnimTrack& track, int timeFP, int nodeId)
{
    if (nodeId < 0 || nodeId >= (int)trackIndices.size())
    {
        logMessage(LogSeverity::ERROR, "Node ID out of bounds: " + std::to_string(nodeId));
        return {0, 0, 0, 0, 0, 0, 0};
    }

    if (track.frames.empty())
    {
        return {0, 0, 0, 0, 0, 0, 0};
    }
    if (track.frames.size() == 1)
    {
        return track.frames[0];
    }

    int& cacheIdx = trackIndices[nodeId];

    int timeInt = timeFP >> 8;

    if (cacheIdx >= (int)track.frames.size() - 1 || timeInt < track.frames[cacheIdx].time)
    {
        cacheIdx = 0;
    }
    while (cacheIdx < (int)track.frames.size() - 1 && timeInt >= track.frames[cacheIdx + 1].time)
    {
        cacheIdx++;
    }

    Keyframe k1 = track.frames[cacheIdx];
    if (cacheIdx >= (int)track.frames.size() - 1)
    {
        return k1;
    }

    Keyframe k2 = track.frames[cacheIdx + 1];
    int range = k2.time - k1.time;
    if (range == 0)
    {
        return k1;
    }

    int progressFP = timeFP - (k1.time << 8);
    if (progressFP == 0)
    {
        return k1;
    }

    int t = (progressFP << 4) / range; // converts 8-bit frac to 12-bit frac (0..4096)

    Keyframe result;
    result.time = timeInt;
    result.posX = k1.posX + (((k2.posX - k1.posX) * t) >> 12);
    result.posY = k1.posY + (((k2.posY - k1.posY) * t) >> 12);
    result.posZ = k1.posZ + (((k2.posZ - k1.posZ) * t) >> 12);
    result.rotX = k1.rotX + (((k2.rotX - k1.rotX) * t) >> 12);
    result.rotY = k1.rotY + (((k2.rotY - k1.rotY) * t) >> 12);
    result.rotZ = k1.rotZ + (((k2.rotZ - k1.rotZ) * t) >> 12);
    return result;
}

void AnimationController::render()
{
    if (modelNodes.empty())
    {
        return;
    }
    glMatrixMode(GL_MODELVIEW);
    for (int rootId : rootNodes)
    {
        renderNode(rootId);
    }
    // Wait until the geometry FIFO has consumed all commands.
    while (GFX_BUSY)
    {
    }
}

void AnimationController::renderNode(int nodeId)
{
    if (nodeId < 0 || nodeId >= (int)modelNodes.size())
    {
        logMessage(LogSeverity::ERROR, "Node ID out of bounds: " + std::to_string(nodeId));
        return;
    }
    AnimNode& node = modelNodes[nodeId];
    glPushMatrix();

    // Apply the current node transform around its pivot.
    if (currentAnimIndex != -1)
    {
        AnimTrack& track = animations[currentAnimIndex].nodeTracks[nodeId];
        Keyframe current = getInterpolatedFrame(track, currentFrameFP, nodeId);

        glTranslatef32(node.pivotX + current.posX, node.pivotY + current.posY, node.pivotZ + current.posZ);
        glRotateZi(current.rotZ);
        glRotateYi(current.rotY);
        glRotateXi(current.rotX);
        glTranslatef32(-node.pivotX, -node.pivotY, -node.pivotZ);
    }

    // Bind textures only when the sub-list changes texture slots.
    int currentTexSlot = -2; // -2 == "nothing bound yet this node"

    for (SubList& sl : node.subLists)
    {
        if (sl.displayListSize == 0)
        {
            continue;
        }

        if (sl.texSlot != currentTexSlot)
        {
            while (GFX_BUSY)
            {
            }
            if (sl.texSlot >= 0 && sl.texSlot < (int)textureIDs.size())
            {
                glBindTexture(GL_TEXTURE_2D, textureIDs[sl.texSlot]);
            }
            currentTexSlot = sl.texSlot;
        }

        glCallList(sl.displayList.data());
    }

    // Render child nodes recursively.
    for (int childId : node.children)
    {
        renderNode(childId);
    }

    glPopMatrix(1);
}
