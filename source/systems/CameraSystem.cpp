/**
 * @file    CameraSystem.cpp
 * @brief   Implements 3D camera modes (Free, Static, CCTV, Follow, Path).
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "CameraSystem.hpp"
#include "hal/Input.hpp"
#include <cstdint>

void CameraSystem::configure(const CameraConfig& config)
{
    active = true;
    mode = config.mode;
    currentPos = config.eye;
    targetPos = config.target;
    angle = config.initialAngle;
    isRotationLocked = config.isRotationLocked;
    distance = config.distance;
    height = config.height;
    lookAhead = config.lookAhead;
    angleIncrement = config.angleIncrement;
    targetYOffset = config.targetYOffset;
    path = nullptr;
    pathFrame = 0;
    pathKeyIndex = 0;
    pathDone = false;
    freeInitialised = false;
    charPos = {};
}

void CameraSystem::setMode(CameraMode newMode)
{
    mode = newMode;
    if (newMode == CameraMode::PATH)
    {
        pathFrame = 0;
        pathKeyIndex = 0;
        pathDone = false;
    }
    if (newMode == CameraMode::FREE)
    {
        freeInitialised = false;
    }
}

void CameraSystem::setPath(const CameraPath* newPath)
{
    path = newPath;
    pathFrame = 0;
    pathKeyIndex = 0;
    pathDone = false;
}

void CameraSystem::setCharacterPosition(const CharacterPosition& newCharPos)
{
    charPos = newCharPos;
}

void CameraSystem::start()
{
    active = true;
}

void CameraSystem::stop()
{
    active = false;
}

ae::q20_12_t CameraSystem::getMovementAngle() const
{
    switch (mode)
    {
    case CameraMode::CCTV:
    case CameraMode::STATIC:
        return ae::math::atan2(ae::q20_12_t{currentPos.x - charPos.x}, ae::q20_12_t{charPos.z - currentPos.z});
    default:
        return angle;
    }
}

void CameraSystem::init()
{
    active = false;
}

void CameraSystem::shutdown()
{
    active = false;
}

void CameraSystem::update(ae::q20_12_t, uint32_t keysHeld)
{
    camPos.up.y = ae::q20_12_t{1};

    switch (mode)
    {
    case CameraMode::STATIC:
    {
        camPos.eye.x = currentPos.x;
        camPos.eye.y = currentPos.y;
        camPos.eye.z = currentPos.z;
        camPos.target.x = targetPos.x;
        camPos.target.y = targetPos.y;
        camPos.target.z = targetPos.z;
        break;
    }

    case CameraMode::CCTV:
    {
        camPos.eye.x = currentPos.x;
        camPos.eye.y = currentPos.y;
        camPos.eye.z = currentPos.z;
        camPos.target.x = charPos.x;
        camPos.target.y = charPos.y;
        camPos.target.z = charPos.z;
        break;
    }

    case CameraMode::FOLLOW:
    {
        if (!isRotationLocked && (keysHeld & aegis::hal::keyBit(aegis::hal::Key::L)))
        {
            angle -= angleIncrement;
        }

        if (!isRotationLocked && (keysHeld & aegis::hal::keyBit(aegis::hal::Key::R)))
        {
            angle += angleIncrement;
        }

        const ae::q20_12_t sinA{ae::math::sin(angle)};
        const ae::q20_12_t cosA{ae::math::cos(angle)};

        camPos.eye.x = charPos.x + sinA * distance;
        camPos.eye.y = charPos.y + height;
        camPos.eye.z = charPos.z - cosA * distance;

        camPos.target.x = charPos.x - sinA * lookAhead;
        camPos.target.y = charPos.y + targetYOffset;
        camPos.target.z = charPos.z + cosA * lookAhead;
        break;
    }

    case CameraMode::FREE:
    {
        if (!freeInitialised)
        {
            currentPos.x = charPos.x;
            currentPos.y = charPos.y + height;
            currentPos.z = charPos.z;
            freeInitialised = true;
        }

        if (!isRotationLocked && (keysHeld & aegis::hal::keyBit(aegis::hal::Key::L)))
        {
            angle -= angleIncrement;
        }

        if (!isRotationLocked && (keysHeld & aegis::hal::keyBit(aegis::hal::Key::R)))
        {
            angle += angleIncrement;
        }

        const ae::q20_12_t sinA{ae::math::sin(angle)};
        const ae::q20_12_t cosA{ae::math::cos(angle)};
        const ae::q20_12_t fwdX = -sinA * freeCameraSpeed;
        const ae::q20_12_t fwdZ = cosA * freeCameraSpeed;

        if (keysHeld & aegis::hal::keyBit(aegis::hal::Key::UP))
        {
            currentPos.x += fwdX;
            currentPos.z += fwdZ;
        }
        if (keysHeld & aegis::hal::keyBit(aegis::hal::Key::DOWN))
        {
            currentPos.x -= fwdX;
            currentPos.z -= fwdZ;
        }
        if (keysHeld & aegis::hal::keyBit(aegis::hal::Key::RIGHT))
        {
            currentPos.x -= fwdZ;
            currentPos.z += fwdX;
        }
        if (keysHeld & aegis::hal::keyBit(aegis::hal::Key::LEFT))
        {
            currentPos.x += fwdZ;
            currentPos.z -= fwdX;
        }

        camPos.eye.x = currentPos.x;
        camPos.eye.y = currentPos.y;
        camPos.eye.z = currentPos.z;
        camPos.target.x = currentPos.x - sinA;
        camPos.target.y = currentPos.y;
        camPos.target.z = currentPos.z + cosA;

        break;
    }

    case CameraMode::PATH:
    {
        if (!path || path->keyframes.size() < 2)
        {
            break;
        }

        pathFrame++;

        while (pathKeyIndex + 2 < static_cast<int>(path->keyframes.size()) &&
               pathFrame >= path->keyframes[pathKeyIndex + 1].time)
        {
            pathKeyIndex++;
        }

        const CameraKeyframe& kf0 = path->keyframes[pathKeyIndex];
        const CameraKeyframe& kf1 = path->keyframes[pathKeyIndex + 1];

        if (pathFrame >= kf1.time && pathKeyIndex + 2 >= static_cast<int>(path->keyframes.size()))
        {
            pathDone = true;
            mode = CameraMode::FOLLOW;
            camPos.eye.x = kf1.eye.x;
            camPos.eye.y = kf1.eye.y;
            camPos.eye.z = kf1.eye.z;
            camPos.target.x = kf1.target.x;
            camPos.target.y = kf1.target.y;
            camPos.target.z = kf1.target.z;
            break;
        }

        int span = kf1.time - kf0.time;
        ae::q20_12_t t =
            (span > 0) ? ae::math::div(ae::q20_12_t{pathFrame - kf0.time}, ae::q20_12_t{span}) : ae::q20_12_t{1};

        camPos.eye.x = kf0.eye.x + (kf1.eye.x - kf0.eye.x) * t;
        camPos.eye.y = kf0.eye.y + (kf1.eye.y - kf0.eye.y) * t;
        camPos.eye.z = kf0.eye.z + (kf1.eye.z - kf0.eye.z) * t;
        camPos.target.x = kf0.target.x + (kf1.target.x - kf0.target.x) * t;
        camPos.target.y = kf0.target.y + (kf1.target.y - kf0.target.y) * t;
        camPos.target.z = kf0.target.z + (kf1.target.z - kf0.target.z) * t;
        break;
    }

    default:
        break;
    }
}

void cameraSystem(entt::registry& registry)
{
    if (!registry.ctx().contains<CameraSystem>())
    {
        return;
    }
    auto& cam = registry.ctx().get<CameraSystem>();
    if (cam.isActive())
    {
        cam.update(ae::q20_12_t{0}, aegis::hal::keysHeld());
    }
}
