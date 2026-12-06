/**
 * @file    AnimationTypes.hpp
 * @brief   Defines skeletal model and animation data structures.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <cstdint>

#include <nds.h>
#include <vector>

/**
 * @brief Compiled skeletal model binary format version.
 */
enum class ModelVersion
{
    INVALID,
    MDL1,
    MDL2
};

/**
 * @brief Single animation keyframe storing local rotation and translation offsets.
 */
struct Keyframe
{
    int time = 0;
    int16_t rotX = 0, rotY = 0, rotZ = 0;
    int16_t posX = 0, posY = 0, posZ = 0;
};

/**
 * @brief Display-list geometry chunk associated with a single texture slot.
 */
struct SubList
{
    int texSlot = -1;
    std::vector<uint32_t> displayList;
    uint32_t displayListSize = 0;
};

/**
 * @brief Sequence of keyframes for one node within an animation clip.
 */
struct AnimTrack
{
    std::vector<Keyframe> frames;
};

/**
 * @brief Named animation clip consisting of per-node keyframe tracks.
 */
struct Animation
{
    int duration = 0;
    std::vector<AnimTrack> nodeTracks;
};

/**
 * @brief Hierarchical skeletal node with pivot, display sub-lists, and children.
 */
struct AnimNode
{
    int id = 0;
    int parentId = -1;
    std::vector<SubList> subLists;
    std::vector<int> children;
    v16 pivotX = 0, pivotY = 0, pivotZ = 0;
};
